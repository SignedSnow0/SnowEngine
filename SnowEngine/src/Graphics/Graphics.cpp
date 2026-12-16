#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include <unordered_map>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Logger.h"
#include "Core/Profiler.h"
#include "Core/Scene.h"
#include "Graphics/GpuCulling.h"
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
    mat4 prevModel;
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
        instances[i].PrevModel = data.prevModel;
        instances[i].MeshletCount = data.mesh->GetMeshletCount();
        instances[i].MaterialIndex = data.material->GetMaterialIndex();
        instances[i].MeshIndex = data.mesh->GetMeshIndex();
        instances[i]._padding = 0;
        // meshletCuller.task runs with local_size_x = 32: one task workgroup
        // covers up to 32 meshlets.
        commands[i].GroupCountX = (data.mesh->GetMeshletCount() + 31) / 32;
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
        outBatches.push_back({drawData[i].pipeline, i, j - i});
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

    if (mSkyDirectionalLight) {
        const f32 len = glm::length(mSkySettings.SunPosition);
        const vec3 sunDir = len > 1e-5f ? (mSkySettings.SunPosition / len)
                                        : vec3(0.0f, 1.0f, 0.0f);
        mSkyDirectionalLight->Light.Direction = -sunDir;
        mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;

        mLightManager.UpdateDirectionalLight(*mSkyDirectionalLight);
    }
}

void Graphics::OnAttach() {
    u32 imageCount = Application::Get()->GetFrameCount();
    uvec2 framebufferSize = Application::Get()->GetViewportExtent();

    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    Asset<Shader> compositeShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/composite.comp", ShaderStage::Compute);

    mCompositePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(compositeShader, "CompositePipeline"));

    Asset<Shader> pbrShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/pbrDeferred.comp", ShaderStage::Compute);

    mPbrPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(pbrShader, "PbrPipeline"));

    Asset<Shader> hzbShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/hzbDownsample.comp", ShaderStage::Compute);

    mHzbPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(hzbShader, "HzbDownsamplePipeline"));

    mGI.OnAttach(imageCount);
    mGpuCulling.Initialize(imageCount);

    for (u32 i = 0; i < imageCount; i++) {
        mCameraUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<VertexCameraData>>(
                UniformBuffer<VertexCameraData>::Create(
                    nullptr, nullptr, "CameraUBO_" + std::to_string(i))));

        mCameraFragUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<FragmentCameraData>>(
                UniformBuffer<FragmentCameraData>::Create(
                    nullptr, nullptr, "CameraFragUBO_" + std::to_string(i))));

        mTaskCameraBuffers.push_back(
            std::unique_ptr<UniformBuffer<TaskCameraData>>(
                UniformBuffer<TaskCameraData>::Create(
                    nullptr, nullptr, "TaskCameraUBO_" + std::to_string(i))));

        mLightCountsBuffers.push_back(
            std::unique_ptr<UniformBuffer<LightCounts>>(
                UniformBuffer<LightCounts>::Create(
                    nullptr, nullptr, "LightCountsUBO_" + std::to_string(i))));

        mCascadeDataUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CascadeData>>(
                UniformBuffer<CascadeData>::Create(
                    nullptr, nullptr, "CascadeDataUBO_" + std::to_string(i))));
    }

    mSkyUniformBuffer = std::unique_ptr<UniformBuffer<SkySettings>>(
        UniformBuffer<SkySettings>::Create(nullptr, nullptr, "SkyUBO"));

    OnResize(framebufferSize);
}

void Graphics::OnDetach() {
    delete mSkyDirectionalLight;
    mSkyDirectionalLight = nullptr;
}

void Graphics::OnUpdate(f32 dt) {
    (void)dt;
    auto profileScope = Profiler::Get().StartScoped("Graphics Update");

    u32 frameIndex =
        Application::Get()->GetCommandBuffer()->GetCurrentFrameIndex();

    mat4 currentViewProj =
        mCamera->GetProjectionMatrix() * mCamera->GetViewMatrix();
    if (!mHasPrevFrame) {
        mPrevViewProj = currentViewProj;
        mHasPrevFrame = true;
    }
    mCurrentViewProj = currentViewProj;
    VertexCameraData cameraData{
        .ViewProj = currentViewProj,
        .PrevViewProj = mPrevViewProj,
    };

    mCameraUniformBuffers[frameIndex]->Update(&cameraData);

    FragmentCameraData cameraFrag{
        .View = mCamera->GetViewMatrix(),
        .InverseViewProjection = glm::inverse(cameraData.ViewProj),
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

    mGI.OnUpdate(mCamera, frameIndex);
}

void Graphics::OnRender(f32 dt) {
    (void)dt;
    auto profileScope = Profiler::Get().StartScoped("Graphics Render");

    if (!mCamera) {
        return;
    }

    mGI.GetRayTracing().Update();

    // Build and upload the shared GPU scene once per frame. Every cull
    // dispatch (main view, each shadow cascade) reads this buffer instead of
    // flattening the scene again.
    auto activeScene = Application::Get()->GetActiveScene();
    // Use swapchain image index (from command buffer) for all per-frame resources
    u32 frameIndex = Application::Get()->GetCommandBuffer()->GetCurrentFrameIndex();
    u32 imageCount = Application::Get()->GetFrameCount();

    if (mSlotTotalVertices.size() != imageCount) {
        mSlotTotalVertices.assign(imageCount, 0);
        mSlotTotalInstances.assign(imageCount, 0);
        mSlotTotalMeshlets.assign(imageCount, 0);
        mSlotHasStats.assign(imageCount, false);
    }

    // The image slot was re-acquired this frame, so the submission that last
    // used its counters has completed. Read it before this frame's cull
    // dispatches zero and rewrite the buffer.
    if (mUseGpuCulling && activeScene) {
        CollectRenderStats(frameIndex);
    } else {
        mGpuCulling.ResetStats();
        ResetRenderStats();
    }

    if (mUseGpuCulling && activeScene) {
        std::vector<GpuEntity> entities =
            GpuScene::BuildEntities(activeScene, mPrevModelMatrices);

        // Totals describe the meshlet work a fully visible scene would
        // process, matching what the task shader counts per view.
        u32 entityCount = 0;
        u32 totalVertices = 0;
        u32 totalMeshlets = 0;
        std::unordered_map<u32, u32> meshletVertexCounts;

        for (const auto &entity : entities) {
            if (entity.MeshletCount == 0) {
                continue;
            }

            entityCount++;
            totalMeshlets += entity.MeshletCount;

            auto it = meshletVertexCounts
                          .try_emplace(entity.MeshIndex,
                                       MeshManager::Get().GetMeshletVertexCount(
                                           entity.MeshIndex))
                          .first;
            totalVertices += it->second;
        }

        mTotalVertexCount = totalVertices;
        mTotalMeshletCount = totalMeshlets;
        mTotalInstanceCount = entityCount;

        // Pair the totals with this image slot. The next time the slot is
        // acquired, these still describe the frame whose counters get read.
        mSlotTotalVertices[frameIndex] = mTotalVertexCount;
        mSlotTotalInstances[frameIndex] = mTotalInstanceCount;
        mSlotTotalMeshlets[frameIndex] = mTotalMeshletCount;
        mSlotHasStats[frameIndex] = true;

        mGpuScene.EnsureCapacity(frameIndex, imageCount, entityCount);
        mGpuScene.Update(frameIndex, entities);
    } else if (frameIndex < mSlotHasStats.size()) {
        mSlotHasStats[frameIndex] = false;
    }

    mRenderGraph.Execute(Application::Get()->GetCommandBuffer());

    // Advance the previous view-projection for the next frame. Motion
    // vectors (and thus GI temporal accumulation) compare against this matrix.
    mPrevViewProj = mCurrentViewProj;

    if (activeScene) {
        std::unordered_map<u32, mat4> currentModels;
        activeScene->ForEach<TransformComponent, ModelComponent>(
            [&](Entity entity, const TransformComponent &transform,
                const ModelComponent &model) {
                currentModels[static_cast<u32>(entity.GetHandle())] =
                    transform.Model();
            });
        mPrevModelMatrices = std::move(currentModels);
    }
}

void Graphics::OnResize(uvec2 newSize) {
    mFramebufferSize = newSize;
    RebuildRenderGraph();
}

void Graphics::RebuildRenderGraph() {
    Application::Get()->WaitGpuIdle();

    u32 imageCount = Application::Get()->GetFrameCount();
    uvec2 extent = mFramebufferSize;

    // Swapchain image counts can change across resizes (surface format
    // changes); keep per-image GPU culling resources in sync.
    mGpuCulling.Resize(imageCount);

    mRenderGraph.Reset();

    // Ensure the mesh address buffer exists so descriptor sets can bind it.
    // Until meshes are registered via AssetLoader, we create a dummy with
    // zero-initialized addresses (no geometry will render until real meshes
    // are loaded).
    MeshManager::Get().EnsureAddressBuffer();

    // ------------------------------------------------------------------
    // Depth prepass: rasterizes the frustum-visible scene into a dedicated
    // depth target. Its depth feeds the HZB so the main cull can reject
    // objects hidden behind the current frame's geometry.
    // ------------------------------------------------------------------
    struct DepthPrepassData {
        ResourceHandle depth;
        uvec2 extent;
        Asset<Pipeline> pipeline{};
    };

    mRenderGraph.AddPass<DepthPrepassData>(
        "Depth Prepass", PassType::Graphics,
        [this, extent](RgBuilder &builder, DepthPrepassData &passData) {
            builder.SetAutoRendering(false);

            passData.depth = builder.CreateTexture(
                "DepthPrepass", {.Width = extent.x,
                                 .Height = extent.y,
                                 .Format = ImageFormat::D32_SFLOAT});
            builder.WriteTexture(passData.depth,
                                 ResourceUsage::DepthStencilAttachment,
                                 {
                                     .Load = AttachmentLoadOp::Clear,
                                     .Store = AttachmentStoreOp::Store,
                                     .Clear = ClearValue(1.0f, 0),
                                 });

            passData.extent = extent;
            mPrepassDepthHandle = passData.depth;

            Asset<Shader> taskShader = AssetLoader::LoadShader(
                "SnowEngine/assets/shaders/meshletCuller.task",
                ShaderStage::Task);
            Asset<Shader> meshShader = AssetLoader::LoadShader(
                "SnowEngine/assets/shaders/shadow.mesh", ShaderStage::Mesh);

            passData.pipeline = AssetLoader::LoadPipeline(
                "DepthPrepassPipeline", std::shared_ptr<Pipeline>(nullptr));
            if (!passData.pipeline.IsValid()) {
                auto *pipeline = Pipeline::CreateDynamic(
                    {taskShader, meshShader},
                    {
                        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
                    },
                    PipelineSettings(), "DepthPrepassPipeline");
                passData.pipeline = AssetLoader::LoadPipeline(
                    "DepthPrepassPipeline",
                    std::shared_ptr<Pipeline>(pipeline));
            }
            mPrepassPipeline = passData.pipeline;
        },
        [this](DepthPrepassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mUseGpuCulling || !mUseOcclusionCulling || !mCamera ||
                !Application::Get()->GetActiveScene()) {
                return;
            }

            u32 frameIndex = cmd->GetCurrentFrameIndex();
            mat4 view = mCamera->GetViewMatrix();
            mat4 proj = mCamera->GetProjectionMatrix();
            mat4 viewProj = proj * view;

            mGpuCulling.Record(cmd, GpuCulling::kPrepassView, frameIndex,
                               viewProj, view, proj, mCamera->GetFrustumPlanes(),
                               mGpuScene, mGpuScene.GetEntityCount(), nullptr,
                               {0, 0}, 0, false);

            auto *instances = mGpuCulling.GetDrawInstances(
                GpuCulling::kPrepassView, frameIndex);
            auto *indirect = mGpuCulling.GetIndirect(GpuCulling::kPrepassView,
                                                     frameIndex);
            auto *drawCount = mGpuCulling.GetDrawCount(
                GpuCulling::kPrepassView, frameIndex);

            cmd->BeginRendering(ctx.GetRenderTargets(), passData.extent);

            if (mPrepassDescriptorSet && instances && indirect && drawCount) {
                passData.pipeline->Bind(cmd, passData.extent, {0, 0});

                if (auto *meshAddresses =
                        MeshManager::Get().GetAddressBuffer()) {
                    mPrepassDescriptorSet->BindStorageBuffer(
                        "MeshAddresses", meshAddresses, frameIndex);
                }
                if (frameIndex < mTaskCameraBuffers.size()) {
                    mPrepassDescriptorSet->BindUniformBuffer(
                        "TaskCamera", mTaskCameraBuffers[frameIndex].get(),
                        frameIndex);
                }
                mPrepassDescriptorSet->BindStorageBuffer(
                    "DrawInstances", instances, frameIndex);

                if (auto *stats = mGpuCulling.GetDrawCount(
                        GpuCulling::kPrepassView, frameIndex)) {
                    mPrepassDescriptorSet->BindIndirectBuffer(17, stats,
                                                              frameIndex);
                }

                passData.pipeline->BindDescriptorSet(
                    cmd, mPrepassDescriptorSet, frameIndex);
                passData.pipeline->PushConstant(cmd, "PushConstants", &viewProj,
                                                sizeof(mat4));

                cmd->DrawMeshTasksIndirectCount(*indirect,
                                                indirect->GetCapacity(),
                                                *drawCount);
            }

            cmd->EndRendering();
        });

    if (mPrepassPipeline.IsValid()) {
        mPrepassDescriptorSet = std::shared_ptr<DescriptorSet>(
            DescriptorSet::Create(mPrepassPipeline.Get(), 0, imageCount));
    }

    // ------------------------------------------------------------------
    // HZB build: mip 0 is the max of 2x2 prepass depth texels, every later
    // mip is the max of the previous one.
    // ------------------------------------------------------------------
    struct HzbPassData {
        ResourceHandle depth;
        ResourceHandle hzb;
        uvec2 hzbExtent{0, 0};
        u32 mipCount{1};
    };

    mRenderGraph.AddPass<HzbPassData>(
        "HZB Build", PassType::Compute,
        [this, extent](RgBuilder &builder, HzbPassData &passData) {
            builder.ReadTexture(mPrepassDepthHandle,
                                ResourceUsage::ShaderRead);

            uvec2 hzbExtent{std::max(1u, (extent.x + 1) / 2),
                            std::max(1u, (extent.y + 1) / 2)};
            u32 maxDim = std::max(hzbExtent.x, hzbExtent.y);
            u32 mipCount = 1;
            while (maxDim > 1) {
                maxDim /= 2;
                ++mipCount;
            }

            passData.hzb = builder.CreateTexture(
                "Hzb", {.Width = hzbExtent.x,
                        .Height = hzbExtent.y,
                        .Format = ImageFormat::R32_SFLOAT,
                        .MipLevels = mipCount,
                        .SeparateViews = true});
            builder.WriteTexture(passData.hzb, ResourceUsage::ComputeWrite);

            passData.depth = mPrepassDepthHandle;
            passData.hzbExtent = hzbExtent;
            passData.mipCount = mipCount;

            mHzbHandle = passData.hzb;
            mHzbExtent = hzbExtent;
            mHzbMipCount = mipCount;
        },
        [this](HzbPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mUseGpuCulling || !mUseOcclusionCulling) {
                return;
            }

            u32 frameIndex = cmd->GetCurrentFrameIndex();
            if (frameIndex >= mHzbTextures.size() ||
                frameIndex >= mPrepassDepthTextures.size() ||
                mHzbDescriptorSets.size() != passData.mipCount) {
                return;
            }

            auto hzbImage = ctx.GetTexture(passData.hzb);
            Texture *prepassDepth = mPrepassDepthTextures[frameIndex].get();
            Texture *hzbTexture = mHzbTextures[frameIndex].get();
            if (!hzbImage || !prepassDepth || !hzbTexture) {
                return;
            }

            mHzbPipeline->Bind(cmd);

            for (u32 mip = 0; mip < passData.mipCount; ++mip) {
                const std::shared_ptr<DescriptorSet> &descriptorSet =
                    mHzbDescriptorSets[mip];
                if (!descriptorSet) {
                    continue;
                }

                uvec2 dstExtent{
                    std::max(1u, passData.hzbExtent.x >> mip),
                    std::max(1u, passData.hzbExtent.y >> mip),
                };

                if (mip == 0) {
                    descriptorSet->BindTexture(
                        0, prepassDepth, frameIndex,
                        ImageLayout::ShaderReadOnly);
                } else {
                    descriptorSet->BindTexture(0, hzbTexture, frameIndex,
                                               ImageLayout::ShaderReadOnly,
                                               mip - 1);
                }
                descriptorSet->BindImage(1, hzbImage.get(), frameIndex,
                                         ImageLayout::General, mip);

                mHzbPipeline->BindDescriptorSet(cmd, descriptorSet);
                mHzbPipeline->Dispatch(
                    cmd, uvec3((dstExtent.x + 7) / 8,
                               (dstExtent.y + 7) / 8, 1));

                // Make this mip's writes visible before the next level reads
                // them. The graph only barriers between passes, so the
                // intra-pass chain needs its own dependency. We transition
                // to SHADER_READ_ONLY_OPTIMAL because the shader samples with
                // a combined image sampler.
                if (mip + 1 < passData.mipCount) {
                    ImageBarrierInfo barrier{
                        .Image = hzbImage.get(),
                        .NewLayout = ImageLayout::ShaderReadOnly,
                        .BaseMipLevel = mip,
                        .MipLevelCount = 1,
                        .BaseArrayLayer = 0,
                        .LayerCount = 1,
                    };
                    cmd->PipelineBarrier({barrier}, {});
                }
            }

            // After all dispatches, the final mip is already in GENERAL from
            // the last write. Ensure the entire image transitions to
            // SHADER_READ_ONLY for the G-pass that reads it.
            ImageBarrierInfo finalBarrier{
                .Image = hzbImage.get(),
                .NewLayout = ImageLayout::ShaderReadOnly,
                .BaseMipLevel = 0,
                .MipLevelCount = passData.mipCount,
                .BaseArrayLayer = 0,
                .LayerCount = 1,
            };
            cmd->PipelineBarrier({finalBarrier}, {});
        });

    struct GPassData {
        ResourceHandle color;
        ResourceHandle normal;
        ResourceHandle motion;
        ResourceHandle depth;
        ResourceHandle metallicRoughnessAo;
        ResourceHandle emissive;
        uvec2 extent;
        Asset<Pipeline> pipeline{};
    };

    mRenderGraph.AddPass<GPassData>(
        "G-Pass", PassType::Graphics,
        [this, extent](RgBuilder &builder, GPassData &passData) {
            // The pass owns its rendering scope so the GPU cull dispatch can
            // be recorded before the graphics work begins.
            builder.SetAutoRendering(false);

            passData.color = builder.CreateTexture(
                "GPassColor", {.Width = extent.x,
                               .Height = extent.y,
                               .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.normal = builder.CreateTexture(
                "GPassNormal", {.Width = extent.x,
                                .Height = extent.y,
                                .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.motion = builder.CreateTexture(
                "GPassMotion", {.Width = extent.x,
                                .Height = extent.y,
                                .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.depth = builder.CreateTexture(
                "GPassDepth", {.Width = extent.x,
                               .Height = extent.y,
                               .Format = ImageFormat::D32_SFLOAT});
            passData.metallicRoughnessAo = builder.CreateTexture(
                "GPassMetallicRoughnessAo",
                {.Width = extent.x,
                 .Height = extent.y,
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.emissive = builder.CreateTexture(
                "GPassEmissive", {.Width = extent.x,
                                  .Height = extent.y,
                                  .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.WriteTexture(
                passData.color, ResourceUsage::ColorAttachment,
                {
                    .Load = AttachmentLoadOp::Clear,
                    .Store = AttachmentStoreOp::Store,
                    .Clear = ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f),
                });
            builder.WriteTexture(
                passData.normal, ResourceUsage::ColorAttachment,
                {
                    .Load = AttachmentLoadOp::Clear,
                    .Store = AttachmentStoreOp::Store,
                    .Clear = ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f),
                });
            builder.WriteTexture(
                passData.motion, ResourceUsage::ColorAttachment,
                {
                    .Load = AttachmentLoadOp::Clear,
                    .Store = AttachmentStoreOp::Store,
                    .Clear = ClearColorValue(0.0f, 0.0f, 0.0f, 0.0f),
                });
            builder.WriteTexture(passData.depth,
                                 ResourceUsage::DepthStencilAttachment,
                                 {
                                     .Load = AttachmentLoadOp::Clear,
                                     .Store = AttachmentStoreOp::Store,
                                     .Clear = ClearValue(1.0f, 0),
                                 });
            builder.WriteTexture(
                passData.metallicRoughnessAo, ResourceUsage::ColorAttachment,
                {
                    .Load = AttachmentLoadOp::Clear,
                    .Store = AttachmentStoreOp::Store,
                    .Clear = ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f),
                });
            builder.WriteTexture(
                passData.emissive, ResourceUsage::ColorAttachment,
                {
                    .Load = AttachmentLoadOp::Clear,
                    .Store = AttachmentStoreOp::Store,
                    .Clear = ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f),
                });

            // The main cull recorded in this pass samples the HZB built from
            // the depth prepass.
            builder.ReadTexture(mHzbHandle, ResourceUsage::ShaderRead);

            passData.extent = extent;

            mGColorHandle = passData.color;
            mGNormalHandle = passData.normal;
            mGMotionHandle = passData.motion;
            mGDepthHandle = passData.depth;
            mGMetallicRoughnessAoHandle = passData.metallicRoughnessAo;
            mGEmissiveHandle = passData.emissive;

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
                            {
                                ImageFormat::R16G16B16A16_SFLOAT,
                                ImageFormat::R16G16B16A16_SFLOAT,
                                ImageFormat::R16G16B16A16_SFLOAT,
                                ImageFormat::R16G16B16A16_SFLOAT,
                                ImageFormat::R16G16B16A16_SFLOAT,
                            },
                        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
                    },
                    PipelineSettings(), "GPassPipeline");
                passData.pipeline = AssetLoader::LoadPipeline(
                    "GPassPipeline", std::shared_ptr<Pipeline>(pipeline));
            }
        },
        [this](GPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();
            auto scene = Application::Get()->GetActiveScene();
            if (!scene) {
                return;
            }

            u32 imageCount =
                Application::Get()->GetFrameCount();

            if (mUseGpuCulling) {
                // The shared GPU scene was uploaded once in OnRender; record
                // only this view's cull dispatch here. The main view also
                // tests HZB occlusion against the depth prepass.
                mat4 view = mCamera->GetViewMatrix();
                mat4 proj = mCamera->GetProjectionMatrix();
                mGpuCulling.Record(
                    cmd, GpuCulling::kMainView, frameIndex, proj * view, view,
                    proj, mCamera->GetFrustumPlanes(), mGpuScene,
                    mGpuScene.GetEntityCount(),
                    frameIndex < mHzbTextures.size()
                        ? mHzbTextures[frameIndex].get()
                        : nullptr,
                    mHzbExtent, mHzbMipCount, mUseOcclusionCulling);
            }

            cmd->BeginRendering(ctx.GetRenderTargets(), passData.extent);

            if (mUseGpuCulling) {
                StorageBuffer<MeshBufferAddresses> *meshAddresses =
                    MeshManager::Get().GetAddressBuffer();

                std::shared_ptr<DescriptorSet> unified =
                    MaterialManager::Get().GetOrCreateDescriptorSet(
                        passData.pipeline);

                passData.pipeline->Bind(cmd, passData.extent, {0, 0});

                unified->BindUniformBuffer(
                    "Camera", mCameraUniformBuffers[frameIndex].get(),
                    frameIndex);

                unified->BindStorageBuffer("MeshAddresses", meshAddresses,
                                           frameIndex);

                if (frameIndex < mTaskCameraBuffers.size()) {
                    unified->BindUniformBuffer(
                        "TaskCamera", mTaskCameraBuffers[frameIndex].get(),
                        frameIndex);
                }

                if (auto *drawInstances = mGpuCulling.GetDrawInstances(
                        GpuCulling::kMainView, frameIndex)) {
                    unified->BindStorageBuffer("DrawInstances", drawInstances,
                                               frameIndex);
                }

                if (auto *stats = mGpuCulling.GetDrawCount(
                        GpuCulling::kMainView, frameIndex)) {
                    unified->BindIndirectBuffer(17, stats, frameIndex);
                }

                passData.pipeline->BindDescriptorSet(cmd, unified, frameIndex);

                auto *indirect = mGpuCulling.GetIndirect(
                    GpuCulling::kMainView, frameIndex);
                auto *drawCount = mGpuCulling.GetDrawCount(
                    GpuCulling::kMainView, frameIndex);
                if (indirect && drawCount) {
                    cmd->DrawMeshTasksIndirectCount(*indirect,
                                                    indirect->GetCapacity(),
                                                    *drawCount);
                }
            } else {
                // CPU-driven fallback: full draw list rebuilt and sorted
                // every frame.
                std::vector<DrawData> drawData;
                scene->ForEach<TransformComponent, ModelComponent>(
                    [&](Entity entity, const TransformComponent &transform,
                        const ModelComponent &model) {
                        const mat4 currentModel = transform.Model();
                        const mat4 transposeInverse =
                            glm::transpose(glm::inverse(currentModel));
                        mat4 prevModel = currentModel;
                        auto prevIt = mPrevModelMatrices.find(
                            static_cast<u32>(entity.GetHandle()));
                        if (prevIt != mPrevModelMatrices.end()) {
                            prevModel = prevIt->second;
                        }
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
                                        .prevModel = prevModel,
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
                    MeshManager::Get().EnsureIndirectCapacity(
                        frameIndex, imageCount, drawCount);

                    std::vector<PipelineBatch> batches;
                    FillIndirectBuffers(
                        drawData,
                        MeshManager::Get().GetInstanceBuffer(frameIndex),
                        MeshManager::Get().GetIndirectBuffer(frameIndex),
                        batches);

                    StorageBuffer<MeshBufferAddresses> *meshAddresses =
                        MeshManager::Get().GetAddressBuffer();

                    for (const PipelineBatch &batch : batches) {
                        std::shared_ptr<DescriptorSet> unified =
                            MaterialManager::Get().GetOrCreateDescriptorSet(
                                batch.pipeline);

                        batch.pipeline->Bind(cmd, passData.extent, {0, 0});

                        unified->BindUniformBuffer(
                            "Camera", mCameraUniformBuffers[frameIndex].get(),
                            frameIndex);

                        unified->BindStorageBuffer(
                            "DrawInstances", 0,
                            MeshManager::Get().GetInstanceBuffer(frameIndex),
                            frameIndex, batch.start, batch.count);

                        if (auto *fallbackStats =
                                mGpuCulling.GetFallbackStats(frameIndex)) {
                            unified->BindIndirectBuffer(17, fallbackStats,
                                                        frameIndex);
                        }

                        unified->BindStorageBuffer(
                            "MeshAddresses", meshAddresses, frameIndex);

                        if (frameIndex < mTaskCameraBuffers.size()) {
                            unified->BindUniformBuffer(
                                "TaskCamera",
                                mTaskCameraBuffers[frameIndex].get(),
                                frameIndex);
                        }

                        batch.pipeline->BindDescriptorSet(cmd, unified,
                                                          frameIndex);

                        cmd->DrawMeshTasksIndirect(
                            *MeshManager::Get().GetIndirectBuffer(frameIndex),
                            batch.count,
                            static_cast<u64>(batch.start) *
                                sizeof(MeshTasksIndirectCommand));
                    }
                }
            }

            cmd->EndRendering();
        });

    mGI.AddPasses(mRenderGraph, extent, mGNormalHandle, mGDepthHandle,
                  mGMotionHandle);

    struct ShadowPassData {
        ResourceHandle shadowMap;
    };

    mRenderGraph.AddPass<ShadowPassData>(
        "Shadow Mapping", PassType::Graphics,
        [this](RgBuilder &builder, ShadowPassData &passData) {
            builder.SetAutoRendering(false);

            mShadowMapHandle = builder.CreateTexture(
                "ShadowMap", {.Width = mShadowMapping.GetResolution(),
                              .Height = mShadowMapping.GetResolution(),
                              .Format = ImageFormat::D32_SFLOAT,
                              .ArrayLayers = mShadowMapping.GetCascadeCount()});

            builder.WriteTexture(mShadowMapHandle,
                                 ResourceUsage::DepthStencilAttachment);

            passData.shadowMap = mShadowMapHandle;
        },
        [this](ShadowPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mSkyDirectionalLight) {
                return;
            }

            mShadowMapping.Render(cmd, Application::Get()->GetActiveScene(),
                                  mCamera, mSkyDirectionalLight->Light,
                                  ctx.GetTexture(passData.shadowMap).get(),
                                  mUseGpuCulling ? &mGpuScene : nullptr,
                                  &mGpuCulling);

            u32 frameIndex = cmd->GetCurrentFrameIndex();
            CascadeData cascadeData = mShadowMapping.GetCascadeData();
            mCascadeDataUniformBuffers[frameIndex]->Update(&cascadeData);
        });

    struct DeferredLightingPassData {
        ResourceHandle color;
        uvec2 extent;
    };

    mRenderGraph.AddPass<DeferredLightingPassData>(
        "Pbr (Deferred)", PassType::Compute,
        [this, extent](RgBuilder &builder, DeferredLightingPassData &passData) {
            passData.color = builder.CreateTexture(
                "SceneColor", {.Width = extent.x,
                               .Height = extent.y,
                               .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGColorHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGMetallicRoughnessAoHandle,
                                ResourceUsage::ShaderRead);
            builder.ReadTexture(mGEmissiveHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mShadowMapHandle, ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.color, ResourceUsage::ComputeWrite);

            mSceneColorHandle = passData.color;

            passData.extent = extent;
        },
        [this](DeferredLightingPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            mLightingDescriptorSet->BindImage(
                "uOutputImage", ctx.GetTexture(passData.color).get(),
                frameIndex, ImageLayout::General);

            mPbrPipeline->Bind(cmd);

            mPbrPipeline->BindDescriptorSet(cmd, mLightingDescriptorSet);

            u32 groupCountX = (passData.extent.x + 15) / 16;
            u32 groupCountY = (passData.extent.y + 15) / 16;
            mPbrPipeline->Dispatch(cmd, uvec3(groupCountX, groupCountY, 1));
        });

    struct BloomPassData {};

    mRenderGraph.AddPass<BloomPassData>(
        "Bloom", PassType::Compute,
        [this, extent](RgBuilder &builder, BloomPassData &passData) {
            mBloomHandle = builder.CreateTexture(
                "Bloom", {.Width = extent.x,
                          .Height = extent.y,
                          .Format = ImageFormat::R16G16B16A16_SFLOAT,
                          .MipLevels = mBloomPass.GetMipLevels(),
                          .SeparateViews = true});

            builder.ReadTexture(mSceneColorHandle, ResourceUsage::ShaderRead);
            builder.WriteTexture(mBloomHandle, ResourceUsage::ComputeWrite);
        },
        [this](BloomPassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            mBloomPass.Render(cmd);
        });

    struct CompositePassData {
        uvec2 extent;
    };

    mRenderGraph.AddPass<CompositePassData>(
        "Composite", PassType::Compute,
        [this, extent](RgBuilder &builder, CompositePassData &passData) {
            mCompositeHandle = builder.CreateTexture(
                "Composite", {.Width = extent.x,
                              .Height = extent.y,
                              .Format = ImageFormat::R8G8B8A8_UNORM});

            builder.ReadTexture(mSceneColorHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mBloomHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGColorHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGMotionHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGI.GetTemporalRadianceHandle(),
                                ResourceUsage::ShaderRead);
            builder.ReadTexture(mGMetallicRoughnessAoHandle,
                                ResourceUsage::ShaderRead);
            builder.ReadTexture(mGEmissiveHandle, ResourceUsage::ShaderRead);

            builder.WriteTexture(mCompositeHandle, ResourceUsage::ComputeWrite);

            builder.SetSideEffect(true);

            passData.extent = extent;
        },
        [this](CompositePassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            mCompositePipeline->Bind(cmd);

            CompositeSettings settings = mCompositeSettings;
            if (mCamera) {
                settings.CameraNear = mCamera->GetNearPlane();
                settings.CameraFar = mCamera->GetFarPlane();
            }
            mCompositePipeline->PushConstant(cmd, "Settings", &settings,
                                             sizeof(CompositeSettings));

            mCompositePipeline->BindDescriptorSet(cmd, mCompositeDescriptorSet);

            uvec2 groupCount{(passData.extent.x + 15) / 16,
                             (passData.extent.y + 15) / 16};
            mCompositePipeline->Dispatch(cmd, groupCount);
        });

    if (!mRenderGraph.Compile(imageCount)) {
        LOG_ERROR("Graphics: render graph compilation failed; keeping the "
                  "previous frame resources and skipping the rebuild.");
        return;
    }

    mSceneTextures.resize(imageCount);
    mShadowMapTextures.resize(imageCount);
    mBloomTextures.resize(imageCount);
    mTemporalRadianceTextures.resize(imageCount);
    mMotionTextures.resize(imageCount);
    mGColorTextures.resize(imageCount);
    mGNormalTextures.resize(imageCount);
    mGMetallicRoughnessAoTextures.resize(imageCount);
    mGEmissiveTextures.resize(imageCount);
    mGDepthTextures.resize(imageCount);
    mPrepassDepthTextures.resize(imageCount);
    mHzbTextures.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mSceneTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mSceneColorHandle, i));

        mShadowMapTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mShadowMapHandle, i),
            mShadowMapping.GetShadowSampler());

        mBloomTextures[i] =
            std::make_shared<Texture>(mRenderGraph.GetTexture(mBloomHandle, i));

        mTemporalRadianceTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGI.GetTemporalRadianceHandle(), i));

        mMotionTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGMotionHandle, i));

        mGColorTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGColorHandle, i));

        mGNormalTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGNormalHandle, i));

        mGDepthTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGDepthHandle, i),
            ImageSampler::Create(AddressMode::ClampToEdge, FilterMode::Nearest,
                                 BorderColor::OpaqueBlack, CompareOp::Always));

        mGMetallicRoughnessAoTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGMetallicRoughnessAoHandle, i));
        mGEmissiveTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mGEmissiveHandle, i));

        mPrepassDepthTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mPrepassDepthHandle, i),
            ImageSampler::Create(AddressMode::ClampToEdge, FilterMode::Nearest,
                                 BorderColor::OpaqueBlack, CompareOp::Always));

        mHzbTextures[i] = std::make_shared<Texture>(
            mRenderGraph.GetTexture(mHzbHandle, i),
            ImageSampler::Create(AddressMode::ClampToEdge, FilterMode::Nearest,
                                 BorderColor::OpaqueBlack, CompareOp::Always));
    }

    // One descriptor set per HZB mip, each with an independent slot per
    // frame-in-flight. Every slot is fully rebound per frame, so the sets can
    // be shared across frames without aliasing.
    mHzbDescriptorSets.resize(mHzbMipCount);
    for (u32 mip = 0; mip < mHzbMipCount; ++mip) {
        mHzbDescriptorSets[mip] = std::shared_ptr<DescriptorSet>(
            DescriptorSet::Create(mHzbPipeline.get(), 0, imageCount));
    }

    mBloomPass.Setup(mSceneTextures, mBloomTextures, extent);

    mGI.Rebuild(imageCount, mRenderGraph, mLightManager, mLightCountsBuffers);

    mLightingDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mPbrPipeline.get(), 0, imageCount));

    for (u32 i = 0; i < imageCount; ++i) {
        mLightingDescriptorSet->BindUniformBuffer(
            "CameraData", mCameraFragUniformBuffers[i].get(), i);

        mLightingDescriptorSet->BindUniformBuffer(
            "CascadeData", mCascadeDataUniformBuffers[i].get(), i);

        if (i < mLightCountsBuffers.size()) {
            mLightingDescriptorSet->BindUniformBuffer(
                "LightCounts", mLightCountsBuffers[i].get(), i);
        }

        mLightManager.BindToDescriptorSet(mLightingDescriptorSet, i,
                                          "DirectionalLights", "PointLights",
                                          "SpotLights");

        mLightingDescriptorSet->BindUniformBuffer("Settings",
                                                  mSkyUniformBuffer.get(), i);

        mLightingDescriptorSet->BindTexture("uShadowMap",
                                            mShadowMapTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);

        mLightingDescriptorSet->BindTexture("uGAlbedo",
                                            mGColorTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);

        mLightingDescriptorSet->BindTexture("uGNormal",
                                            mGNormalTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);

        mLightingDescriptorSet->BindTexture(
            "uGMetallicRoughnessAo", mGMetallicRoughnessAoTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);

        mLightingDescriptorSet->BindTexture("uGEmissive",
                                            mGEmissiveTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);

        mLightingDescriptorSet->BindTexture("uGDepth", mGDepthTextures[i].get(),
                                            i, ImageLayout::ShaderReadOnly);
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

        mCompositeDescriptorSet->BindTexture("uIndirectLight",
                                             mTemporalRadianceTextures[i].get(),
                                             i, ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture("uMotionTexture",
                                             mMotionTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture("uAlbedoTexture",
                                             mGColorTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture("uNormalTexture",
                                             mGNormalTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture(
            "uMetallicRoughnessAoTexture",
            mGMetallicRoughnessAoTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture("uEmissiveTexture",
                                             mGEmissiveTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindImage(
            "uOutputImage", mRenderGraph.GetTexture(mCompositeHandle, i).get(),
            i, ImageLayout::General);
    }
}

void Graphics::CollectRenderStats(u32 frameIndex) {
    mRenderStats = RenderStats{};

    if (!mUseGpuCulling || frameIndex >= mSlotHasStats.size() ||
        !mSlotHasStats[frameIndex]) {
        return;
    }

    const u32 totalVertices = mSlotTotalVertices[frameIndex];
    const u32 totalInstances = mSlotTotalInstances[frameIndex];
    const u32 totalMeshlets = mSlotTotalMeshlets[frameIndex];
    const u32 cascadeCount = mShadowMapping.GetCascadeCount();

    GpuViewStats viewStats;

    // Main view: entities that survived frustum + HZB culling, plus the
    // meshlets/vertices the task shader actually emitted.
    RenderStats::PassStats &main = mRenderStats.MainView;
    main.TotalVertices = totalVertices;
    main.TotalInstances = totalInstances;
    main.TotalMeshlets = totalMeshlets;
    if (mGpuCulling.ConsumeViewStats(GpuCulling::kMainView, frameIndex,
                                     viewStats)) {
        main.DrawnInstances = viewStats.Instances;
        main.DrawnMeshlets = viewStats.Meshlets;
        main.DrawnVertices = viewStats.Vertices;
        main.DrawCalls = viewStats.Instances;
        main.Valid = true;
    }

    // Depth prepass: recorded only while HZB occlusion culling is enabled.
    RenderStats::PassStats &prepass = mRenderStats.Prepass;
    prepass.TotalVertices = totalVertices;
    prepass.TotalInstances = totalInstances;
    prepass.TotalMeshlets = totalMeshlets;
    if (mGpuCulling.ConsumeViewStats(GpuCulling::kPrepassView, frameIndex,
                                     viewStats)) {
        prepass.DrawnInstances = viewStats.Instances;
        prepass.DrawnMeshlets = viewStats.Meshlets;
        prepass.DrawnVertices = viewStats.Vertices;
        prepass.DrawCalls = viewStats.Instances;
        prepass.Valid = mUseOcclusionCulling;
    }

    // Shadows: sum the exact counters of every cascade. Each cascade can
    // potentially draw the whole scene, so the totals are scaled by the
    // cascade count to keep drawn/total meaningful.
    RenderStats::PassStats &shadows = mRenderStats.Shadows;
    shadows.TotalVertices = totalVertices * cascadeCount;
    shadows.TotalInstances = totalInstances * cascadeCount;
    shadows.TotalMeshlets = totalMeshlets * cascadeCount;

    u32 cascadesWithStats = 0;
    for (u32 cascade = 0; cascade < cascadeCount; ++cascade) {
        u32 viewIndex = GpuCulling::kFirstCascadeView + cascade;
        if (mGpuCulling.ConsumeViewStats(viewIndex, frameIndex, viewStats)) {
            shadows.DrawnInstances += viewStats.Instances;
            shadows.DrawnMeshlets += viewStats.Meshlets;
            shadows.DrawnVertices += viewStats.Vertices;
            cascadesWithStats++;
        }
    }
    shadows.DrawCalls = cascadesWithStats;
    shadows.Valid = mSkyDirectionalLight != nullptr &&
                    cascadesWithStats == cascadeCount;

    // Calculate totals across all passes that produced valid data.
    mRenderStats.TotalVerticesDrawn =
        (main.Valid ? main.DrawnVertices : 0) +
        (prepass.Valid ? prepass.DrawnVertices : 0) +
        (shadows.Valid ? shadows.DrawnVertices : 0);
    mRenderStats.TotalInstancesDrawn =
        (main.Valid ? main.DrawnInstances : 0) +
        (prepass.Valid ? prepass.DrawnInstances : 0) +
        (shadows.Valid ? shadows.DrawnInstances : 0);
    mRenderStats.TotalMeshletsDrawn =
        (main.Valid ? main.DrawnMeshlets : 0) +
        (prepass.Valid ? prepass.DrawnMeshlets : 0) +
        (shadows.Valid ? shadows.DrawnMeshlets : 0);
}

void Graphics::OnSceneChanged(const Application *app,
                              const std::shared_ptr<Scene> &scene) {
    (void)app;
    delete mSkyDirectionalLight;
    mSkyDirectionalLight = nullptr;

    mLightManager.ChangeScene(scene);
    mGI.OnSceneChanged(scene);
    mGI.ResetHistory();

    const f32 len = glm::length(mSkySettings.SunPosition);
    const vec3 sunDir =
        len > 1e-5f ? (mSkySettings.SunPosition / len) : vec3(0.0f, 1.0f, 0.0f);

    mSkyDirectionalLight = new DirectionalLightComponent(
        mLightManager.AddDirectionalLight(DirectionalLight{
            .Direction = -sunDir,
            .Color = vec3(1.0f, 0.98f, 0.95f),
            .Intensity = mSkySettings.SunIntensity,
            .ShadowMapIndex = 0,
        }));
}

void Graphics::ResetRenderStats() {
    mRenderStats = RenderStats{};
}

} // namespace SnowEngine
