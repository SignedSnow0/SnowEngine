#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/Profiler.h"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
struct DrawData {
    Asset<Pipeline> pipeline;
    Asset<Material> material;
    Asset<Mesh> mesh;

    struct VertexPushConstants {
        mat4 Model;
        mat4 TransposeInverseModel;
        u32 TotalMeshlets;
    } vertexPushConstants;

    struct FragmentPushConstants {
        u32 numDirectionalLights;
        u32 numPointLights;
        u32 numSpotLights;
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

void DrawMinBindings(
    const std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet,
    const std::vector<DrawData> &drawData,
    const DrawData::FragmentPushConstants &fragmentPushConstants,
    const std::shared_ptr<ICamera> &camera) {
    Asset<Pipeline> currentPipeline;
    Asset<Material> currentMaterial;
    Asset<Mesh> currentMesh;
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    for (const DrawData &data : drawData) {
        if (data.pipeline != currentPipeline) {
            currentPipeline = data.pipeline;

            currentPipeline->Bind(commandBuffer,
                                  Application::Get()->GetSurface()->GetExtent(),
                                  {0, 0});

            currentPipeline->BindDescriptorSet(commandBuffer, descriptorSet,
                                               frameIndex);
        }

        if (data.material != currentMaterial) {
            currentMaterial = data.material;

            currentMaterial->Bind(commandBuffer);
        }

        if (data.mesh != currentMesh) {
            currentMesh = data.mesh;

            currentMesh->Bind(commandBuffer, currentPipeline.Get(), camera);
        }

        currentPipeline->PushConstant(commandBuffer, "PushConstants",
                                      &data.vertexPushConstants,
                                      sizeof(DrawData::VertexPushConstants));

        currentPipeline->PushConstant(commandBuffer, "FragmentPushConstants",
                                      &fragmentPushConstants,
                                      sizeof(DrawData::FragmentPushConstants));

        currentMesh->Draw(commandBuffer, currentPipeline.Get());
    }
}

void FlattenModel(const Asset<Model> &model, const mat4 &parentTransform,
                  std::vector<DrawData> &drawList) {
    const auto &meshes = model->Meshes();
    const auto &materials = model->Materials();
    const auto &children = model->Children();

    for (u32 i = 0; i < meshes.size(); ++i) {
        const auto &mesh = meshes[i];
        const auto &material = materials[i];
        const auto &pipeline = material->GetPipeline();

        DrawData cmd = DrawData{
            pipeline, material, mesh,
            DrawData::VertexPushConstants{
                parentTransform, glm::transpose(glm::inverse(parentTransform)),
                mesh->GetMeshletCount()}};

        drawList.push_back(cmd);
    }

    for (const auto &child : children) {
        FlattenModel(child, parentTransform, drawList);
    }
}

Graphics::Graphics(SceneResizedEvent *framebufferResizedEvent)
    : mFramebufferResizedEvent(framebufferResizedEvent), mBloomPass(10),
      mShadowMapping(2048, 4) {}

void Graphics::SetSkySettings(const SkySettings &skySettings) {
    mSkySettings = skySettings;

    mSkyDirectionalLight->Light.Direction =
        glm::normalize(-mSkySettings.SunPosition);
    mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;

    mDirectionalLightStorageBuffer->Update(&mSkyDirectionalLight->Light,
                                           mSkyDirectionalLight->Index);
}

DirectionalLightComponent Graphics::AddDirectionalLight() {
    auto component =
        DirectionalLightComponent(mDirectionalLightStorageBuffer->GetCount());

    mDirectionalLightStorageBuffer->PushBack(&component.Light);
    return component;
}

PointLightComponent Graphics::AddPointLight() {
    auto component = PointLightComponent(mPointLightStorageBuffer->GetCount());

    mPointLightStorageBuffer->PushBack(&component.Light);

    return component;
}

SpotLightComponent Graphics::AddSpotLight() {
    auto component = SpotLightComponent(mSpotLightStorageBuffer->GetCount());

    mSpotLightStorageBuffer->PushBack(&component.Light);
    return component;
}

void Graphics::RemoveDirectionalLight(
    DirectionalLightComponent &lightComponent) {
    mDirectionalLightStorageBuffer->Remove(lightComponent.Index);
}

void Graphics::RemovePointLight(PointLightComponent &lightComponent) {
    mPointLightStorageBuffer->Remove(lightComponent.Index);
}

void Graphics::RemoveSpotLight(SpotLightComponent &lightComponent) {
    mSpotLightStorageBuffer->Remove(lightComponent.Index);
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
            std::unique_ptr<UniformBuffer<CameraVert>>(
                UniformBuffer<CameraVert>::Create()));

        mCameraFragUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CameraFrag>>(
                UniformBuffer<CameraFrag>::Create()));
    }

    mAmbientLightUniformBuffer = std::unique_ptr<UniformBuffer<AmbientLight>>(
        UniformBuffer<AmbientLight>::Create());
    mAmbientLightUniformBuffer->Update(&mAmbientLight);

    mDirectionalLightStorageBuffer =
        std::unique_ptr<StorageBuffer<DirectionalLight>>(
            StorageBuffer<DirectionalLight>::Create(1024));

    mPointLightStorageBuffer = std::unique_ptr<StorageBuffer<PointLight>>(
        StorageBuffer<PointLight>::Create(1024));

    mSpotLightStorageBuffer = std::unique_ptr<StorageBuffer<SpotLight>>(
        StorageBuffer<SpotLight>::Create(1024));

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

    mSkyDirectionalLight = new DirectionalLightComponent(
        mDirectionalLightStorageBuffer->GetCount());

    mSkyDirectionalLight->Light.Direction =
        glm::normalize(-mSkySettings.SunPosition);
    mSkyDirectionalLight->Light.Color = vec3(1.0f, 0.98f, 0.95f);
    mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;
    mSkyDirectionalLight->Light.ShadowMapIndex = 0;
    mSkyDirectionalLight->Modified = true;

    mDirectionalLightStorageBuffer->PushBack(&(mSkyDirectionalLight->Light));

    OnResize(framebufferSize);
}

void Graphics::OnDetach() {}

void Graphics::OnUpdate(f32 dt) {
    Profiler::Get().StartScoped("Graphics Update");

    u32 frameIndex =
        Application::Get()->GetCommandBuffer()->GetCurrentFrameIndex();

    CameraVert cameraData{.ViewProj = mCamera->GetProjectionMatrix() *
                                      mCamera->GetViewMatrix()};

    mCameraUniformBuffers[frameIndex]->Update(&cameraData);

    CameraFrag cameraFrag;
    cameraFrag.View = mCamera->GetViewMatrix();
    cameraFrag.Position = mCamera->GetPosition();
    mCameraFragUniformBuffers[frameIndex]->Update(&cameraFrag);

    mSkySettings.InverseViewProjection = glm::inverse(cameraData.ViewProj);

    mSkyUniformBuffer->Update(&mSkySettings);

    auto scene = Application::Get()->GetActiveScene();
    scene->ForEach<TransformComponent, DirectionalLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            DirectionalLightComponent &light) {
            vec3 direction = transform.Direction();
            if (light.Light.Direction != direction || light.Modified) {
                light.Light.Direction = direction;

                light.Light.Direction = direction;
                mDirectionalLightStorageBuffer->Update(&light.Light,
                                                       light.Index);

                light.Modified = false;
            }
        });

    scene->ForEach<TransformComponent, PointLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            PointLightComponent &light) {
            if (light.Light.Position != transform.Position || light.Modified) {
                light.Light.Position = transform.Position;

                mPointLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });

    scene->ForEach<TransformComponent, SpotLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            SpotLightComponent &light) {
            vec3 direction = transform.Direction();

            if (light.Light.Position != transform.Position ||
                light.Light.Direction != direction || light.Modified) {
                light.Light.Position = transform.Position;
                light.Light.Direction = direction;

                mSpotLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });
}

void Graphics::OnRender(f32 dt) {
    Profiler::Get().StartScoped("Graphics Render");

    if (!mCamera) {
        return;
    }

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
            passData.shadowMap = builder.CreateTexture(
                "ShadowMap", {.Size = uvec3(mShadowMapping.GetResolution(),
                                            mShadowMapping.GetResolution(), 1),
                              .Format = ImageFormat::D32_SFLOAT,
                              .ArrayLayers = mShadowMapping.GetCascadeCount()});
            builder.WriteTexture(
                passData.shadowMap,
                RenderGraph::ResourceUsage::DepthStencilAttachment);
            mShadowMapHandle = passData.shadowMap;
        },
        [this](ShadowPassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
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
        [this, imageCount](ScenePassData &passData,
                           const RenderGraph::ExecuteContext &ctx,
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
                    FlattenModel(model.Model, transform.Model(), drawData);
                });

            if (!drawData.empty()) {
                SortDrawData(drawData);

                if (!mGlobalDescriptorSet) {
                    mGlobalDescriptorSet =
                        std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                            drawData[0].pipeline.Get(), 0, imageCount));

                    for (u32 i = 0; i < imageCount; i++) {
                        mGlobalDescriptorSet->BindUniformBuffer(
                            "Camera", mCameraUniformBuffers[i].get(), i);

                        mGlobalDescriptorSet->BindUniformBuffer(
                            "CameraFrag", mCameraFragUniformBuffers[i].get(),
                            i);

                        mGlobalDescriptorSet->BindUniformBuffer(
                            "AmbientLight", mAmbientLightUniformBuffer.get(),
                            i);

                        mGlobalDescriptorSet->BindStorageBuffer(
                            "DirectionalLights",
                            mDirectionalLightStorageBuffer.get(), i);

                        mGlobalDescriptorSet->BindStorageBuffer(
                            "PointLights", mPointLightStorageBuffer.get(), i);

                        mGlobalDescriptorSet->BindStorageBuffer(
                            "SpotLights", mSpotLightStorageBuffer.get(), i);

                        mGlobalDescriptorSet->BindUniformBuffer(
                            "CascadeData", mCascadeDataUniformBuffers[i].get(),
                            i);

                        mGlobalDescriptorSet->BindTexture(
                            "uShadowMap", mShadowMapTextures[i].get(), i,
                            ImageLayout::ShaderReadOnly);
                    }
                }

                DrawData::FragmentPushConstants fragmentPushConstants;
                fragmentPushConstants.numDirectionalLights =
                    mDirectionalLightStorageBuffer->GetCount();
                fragmentPushConstants.numPointLights =
                    mPointLightStorageBuffer->GetCount();
                fragmentPushConstants.numSpotLights =
                    mSpotLightStorageBuffer->GetCount();

                DrawMinBindings(cmd, mGlobalDescriptorSet, drawData,
                                fragmentPushConstants, mCamera);
            }

            mSkyPipeline->Bind(cmd, passData.extent, {0, 0});

            mSkyPipeline->BindDescriptorSet(cmd, mSkyDescriptorSet, frameIndex);

            cmd->Draw(3);

            cmd->EndRendering();
        });

    struct BloomPassData {
        RenderGraph::ResourceID scene;
        RenderGraph::ResourceID bloom;
    };

    mRenderGraph.AddPass<BloomPassData>(
        "Bloom", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       BloomPassData &passData) {
            passData.scene = mSceneColorHandle;
            passData.bloom = builder.CreateTexture(
                "Bloom", {.Size = uvec3(extent, 1),
                          .Format = ImageFormat::R16G16B16A16_SFLOAT,
                          .MipLevels = mBloomPass.GetMipLevels(),
                          .SeparateViews = true});
            builder.ReadTexture(passData.scene,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.bloom,
                                 RenderGraph::ResourceUsage::ComputeWrite);
            mBloomHandle = passData.bloom;
        },
        [this](BloomPassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            mBloomPass.Render(cmd);
        });

    struct CompositePassData {
        RenderGraph::ResourceID scene;
        RenderGraph::ResourceID bloom;
        RenderGraph::ResourceID output;
        uvec2 extent;
    };

    mRenderGraph.AddPass<CompositePassData>(
        "Composite", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       CompositePassData &passData) {
            passData.scene = mSceneColorHandle;
            passData.bloom = mBloomHandle;
            passData.output = builder.CreateTexture(
                "Composite", {.Size = uvec3(extent, 1),
                              .Format = ImageFormat::R8G8B8A8_UNORM});
            builder.ReadTexture(passData.scene,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(passData.bloom,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.output,
                                 RenderGraph::ResourceUsage::ComputeWrite);
            passData.extent = extent;
            mCompositeHandle = passData.output;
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

    struct OutputPassData {
        RenderGraph::ResourceID composite;
    };

    mRenderGraph.AddPass<OutputPassData>(
        "Output", RenderGraph::PassType::Transfer,
        [this](RenderGraph::RenderGraphBuilder &builder,
               OutputPassData &passData) {
            passData.composite = mCompositeHandle;
            builder.ReadTexture(passData.composite,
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

    mGlobalDescriptorSet = nullptr;
}
} // namespace SnowEngine