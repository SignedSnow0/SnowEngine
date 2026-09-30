#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Profiler.h"
#include "Core/Scene.h"
#include "Graphics/Material.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/Mesh.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
struct DrawData {
    Asset<Pipeline> pipeline;
    Asset<Material> material;
    Asset<Mesh> mesh;

    struct VertexPushConstants {
        mat4 model;
        mat4 transposeInverseModel;
        u32 totalMeshlets;
    } vertexPushConstants;
    struct FragmentPushConstants {
        u32 numDirectionalLights;
        u32 numPointLights;
        u32 numSpotLights;
        u32 materialIndex;
    } fragmentPushConstants;
};

void SortDrawData(std::vector<DrawData> &drawData) {
    std::sort(drawData.begin(), drawData.end(),
              [](const DrawData &a, const DrawData &b) {
                  if (a.pipeline.GetId() != b.pipeline.GetId())
                      return a.pipeline.GetId() < b.pipeline.GetId();
                  if (a.material.GetId() != b.material.GetId())
                      return a.material.GetId() < b.material.GetId();
                  return a.mesh.GetId() < b.mesh.GetId();
              });
}

void DrawMinBindings(const std::shared_ptr<CommandBuffer> &commandBuffer,
                     const std::vector<DrawData> &drawData,
                     const std::shared_ptr<ICamera> &camera,
                     const uvec2 &extent) {
    Asset<Pipeline> currentPipeline;
    Asset<Mesh> currentMesh;
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    for (const DrawData &data : drawData) {
        if (data.pipeline != currentPipeline) {
            currentPipeline = data.pipeline;

            currentPipeline->Bind(commandBuffer, extent, {0, 0});

            const std::shared_ptr<DescriptorSet> &unifiedDescriptorSet =
                MaterialManager::Get().GetDescriptorSet(currentPipeline);
            if (unifiedDescriptorSet) {
                currentPipeline->BindDescriptorSet(
                    commandBuffer, unifiedDescriptorSet, frameIndex);
            }
        }

        if (data.mesh != currentMesh) {
            currentMesh = data.mesh;

            currentMesh->Bind(commandBuffer, currentPipeline.Get(), camera);
        }

        currentPipeline->PushConstant(commandBuffer, "PushConstants",
                                      &data.vertexPushConstants,
                                      sizeof(DrawData::VertexPushConstants));

        currentPipeline->PushConstant(commandBuffer, "FragmentPushConstants",
                                      &data.fragmentPushConstants,
                                      sizeof(DrawData::FragmentPushConstants));

        currentMesh->Draw(commandBuffer, currentPipeline.Get());
    }
}

Graphics::Graphics(SceneResizedEvent *framebufferResizedEvent)
    : mFramebufferResizedEvent(framebufferResizedEvent), mBloomPass(10),
      mShadowMapping(2048, 4) {
    Application::Get()->GetSceneChangedEvent().Subscribe(
        std::bind(&Graphics::OnSceneChanged, this, std::placeholders::_1,
                  std::placeholders::_2));
}

void Graphics::SetSkySettings(const SkySettings &skySettings) {
    mSkySettings = skySettings;

    mSkyDirectionalLight->Light.Direction =
        glm::normalize(-mSkySettings.SunPosition);
    mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;

    mLightManager.UpdateDirectionalLight(*mSkyDirectionalLight);
}

void Graphics::SetAmbientLightSettings(const AmbientLight &ambientLight) {
    mAmbientLight = ambientLight;
    mAmbientLightUniformBuffer->Update(&mAmbientLight);
}

void Graphics::OnAttach() {
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    uvec2 framebufferSize = Application::Get()->GetSurface()->GetExtent();

    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mCameraUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<VertexCameraData>>(
                UniformBuffer<VertexCameraData>::Create()));

        mCameraFragUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<FragmentCameraData>>(
                UniformBuffer<FragmentCameraData>::Create()));
    }

    mAmbientLightUniformBuffer = std::unique_ptr<UniformBuffer<AmbientLight>>(
        UniformBuffer<AmbientLight>::Create());
    mAmbientLightUniformBuffer->Update(&mAmbientLight);

    Asset<Shader> skyVertexShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.vert", ShaderStage::Vertex);
    Asset<Shader> skyFragmentShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.frag", ShaderStage::Fragment);

    PipelineSettings skySettings{};
    skySettings.CullMode = CullMode::None;
    skySettings.DepthTest = DepthTest::LessEqual;
    skySettings.DepthWrite = DepthWrite::None;
    skySettings.VertexDescription = {};

    PipelineDynamicInfo dynamicInfo{
        .ColorAttachmentFormats = {ImageFormat::R16G16B16A16_SFLOAT},
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    Pipeline *skyPipeline = Pipeline::CreateDynamic(
        {skyVertexShader, skyFragmentShader}, dynamicInfo, skySettings);
    mSkyPipeline = std::shared_ptr<Pipeline>(std::move(skyPipeline));

    mSkyUniformBuffer = std::unique_ptr<UniformBuffer<SkySettings>>(
        UniformBuffer<SkySettings>::Create());
    mSkyDescriptorSet = std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
        mSkyPipeline.get(), 0,
        Application::Get()->GetSurface()->GetImageCount()));

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mSkyDescriptorSet->BindUniformBuffer("Settings",
                                             mSkyUniformBuffer.get(), i);
    }

    Asset<Shader> compositeShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/composite.comp", ShaderStage::Compute);

    mCompositePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(compositeShader));

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mCascadeDataUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CascadeData>>(
                UniformBuffer<CascadeData>::Create()));
    }

    OnResize(framebufferSize);
}

void Graphics::OnDetach() {
    delete mSkyDirectionalLight;
    mSkyDirectionalLight = nullptr;
}

void Graphics::OnUpdate(f32 dt) {
    Profiler::Get().StartScoped("Graphics Update");

    u32 frameIndex =
        Application::Get()->GetCommandBuffer()->GetCurrentFrameIndex();

    mat4 currentViewProj =
        mCamera->GetProjectionMatrix() * mCamera->GetViewMatrix();
    VertexCameraData cameraData{
        .ViewProj = currentViewProj,
    };

    mCameraUniformBuffers[frameIndex]->Update(&cameraData);

    FragmentCameraData cameraFrag{
        .View = mCamera->GetViewMatrix(),
        .Position = mCamera->GetPosition(),
    };
    mCameraFragUniformBuffers[frameIndex]->Update(&cameraFrag);

    mSkySettings.InverseViewProjection = glm::inverse(cameraData.ViewProj);

    mSkyUniformBuffer->Update(&mSkySettings);
}

void Graphics::OnRender(f32 dt) {
    Profiler::Get().StartScoped("Graphics Render");

    if (!mCamera) {
        return;
    }

    mRayTracing.Update();

    mRenderGraph.Execute(Application::Get()->GetCommandBuffer());
}

void Graphics::OnResize(uvec2 newSize) {
    mFramebufferSize = newSize;
    RebuildRenderGraph();
}

void Graphics::RebuildRenderGraph() {
    Application::Get()->WaitGpuIdle();

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    uvec2 extent = mFramebufferSize;

    mRenderGraph.Reset();

    struct ShadowPassData {
        RenderGraph::ResourceID shadowMap;
    };

    mRenderGraph.AddPass<ShadowPassData>(
        "Shadow Mapping", RenderGraph::PassType::Graphics,
        [this](RenderGraph::RenderGraphBuilder &builder,
               ShadowPassData &passData) {
            mShadowMapHandle = builder.CreateTexture(
                "ShadowMap", {.Size = uvec3(mShadowMapping.GetResolution(),
                                            mShadowMapping.GetResolution(), 1),
                              .Format = ImageFormat::D32_SFLOAT,
                              .ArrayLayers = mShadowMapping.GetCascadeCount()});

            builder.WriteTexture(
                mShadowMapHandle,
                RenderGraph::ResourceUsage::DepthStencilAttachment);

            passData.shadowMap = mShadowMapHandle;
        },
        [this](ShadowPassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mSkyDirectionalLight) {
                return;
            }

            mShadowMapping.Render(cmd, Application::Get()->GetActiveScene(),
                                  mCamera, mSkyDirectionalLight->Light,
                                  ctx.GetTexture(passData.shadowMap).get());

            u32 frameIndex = cmd->GetCurrentFrameIndex();
            CascadeData cascadeData = mShadowMapping.GetCascadeData();
            mCascadeDataUniformBuffers[frameIndex]->Update(&cascadeData);
        });

    struct ScenePassData {
        RenderGraph::ResourceID color;
        RenderGraph::ResourceID depth;
        uvec2 extent;
    };

    mRenderGraph.AddPass<ScenePassData>(
        "Scene", RenderGraph::PassType::Graphics,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       ScenePassData &passData) {
            passData.color = builder.CreateTexture(
                "SceneColor", {.Size = uvec3(extent, 1),
                               .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.depth = builder.CreateTexture(
                "SceneDepth",
                {.Size = uvec3(extent, 1), .Format = ImageFormat::D32_SFLOAT});
            builder.ReadTexture(mShadowMapHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.color,
                                 RenderGraph::ResourceUsage::ColorAttachment);
            builder.WriteTexture(
                passData.depth,
                RenderGraph::ResourceUsage::DepthStencilAttachment);
            passData.extent = extent;
            mSceneColorHandle = passData.color;
            mSceneDepthHandle = passData.depth;
        },
        [this](ScenePassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();
            auto scene = Application::Get()->GetActiveScene();

            cmd->BeginRendering(
                {
                    .ColorTargets{{
                        .Image = ctx.GetTexture(passData.color).get(),
                        .ClearValue = {{0.0f, 0.0f, 0.0f, 1.0f}},
                    }},
                    .DepthTarget{.Image = ctx.GetTexture(passData.depth).get(),
                                 .ClearValue = {{1.0f, 0}}},
                },
                passData.extent);

            std::vector<DrawData> drawData;
            scene->ForEach<TransformComponent, ModelComponent>(
                [&](Entity entity, const TransformComponent &transform,
                    const ModelComponent &model) {
                    const mat4 currentModel = transform.Model();
                    auto modelDrawData = ModelVisitor::TraverseModel<DrawData>(
                        model.Model, [&](const Asset<Model> &model) {
                            std::vector<DrawData> result;
                            for (u32 i{0}; i < model->Meshes().size(); i++) {
                                const auto &mesh = model->Meshes()[i];
                                const auto &material = model->Materials()[i];
                                const auto &pipeline = material->GetPipeline();

                                DrawData data{
                                    .pipeline = pipeline,
                                    .material = material,
                                    .mesh = mesh,
                                    .vertexPushConstants =
                                        {
                                            .model = currentModel,
                                            .transposeInverseModel =
                                                glm::transpose(
                                                    glm::inverse(currentModel)),
                                            .totalMeshlets =
                                                mesh->GetMeshletCount(),
                                        },
                                };
                                result.push_back(data);
                            }
                            return result;
                        });

                    drawData.insert(drawData.end(), modelDrawData.begin(),
                                    modelDrawData.end());
                });

            if (!drawData.empty()) {
                SortDrawData(drawData);

                {
                    std::unordered_map<u64, b8> pipelineIsPbr;
                    for (const auto &data : drawData) {
                        if (!pipelineIsPbr.contains(data.pipeline.GetId())) {
                            pipelineIsPbr[data.pipeline.GetId()] =
                                data.material->IsPbr();
                        }
                    }

                    std::unordered_map<u64, std::shared_ptr<DescriptorSet>>
                        unifiedSets;
                    for (const auto &data : drawData) {
                        u64 pipelineId = data.pipeline.GetId();
                        if (unifiedSets.contains(pipelineId)) {
                            continue;
                        }

                        std::shared_ptr<DescriptorSet> unified =
                            MaterialManager::Get().GetOrCreateDescriptorSet(
                                data.pipeline, pipelineIsPbr[pipelineId]);
                        unifiedSets[pipelineId] = unified;

                        unified->BindUniformBuffer(
                            "Camera", mCameraUniformBuffers[frameIndex].get(),
                            frameIndex);

                        unified->BindUniformBuffer(
                            "CameraFrag",
                            mCameraFragUniformBuffers[frameIndex].get(),
                            frameIndex);

                        unified->BindUniformBuffer(
                            "AmbientLight", mAmbientLightUniformBuffer.get(),
                            frameIndex);

                        mLightManager.BindToDescriptorSet(
                            unified, frameIndex, "DirectionalLights",
                            "PointLights", "SpotLights");

                        unified->BindUniformBuffer(
                            "CascadeData",
                            mCascadeDataUniformBuffers[frameIndex].get(),
                            frameIndex);

                        unified->BindTexture(
                            "uShadowMap", mShadowMapTextures[frameIndex].get(),
                            frameIndex, ImageLayout::ShaderReadOnly);
                    }
                }

                for (auto &data : drawData) {
                    data.fragmentPushConstants = {
                        .numDirectionalLights =
                            mLightManager.GetDirectionalLightCount(),
                        .numPointLights = mLightManager.GetPointLightCount(),
                        .numSpotLights = mLightManager.GetSpotLightCount(),
                        .materialIndex = data.material->GetMaterialIndex(),
                    };
                }

                DrawMinBindings(cmd, drawData, mCamera, passData.extent);
            }

            mSkyPipeline->Bind(cmd, passData.extent, {0, 0});

            mSkyPipeline->BindDescriptorSet(cmd, mSkyDescriptorSet, frameIndex);

            cmd->Draw(3);

            cmd->EndRendering();
        });

    struct BloomPassData {};

    mRenderGraph.AddPass<BloomPassData>(
        "Bloom", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       BloomPassData &passData) {
            mBloomHandle = builder.CreateTexture(
                "Bloom", {.Size = uvec3(extent, 1),
                          .Format = ImageFormat::R16G16B16A16_SFLOAT,
                          .MipLevels = mBloomPass.GetMipLevels(),
                          .SeparateViews = true});

            builder.ReadTexture(mSceneColorHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(mBloomHandle,
                                 RenderGraph::ResourceUsage::ComputeWrite);
        },
        [this](BloomPassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            mBloomPass.Render(cmd);
        });

    struct CompositePassData {
        uvec2 extent;
    };

    mRenderGraph.AddPass<CompositePassData>(
        "Composite", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       CompositePassData &passData) {
            mCompositeHandle = builder.CreateTexture(
                "Composite", {.Size = uvec3(extent, 1),
                              .Format = ImageFormat::R8G8B8A8_UNORM});

            builder.ReadTexture(mSceneColorHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mBloomHandle,
                                RenderGraph::ResourceUsage::ShaderRead);

            builder.WriteTexture(mCompositeHandle,
                                 RenderGraph::ResourceUsage::ComputeWrite);

            passData.extent = extent;
        },
        [this](CompositePassData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            mCompositePipeline->Bind(cmd);

            mCompositePipeline->PushConstant(cmd, "Settings",
                                             &mCompositeSettings,
                                             sizeof(CompositeSettings));

            mCompositePipeline->BindDescriptorSet(cmd, mCompositeDescriptorSet);

            uvec2 groupCount{(passData.extent.x + 15) / 16,
                             (passData.extent.y + 15) / 16};
            mCompositePipeline->Dispatch(cmd, groupCount);
        });

    struct OutputPassData {};

    mRenderGraph.AddPass<OutputPassData>(
        "Output", RenderGraph::PassType::Transfer,
        [this](RenderGraph::RenderGraphBuilder &builder,
               OutputPassData &passData) {
            builder.ReadTexture(mCompositeHandle,
                                RenderGraph::ResourceUsage::TransferSrc);
        },
        [](OutputPassData &passData, const RenderGraph::ExecuteContext &ctx,
           const std::shared_ptr<CommandBuffer> &cmd) {});

    mRenderGraph.Compile(imageCount);

    mSceneTextures.resize(imageCount);
    mShadowMapTextures.resize(imageCount);
    mBloomTextures.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mSceneTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mSceneColorHandle, i));

        mShadowMapTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mShadowMapHandle, i),
            mShadowMapping.GetShadowSampler());

        mBloomTextures[i] =
            std::make_shared<Texture>(mRenderGraph.GetTexture(mBloomHandle, i));
    }

    mBloomPass.Setup(mSceneTextures, mBloomTextures, extent);

    mCompositeDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mCompositePipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        mCompositeDescriptorSet->BindTexture("uSceneColorTexture",
                                             mSceneTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture("uBloomTexture",
                                             mBloomTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindImage(
            "uOutputImage", mRenderGraph.GetTexture(mCompositeHandle, i).get(),
            i, ImageLayout::General);
    }
}

void Graphics::OnSceneChanged(const Application *app,
                              const std::shared_ptr<Scene> &scene) {
    mLightManager.ChangeScene(scene);
    mRayTracing.OnSceneChanged(scene);

    mSkyDirectionalLight = new DirectionalLightComponent(
        mLightManager.AddDirectionalLight(DirectionalLight{
            .Direction = glm::normalize(-mSkySettings.SunPosition),
            .Color = vec3(1.0f, 0.98f, 0.95f),
            .Intensity = mSkySettings.SunIntensity,
            .ShadowMapIndex = 0,
        }));
}
} // namespace SnowEngine