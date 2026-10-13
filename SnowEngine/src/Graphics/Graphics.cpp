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
#include "Graphics/MeshManager.h"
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

    mat4 model;
    mat4 transposeInverseModel;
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

struct PipelineBatch {
    Asset<Pipeline> pipeline;
    u32 start{0};
    u32 count{0};
    b8 isPbr{false};
};

void FillIndirectBuffers(
    const std::vector<DrawData> &drawData,
    StorageBuffer<MeshDrawInstance> *instanceBuffer,
    IndirectBuffer<MeshTasksIndirectCommand> *indirectBuffer,
    std::vector<PipelineBatch> &outBatches) {
    u32 drawCount = static_cast<u32>(drawData.size());

    std::vector<MeshDrawInstance> instances(drawCount);
    std::vector<MeshTasksIndirectCommand> commands(drawCount);
    for (u32 i = 0; i < drawCount; i++) {
        const DrawData &data = drawData[i];
        instances[i].Model = data.model;
        instances[i].TransposeInverseModel = data.transposeInverseModel;
        instances[i].MeshletCount = data.mesh->GetMeshletCount();
        instances[i].MaterialIndex = data.material->GetMaterialIndex();
        instances[i].MeshIndex = data.mesh->GetMeshIndex();
        instances[i]._padding = 0;
        commands[i].GroupCountX = data.mesh->GetMeshletCount();
        commands[i].GroupCountY = 1;
        commands[i].GroupCountZ = 1;
    }
    instanceBuffer->Update(instances.data(), 0, drawCount);
    indirectBuffer->Update(commands.data(), 0, drawCount);

    outBatches.clear();
    for (u32 i = 0; i < drawCount;) {
        u32 j = i + 1;
        while (j < drawCount && drawData[j].pipeline == drawData[i].pipeline) {
            j++;
        }
        outBatches.push_back(
            {drawData[i].pipeline, i, j - i, drawData[i].material->IsPbr()});
        i = j;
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

        mTaskCameraBuffers.push_back(
            std::unique_ptr<UniformBuffer<TaskCameraData>>(
                UniformBuffer<TaskCameraData>::Create()));

        mLightCountsBuffers.push_back(
            std::unique_ptr<UniformBuffer<LightCounts>>(
                UniformBuffer<LightCounts>::Create()));

        mRayTraceCameraBuffers.push_back(
            std::unique_ptr<UniformBuffer<RayTraceCameraData>>(
                UniformBuffer<RayTraceCameraData>::Create()));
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

    Asset<Shader> rayTraceShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/rayTrace.comp", ShaderStage::Compute);

    mRayTracePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(rayTraceShader));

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

    if (frameIndex < mTaskCameraBuffers.size()) {
        TaskCameraData taskCamera{
            .ViewProj = currentViewProj,
            .FrustumPlanes = mCamera->GetFrustumPlanes(),
        };
        mTaskCameraBuffers[frameIndex]->Update(&taskCamera);
    }

    if (frameIndex < mLightCountsBuffers.size()) {
        LightCounts lightCounts{
            .NumDirectionalLights = mLightManager.GetDirectionalLightCount(),
            .NumPointLights = mLightManager.GetPointLightCount(),
            .NumSpotLights = mLightManager.GetSpotLightCount(),
        };
        mLightCountsBuffers[frameIndex]->Update(&lightCounts);
    }

    if (frameIndex < mRayTraceCameraBuffers.size()) {
        RayTraceCameraData rayTraceCamera{
            .ViewProj = currentViewProj,
            .InvViewProj = glm::inverse(currentViewProj),
        };
        mRayTraceCameraBuffers[frameIndex]->Update(&rayTraceCamera);
    }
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

    struct GPassData {
        RenderGraph::ResourceID color;
        RenderGraph::ResourceID normal;
        RenderGraph::ResourceID depth;
        uvec2 extent;
        Asset<Pipeline> pipeline{};
    };

    mRenderGraph.AddPass<GPassData>(
        "G-Pass", RenderGraph::PassType::Graphics,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       GPassData &passData) {
            passData.color = builder.CreateTexture(
                "GPassColor", {.Size = uvec3(extent, 1),
                               .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.normal = builder.CreateTexture(
                "GPassNormal", {.Size = uvec3(extent, 1),
                                .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.depth = builder.CreateTexture(
                "GPassDepth",
                {.Size = uvec3(extent, 1), .Format = ImageFormat::D32_SFLOAT});
            builder.WriteTexture(passData.color,
                                 RenderGraph::ResourceUsage::ColorAttachment);
            builder.WriteTexture(passData.normal,
                                 RenderGraph::ResourceUsage::ColorAttachment);
            builder.WriteTexture(
                passData.depth,
                RenderGraph::ResourceUsage::DepthStencilAttachment);

            passData.extent = extent;

            mGColorHandle = passData.color;
            mGNormalHandle = passData.normal;
            mGDepthHandle = passData.depth;

            Asset<Shader> gPassTaskShader = AssetLoader::LoadShader(
                "SnowEngine/assets/shaders/meshletCuller.task",
                ShaderStage::Task);
            Asset<Shader> gPassMeshShader = AssetLoader::LoadShader(
                "SnowEngine/assets/shaders/default.mesh", ShaderStage::Mesh);
            Asset<Shader> gPassFragmentShader = AssetLoader::LoadShader(
                "SnowEngine/assets/shaders/gBuffers.frag",
                ShaderStage::Fragment);

            passData.pipeline = AssetLoader::LoadPipeline(
                "GPassPipeline", std::shared_ptr<Pipeline>(nullptr));
            if (!passData.pipeline.IsValid()) {
                auto *pipeline = Pipeline::CreateDynamic(
                    {gPassTaskShader, gPassMeshShader, gPassFragmentShader},
                    {
                        .ColorAttachmentFormats =
                            {ImageFormat::R16G16B16A16_SFLOAT,
                             ImageFormat::R16G16B16A16_SFLOAT},
                        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
                    });
                passData.pipeline = AssetLoader::LoadPipeline(
                    "GPassPipeline", std::shared_ptr<Pipeline>(pipeline));
            }
        },
        [this](GPassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();
            auto scene = Application::Get()->GetActiveScene();

            cmd->BeginRendering(
                {
                    .ColorTargets{
                        {
                            .Image = ctx.GetTexture(passData.color).get(),
                            .ClearValue = {{0.0f, 0.0f, 0.0f, 1.0f}},
                        },
                        {
                            .Image = ctx.GetTexture(passData.normal).get(),
                            .ClearValue = {{0.0f, 0.0f, 0.0f, 1.0f}},
                        }},
                    .DepthTarget{
                        .Image = ctx.GetTexture(passData.depth).get(),
                        .ClearValue = {{1.0f, 0}},
                    },
                },
                passData.extent);

            std::vector<DrawData> drawData;
            scene->ForEach<TransformComponent, ModelComponent>(
                [&](Entity entity, const TransformComponent &transform,
                    const ModelComponent &model) {
                    const mat4 currentModel = transform.Model();
                    const mat4 transposeInverse =
                        glm::transpose(glm::inverse(currentModel));
                    auto modelDrawData = ModelVisitor::TraverseModel<DrawData>(
                        model.Model, [&](const Asset<Model> &model) {
                            std::vector<DrawData> result;
                            for (u32 i{0}; i < model->Meshes().size(); i++) {
                                const auto &mesh = model->Meshes()[i];
                                const auto &material = model->Materials()[i];

                                DrawData data{
                                    .pipeline = passData.pipeline,
                                    .material = material,
                                    .mesh = mesh,
                                    .model = currentModel,
                                    .transposeInverseModel = transposeInverse,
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

                u32 drawCount = static_cast<u32>(drawData.size());
                u32 imageCount =
                    Application::Get()->GetSurface()->GetImageCount();
                MeshManager::Get().EnsureIndirectCapacity(
                    frameIndex, imageCount, drawCount);

                std::vector<PipelineBatch> batches;
                FillIndirectBuffers(
                    drawData, MeshManager::Get().GetInstanceBuffer(frameIndex),
                    MeshManager::Get().GetIndirectBuffer(frameIndex), batches);

                StorageBuffer<MeshBufferAddresses> *meshAddresses =
                    MeshManager::Get().GetAddressBuffer();

                for (const PipelineBatch &batch : batches) {
                    std::shared_ptr<DescriptorSet> unified =
                        MaterialManager::Get().GetOrCreateDescriptorSet(
                            batch.pipeline, batch.isPbr);

                    batch.pipeline->Bind(cmd, passData.extent, {0, 0});

                    unified->BindUniformBuffer(
                        "Camera", mCameraUniformBuffers[frameIndex].get(),
                        frameIndex);

                    unified->BindStorageBuffer(
                        "DrawInstances", 0,
                        MeshManager::Get().GetInstanceBuffer(frameIndex),
                        frameIndex, batch.start, batch.count);

                    if (meshAddresses) {
                        unified->BindStorageBuffer("MeshAddresses",
                                                   meshAddresses, frameIndex);
                    }

                    if (frameIndex < mTaskCameraBuffers.size()) {
                        unified->BindUniformBuffer(
                            "TaskCamera", mTaskCameraBuffers[frameIndex].get(),
                            frameIndex);
                    }

                    batch.pipeline->BindDescriptorSet(cmd, unified, frameIndex);

                    cmd->DrawMeshTasksIndirect(
                        *MeshManager::Get().GetIndirectBuffer(frameIndex),
                        batch.count,
                        static_cast<u64>(batch.start) *
                            sizeof(MeshTasksIndirectCommand));
                }
            }

            cmd->EndRendering();
        });

    struct ProbePassData {
        RenderGraph::ResourceID probeDepths;
        RenderGraph::ResourceID probeNormals;
        uvec2 probeExtent;
    };

    mRenderGraph.AddPass<ProbePassData>(
        "Probe Placement", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       ProbePassData &passData) {
            passData.probeExtent = uvec2(std::ceilf(extent.x / 16.0f),
                                         std::ceilf(extent.y / 16.0f));

            passData.probeDepths = builder.CreateTexture(
                "ProbeDepths", {.Size = uvec3(passData.probeExtent.x,
                                              passData.probeExtent.y, 1),
                                .Format = ImageFormat::R32_SFLOAT});
            passData.probeNormals = builder.CreateTexture(
                "ProbeNormals", {.Size = uvec3(passData.probeExtent.x,
                                               passData.probeExtent.y, 1),
                                 .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);

            builder.WriteTexture(passData.probeDepths,
                                 RenderGraph::ResourceUsage::ShaderWrite);
            builder.WriteTexture(passData.probeNormals,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mProbeDepthHandle = passData.probeDepths;
            mProbeNormalsHandle = passData.probeNormals;
        },
        [this](ProbePassData &passData, const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 dispatchX =
                static_cast<u32>(std::ceilf(passData.probeExtent.x / 8.0f));
            u32 dispatchY =
                static_cast<u32>(std::ceilf(passData.probeExtent.y / 8.0f));
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            mProbePlacer.EnsureCapacity(
                Application::Get()->GetSurface()->GetImageCount());

            std::shared_ptr<Image> depthImage = ctx.GetTexture(mGDepthHandle);
            std::shared_ptr<Image> normalImage = ctx.GetTexture(mGNormalHandle);
            std::shared_ptr<Image> outDepths =
                ctx.GetTexture(passData.probeDepths);
            std::shared_ptr<Image> outNormals =
                ctx.GetTexture(passData.probeNormals);

            Texture *depthTexture =
                mProbePlacer.GetDepthTexture(frameIndex, depthImage);
            Texture *normalTexture =
                mProbePlacer.GetNormalTexture(frameIndex, normalImage);
            if (!depthTexture || !normalTexture || !outDepths || !outNormals) {
                return;
            }

            const std::shared_ptr<DescriptorSet> &descriptorSet =
                mProbePlacer.GetDescriptorSet();
            descriptorSet->BindTexture("gDepthTexture", depthTexture,
                                       frameIndex, ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("gNormalTexture", normalTexture,
                                       frameIndex, ImageLayout::ShaderReadOnly);
            descriptorSet->BindImage("outProbeDepths", outDepths.get(),
                                     frameIndex, ImageLayout::General);
            descriptorSet->BindImage("outProbeNormals", outNormals.get(),
                                     frameIndex, ImageLayout::General);

            mProbePlacer.GetPipeline()->Bind(cmd);
            mProbePlacer.GetPipeline()->BindDescriptorSet(cmd, descriptorSet);
            mProbePlacer.GetPipeline()->Dispatch(cmd,
                                                 {dispatchX, dispatchY, 1});
        });

    struct RayTracePassData {
        RenderGraph::ResourceID radianceAtlas;
        uvec2 probeExtent;
    };

    mRenderGraph.AddPass<RayTracePassData>(
        "Ray Trace", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       RayTracePassData &passData) {
            passData.probeExtent = uvec2(std::ceilf(extent.x / 16.0f),
                                         std::ceilf(extent.y / 16.0f));
            uvec2 atlasExtent = passData.probeExtent * 16u;

            passData.radianceAtlas = builder.CreateTexture(
                "RayRadianceAtlas",
                {.Size = uvec3(atlasExtent, 1),
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mProbeDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeNormalsHandle,
                                RenderGraph::ResourceUsage::ShaderRead);

            builder.WriteTexture(passData.radianceAtlas,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mRayAtlasHandle = passData.radianceAtlas;
        },
        [this](RayTracePassData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            const TopLevelAccelerationStructure *tlas =
                mRayTracing.GetTopLevelAccelerationStructure();
            if (!tlas || !mRayTraceDescriptorSet ||
                frameIndex >= mRayTraceCameraBuffers.size() ||
                frameIndex >= mRayProbeDepthTextures.size() ||
                frameIndex >= mRayProbeNormalTextures.size()) {
                return;
            }

            std::shared_ptr<Image> atlasImage =
                ctx.GetTexture(passData.radianceAtlas);
            if (!atlasImage) {
                return;
            }

            mRayTraceDescriptorSet->BindUniformBuffer(
                "CameraFrag", mRayTraceCameraBuffers[frameIndex].get(),
                frameIndex);
            mRayTraceDescriptorSet->BindTexture(
                "uProbeDepths", mRayProbeDepthTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mRayTraceDescriptorSet->BindTexture(
                "uProbeNormals", mRayProbeNormalTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mRayTraceDescriptorSet->BindAccelerationStructure(3u, tlas,
                                                              frameIndex);
            mRayTraceDescriptorSet->BindStorageBuffer(
                "PbrMaterials", MaterialManager::Get().GetPbrMaterialsBuffer(),
                frameIndex);
            mRayTraceDescriptorSet->BindStorageBuffer(
                "DefaultMaterials",
                MaterialManager::Get().GetDefaultMaterialsBuffer(), frameIndex);
            mRayTraceDescriptorSet->BindImage("outRadianceAtlas",
                                              atlasImage.get(), frameIndex,
                                              ImageLayout::General);

            mRayTracePipeline->Bind(cmd);
            mRayTracePipeline->BindDescriptorSet(cmd, mRayTraceDescriptorSet);
            mRayTracePipeline->Dispatch(
                cmd, uvec2{passData.probeExtent.x, passData.probeExtent.y});
        });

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
                    const mat4 transposeInverse =
                        glm::transpose(glm::inverse(currentModel));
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
                                    .model = currentModel,
                                    .transposeInverseModel = transposeInverse,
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

                u32 drawCount = static_cast<u32>(drawData.size());
                u32 imageCount =
                    Application::Get()->GetSurface()->GetImageCount();
                MeshManager::Get().EnsureIndirectCapacity(
                    frameIndex, imageCount, drawCount);

                std::vector<PipelineBatch> batches;
                FillIndirectBuffers(
                    drawData, MeshManager::Get().GetInstanceBuffer(frameIndex),
                    MeshManager::Get().GetIndirectBuffer(frameIndex), batches);

                StorageBuffer<MeshBufferAddresses> *meshAddresses =
                    MeshManager::Get().GetAddressBuffer();

                for (const PipelineBatch &batch : batches) {
                    std::shared_ptr<DescriptorSet> unified =
                        MaterialManager::Get().GetOrCreateDescriptorSet(
                            batch.pipeline, batch.isPbr);

                    batch.pipeline->Bind(cmd, passData.extent, {0, 0});

                    unified->BindUniformBuffer(
                        "Camera", mCameraUniformBuffers[frameIndex].get(),
                        frameIndex);

                    unified->BindUniformBuffer(
                        "CameraFrag",
                        mCameraFragUniformBuffers[frameIndex].get(),
                        frameIndex);

                    unified->BindUniformBuffer("AmbientLight",
                                               mAmbientLightUniformBuffer.get(),
                                               frameIndex);

                    mLightManager.BindToDescriptorSet(
                        unified, frameIndex, "DirectionalLights", "PointLights",
                        "SpotLights");

                    unified->BindUniformBuffer(
                        "CascadeData",
                        mCascadeDataUniformBuffers[frameIndex].get(),
                        frameIndex);

                    unified->BindTexture(
                        "uShadowMap", mShadowMapTextures[frameIndex].get(),
                        frameIndex, ImageLayout::ShaderReadOnly);

                    unified->BindStorageBuffer(
                        "DrawInstances", 0,
                        MeshManager::Get().GetInstanceBuffer(frameIndex),
                        frameIndex, batch.start, batch.count);

                    if (meshAddresses) {
                        unified->BindStorageBuffer("MeshAddresses",
                                                   meshAddresses, frameIndex);
                    }

                    if (frameIndex < mTaskCameraBuffers.size()) {
                        unified->BindUniformBuffer(
                            "TaskCamera", mTaskCameraBuffers[frameIndex].get(),
                            frameIndex);
                    }

                    if (frameIndex < mLightCountsBuffers.size()) {
                        unified->BindUniformBuffer(
                            "LightCounts",
                            mLightCountsBuffers[frameIndex].get(), frameIndex);
                    }

                    batch.pipeline->BindDescriptorSet(cmd, unified, frameIndex);

                    cmd->DrawMeshTasksIndirect(
                        *MeshManager::Get().GetIndirectBuffer(frameIndex),
                        batch.count,
                        static_cast<u64>(batch.start) *
                            sizeof(MeshTasksIndirectCommand));
                }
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
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGColorHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeNormalsHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mRayAtlasHandle,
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

    mRayTraceDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mRayTracePipeline.get(), 0, imageCount));
    mRayProbeDepthTextures.resize(imageCount);
    mRayProbeNormalTextures.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mRayProbeDepthTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mProbeDepthHandle, i));
        mRayProbeNormalTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mProbeNormalsHandle, i));
    }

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