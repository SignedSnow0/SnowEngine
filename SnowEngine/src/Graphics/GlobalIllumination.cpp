#include "Graphics/GlobalIllumination.h"

#include <algorithm>

#include "Core/Application.h"
#include "Core/Assets/AssetLoader.h"
#include "Core/ICamera.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
uvec2 GlobalIllumination::Settings::AtlasExtent() const {
    u32 rows = (MaxProbes + ProbesPerAtlasRow - 1) / ProbesPerAtlasRow;
    return uvec2(ProbesPerAtlasRow * ProbeTexelSize, rows * ProbeTexelSize);
}

u64 GlobalIllumination::Settings::ProbesBufferSize() const {
    return sizeof(u32) * 8 + sizeof(u32) * 2 * MaxProbes;
}

u64 GlobalIllumination::Settings::SHBufferSize() const {
    return SHProbeBytes * MaxProbes;
}

void GlobalIllumination::OnAttach(u32 imageCount) {
    Asset<Shader> placeProbesShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/placeProbes.comp", ShaderStage::Compute);
    mPlaceProbesPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(placeProbesShader));

    Asset<Shader> floodFillShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/floodFill.comp", ShaderStage::Compute);
    mFloodFillPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(floodFillShader));

    Asset<Shader> rayTraceShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/rayTrace.comp", ShaderStage::Compute);
    mRayTracePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(rayTraceShader));

    Asset<Shader> projectToSHShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/projectToSH.comp", ShaderStage::Compute);
    mProjectToSHPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(projectToSHShader));

    Asset<Shader> accumulateProbeSHShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/accumulateProbeSH.comp",
        ShaderStage::Compute);
    mAccumulateProbeSHPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(accumulateProbeSHShader));

    Asset<Shader> filterProbeSHShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/filterProbeSH.comp",
        ShaderStage::Compute);
    mFilterProbeSHPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(filterProbeSHShader));

    Asset<Shader> evaluateRadianceShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/evaluateRadiance.comp",
        ShaderStage::Compute);
    mEvaluateRadiancePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(evaluateRadianceShader));

    Asset<Shader> temporalAccumulateShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/temporalAccumulate.comp",
        ShaderStage::Compute);
    mTemporalAccumulatePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(temporalAccumulateShader));

    for (u32 i = 0; i < imageCount; ++i) {
        mRayTraceCameraBuffers.push_back(
            std::unique_ptr<UniformBuffer<RayTraceCameraData>>(
                UniformBuffer<RayTraceCameraData>::Create()));
    }
}

void GlobalIllumination::OnUpdate(const std::shared_ptr<ICamera> &camera,
                                  u32 frameIndex) {
    if (!camera || frameIndex >= mRayTraceCameraBuffers.size()) {
        return;
    }

    mat4 currentViewProj =
        camera->GetProjectionMatrix() * camera->GetViewMatrix();
    const vec4 currentCameraPos = vec4(camera->GetPosition(), 1.0f);
    mPrevCameraPos = mHasPrevCameraPos ? mCurrCameraPos : currentCameraPos;
    mCurrCameraPos = currentCameraPos;
    mHasPrevCameraPos = true;

    RayTraceCameraData rayTraceCamera{
        .ViewProj = currentViewProj,
        .InvViewProj = glm::inverse(currentViewProj),
        .CameraPos = currentCameraPos,
    };
    mRayTraceCameraBuffers[frameIndex]->Update(&rayTraceCamera);

    // Low-discrepancy R2 sequence instead of random jitter: the grid offset
    // and ray direction jitter sweep their domains evenly over time, so
    // temporal accumulation converges at ~1/N instead of 1/sqrt(N).
    constexpr f32 kR2X = 0.7548776662f;
    constexpr f32 kR2Y = 0.5698402910f;
    mFrameCounter++;
    const f32 frame = static_cast<f32>(mFrameCounter);
    const f32 gridPhaseX = std::fmod(frame * kR2X, 1.0f);
    const f32 gridPhaseY = std::fmod(frame * kR2Y, 1.0f);
    const u32 gridSize = mSettings.ProbeGridSizes[0];
    mGridJitter = uvec2(static_cast<u32>(gridPhaseX * static_cast<f32>(gridSize)) %
                            gridSize,
                        static_cast<u32>(gridPhaseY * static_cast<f32>(gridSize)) %
                            gridSize);
    mDirectionJitter = vec2(std::fmod(frame * kR2X, 1.0f),
                            std::fmod(frame * kR2Y, 1.0f)) -
                       0.5f;

    // Per-probe SH history is keyed by screen cell, so it is only meaningful
    // while the camera stays put. Any noticeable camera motion invalidates it;
    // the pixel-level temporal pass keeps handling reprojection meanwhile.
    const mat4 view = camera->GetViewMatrix();
    const vec3 forward = -vec3(view[0][2], view[1][2], view[2][2]);
    const f32 positionDelta =
        glm::length(vec3(currentCameraPos) - vec3(mPrevCameraPos));
    const f32 forwardDot =
        mHasPrevCameraForward ? glm::dot(forward, mPrevCameraForward) : 1.0f;
    if (mHasPrevCameraForward &&
        (positionDelta > 1e-3f || forwardDot < 0.99999f)) {
        mResetProbeHistory = true;
    }
    mPrevCameraForward = forward;
    mHasPrevCameraForward = true;
}

void GlobalIllumination::OnSceneChanged(const std::shared_ptr<Scene> &scene) {
    if (Application::Get()) {
        Application::Get()->WaitGpuIdle();
    }

    for (auto &gen : mBoundTlasGeneration) {
        gen = 0;
    }
    for (auto &gen : mBoundRtInstanceGeneration) {
        gen = 0;
    }

    mRayTracing.OnSceneChanged(scene);
}

void GlobalIllumination::ResetHistory() {
    mHistory.Parity = 0;
    mHistory.Valid = false;
    mHasPrevCameraPos = false;
    mResetProbeHistory = true;
    mHasPrevCameraForward = false;
}

void GlobalIllumination::AddPasses(RenderGraph &graph, uvec2 extent,
                                   ResourceHandle gNormal,
                                   ResourceHandle gDepth,
                                   ResourceHandle gMotion) {
    mGDepthHandle = gDepth;
    mGNormalHandle = gNormal;
    mGMotionHandle = gMotion;

    struct ResetProbesPassData {
        ResourceHandle indirection;
        ResourceHandle errorMask;
        BufferHandle probesBuffer;
    };

    graph.AddPass<ResetProbesPassData>(
        "Reset Probes", PassType::Compute,
        [this, extent](RgBuilder &builder, ResetProbesPassData &passData) {
            mProbeIndirectionHandle = builder.CreateTexture(
                "ProbeIndirection", {.Width = extent.x,
                                     .Height = extent.y,
                                     .Format = ImageFormat::R32_UINT});
            mProbeErrorMaskHandle = builder.CreateTexture(
                "ProbeErrorMask", {.Width = extent.x,
                                   .Height = extent.y,
                                   .Format = ImageFormat::R8_UINT});
            mProbesBufferHandle = builder.CreateBuffer(
                "ProbesBuffer", {.Size = mSettings.ProbesBufferSize()});

            passData.indirection = mProbeIndirectionHandle;
            passData.errorMask = mProbeErrorMaskHandle;
            passData.probesBuffer = mProbesBufferHandle;

            builder.WriteTexture(mProbeIndirectionHandle,
                                 ResourceUsage::ShaderWrite);
            builder.WriteTexture(mProbeErrorMaskHandle,
                                 ResourceUsage::ShaderWrite);
            builder.WriteBuffer(mProbesBufferHandle,
                                ResourceUsage::ShaderWrite);
        },
        [](ResetProbesPassData &passData, const RgContext &ctx,
           const std::shared_ptr<CommandBuffer> &cmd) {
            std::shared_ptr<Image> indirectionImage =
                ctx.GetTexture(passData.indirection);
            std::shared_ptr<Image> errorMaskImage =
                ctx.GetTexture(passData.errorMask);
            std::shared_ptr<StorageBufferImpl> probesBuffer =
                ctx.GetBuffer(passData.probesBuffer);

            if (indirectionImage) {
                indirectionImage->Clear(cmd, ClearColorValue(0u, 0u, 0u, 0u),
                                        ImageLayout::General);
            }
            if (errorMaskImage) {
                errorMaskImage->Clear(cmd, ClearColorValue(0u, 0u, 0u, 0u),
                                      ImageLayout::General);
            }
            if (probesBuffer) {
                cmd->FillBuffer(probesBuffer.get(), 0, sizeof(u32) * 4, 0u);
            }

            cmd->MemoryBarrier();
        });

    struct PlaceProbesPassData {
        ResourceHandle indirection;
        ResourceHandle errorMask;
        BufferHandle probesBuffer;
        u32 gridSize;
        u32 maxProbes;
        uvec2 extent;
    };

    for (u32 level = 0; level < mSettings.ProbeGridLevels; ++level) {
        u32 gridSize = mSettings.ProbeGridSizes[level];

        graph.AddPass<PlaceProbesPassData>(
            "Place Probes " + std::to_string(gridSize), PassType::Compute,
            [this, extent, gridSize](RgBuilder &builder,
                                     PlaceProbesPassData &passData) {
                passData.indirection = mProbeIndirectionHandle;
                passData.errorMask = mProbeErrorMaskHandle;
                passData.probesBuffer = mProbesBufferHandle;
                passData.gridSize = gridSize;
                passData.maxProbes = mSettings.MaxProbes;
                passData.extent = extent;

                builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
                builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
                builder.ReadTexture(mProbeIndirectionHandle,
                                    ResourceUsage::ShaderReadStorage);
                builder.ReadTexture(mProbeErrorMaskHandle,
                                    ResourceUsage::ShaderReadStorage);

                builder.WriteTexture(mProbeIndirectionHandle,
                                     ResourceUsage::ShaderWrite);
                builder.WriteTexture(mProbeErrorMaskHandle,
                                     ResourceUsage::ShaderWrite);

                builder.ReadBuffer(mProbesBufferHandle,
                                   ResourceUsage::ShaderRead);

                builder.WriteBuffer(mProbesBufferHandle,
                                    ResourceUsage::ShaderWrite);
            },
            [this](PlaceProbesPassData &passData, const RgContext &ctx,
                   const std::shared_ptr<CommandBuffer> &cmd) {
                u32 frameIndex = cmd->GetCurrentFrameIndex();

                std::shared_ptr<Image> indirectionImage =
                    ctx.GetTexture(passData.indirection);
                std::shared_ptr<StorageBufferImpl> probesBuffer =
                    ctx.GetBuffer(passData.probesBuffer);

                if (!mPlaceProbesDescriptorSet ||
                    frameIndex >= mRayTraceCameraBuffers.size() ||
                    !indirectionImage || !probesBuffer) {
                    return;
                }

                struct PlaceProbesPushConstants {
                    u32 currentGridSize;
                    u32 maxProbes;
                    u32 gridJitterX;
                    u32 gridJitterY;
                } push{passData.gridSize, passData.maxProbes, mGridJitter.x,
                       mGridJitter.y};

                u32 cellsX = (passData.extent.x + passData.gridSize - 1) /
                             passData.gridSize;
                u32 cellsY = (passData.extent.y + passData.gridSize - 1) /
                             passData.gridSize;

                mPlaceProbesPipeline->Bind(cmd);
                mPlaceProbesPipeline->PushConstant(cmd, "PushConstants", &push,
                                                   sizeof(push));
                mPlaceProbesPipeline->BindDescriptorSet(
                    cmd, mPlaceProbesDescriptorSet);
                mPlaceProbesPipeline->Dispatch(
                    cmd, uvec2{(cellsX + 7) / 8, (cellsY + 7) / 8});
            });
    }

    struct FloodFillPassData {
        ResourceHandle indirectionIn;
        ResourceHandle indirectionOut;
        uvec2 extent;
    };

    graph.AddPass<FloodFillPassData>(
        "Flood Fill Probes", PassType::Compute,
        [this, extent](RgBuilder &builder, FloodFillPassData &passData) {
            passData.indirectionOut = builder.CreateTexture(
                "ProbeIndirectionDensified", {.Width = extent.x,
                                              .Height = extent.y,
                                              .Format = ImageFormat::R32_UINT});

            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionHandle,
                                ResourceUsage::ShaderReadStorage);
            builder.WriteTexture(passData.indirectionOut,
                                 ResourceUsage::ShaderWrite);

            mProbeIndirectionDensifiedHandle = passData.indirectionOut;
            passData.indirectionIn = mProbeIndirectionHandle;
            passData.extent = extent;
        },
        [this](FloodFillPassData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            if (!mFloodFillDescriptorSet ||
                frameIndex >= mRayTraceCameraBuffers.size()) {
                return;
            }

            struct FloodFillPushConstants {
                uvec2 screenSize;
                u32 stepSize;
                u32 gridJitterX;
                u32 gridJitterY;
            } push{passData.extent, mSettings.FloodFillStep, mGridJitter.x,
                   mGridJitter.y};

            mFloodFillPipeline->Bind(cmd);
            mFloodFillPipeline->PushConstant(cmd, "PushConstants", &push,
                                             sizeof(push));
            mFloodFillPipeline->BindDescriptorSet(cmd, mFloodFillDescriptorSet);
            mFloodFillPipeline->Dispatch(cmd,
                                         uvec2{(passData.extent.x + 15) / 16,
                                               (passData.extent.y + 15) / 16});
        });

    struct RayTracePassData {
        ResourceHandle radianceAtlas;
        BufferHandle probesBuffer;
        BufferHandle neeSHBuffer;
        uvec2 extent;
    };

    graph.AddPass<RayTracePassData>(
        "Ray Trace", PassType::Compute,
        [this, extent](RgBuilder &builder, RayTracePassData &passData) {
            passData.radianceAtlas = builder.CreateTexture(
                "RayRadianceAtlas",
                {.Width = mSettings.AtlasExtent().x,
                 .Height = mSettings.AtlasExtent().y,
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});
            passData.neeSHBuffer = builder.CreateBuffer(
                "ProbeNEESH", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle, ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.radianceAtlas,
                                 ResourceUsage::ShaderWrite);
            builder.WriteBuffer(passData.neeSHBuffer,
                                ResourceUsage::ShaderWrite);

            mRayAtlasHandle = passData.radianceAtlas;
            mNEEShBufferHandle = passData.neeSHBuffer;
            passData.probesBuffer = mProbesBufferHandle;
            passData.extent = extent;
        },
        [this](RayTracePassData &passData, const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            if (frameIndex >= mBoundTlasGeneration.size() ||
                !mRayTraceDescriptorSet) {
                return;
            }

            if (mLightManager && mBoundLightGeneration[frameIndex] !=
                                     mLightManager->GetGeneration(frameIndex)) {
                mLightManager->BindToDescriptorSet(
                    mRayTraceDescriptorSet, frameIndex, "DirectionalLights",
                    "PointLights", "SpotLights");
                mBoundLightGeneration[frameIndex] =
                    mLightManager->GetGeneration(frameIndex);
            }

            const TopLevelAccelerationStructure *tlas =
                mRayTracing.GetTopLevelAccelerationStructure();
            const u64 tlasGeneration = mRayTracing.GetTlasGeneration();
            if (!tlas) {
                if (auto atlas = ctx.GetTexture(mRayAtlasHandle)) {
                    atlas->Clear(cmd, ClearColorValue(0.0f, 0.0f, 0.0f, -1.0f),
                                 ImageLayout::General);
                }
                return;
            }
            if (mBoundTlasGeneration[frameIndex] != tlasGeneration) {
                mRayTraceDescriptorSet->BindAccelerationStructure(3u, tlas,
                                                                  frameIndex);
                mBoundTlasGeneration[frameIndex] = tlasGeneration;
            }

            const u64 matGen =
                MaterialManager::Get().GetMaterialsBufferGeneration(frameIndex);
            if (frameIndex < mBoundMaterialBufferGeneration.size() &&
                mBoundMaterialBufferGeneration[frameIndex] != matGen) {
                mRayTraceDescriptorSet->BindStorageBuffer(
                    "Materials",
                    MaterialManager::Get().GetMaterialsBuffer(frameIndex),
                    frameIndex);
                mBoundMaterialBufferGeneration[frameIndex] = matGen;
            }

            if (auto *meshAddresses =
                    MeshManager::Get().GetAddressBuffer(frameIndex)) {
                mRayTraceDescriptorSet->BindStorageBuffer(
                    "MeshAddresses", meshAddresses, frameIndex);
            }
            if (auto *rtInstances =
                    mRayTracing.GetInstanceInfoBuffer(frameIndex)) {
                const u64 rtInstGen =
                    mRayTracing.GetInstanceInfoGeneration(frameIndex);
                if (frameIndex < mBoundRtInstanceGeneration.size() &&
                    mBoundRtInstanceGeneration[frameIndex] != rtInstGen) {
                    mRayTraceDescriptorSet->BindStorageBuffer(
                        "RtInstances", rtInstances, frameIndex);
                    mBoundRtInstanceGeneration[frameIndex] = rtInstGen;
                }
            }

            // Upload this frame's CPU-collected emissive triangles for NEE.
            if (frameIndex < mEmissiveBuffers.size() &&
                mEmissiveBuffers[frameIndex]) {
                const auto &triangles = mRayTracing.GetEmissiveTriangles();
                const u32 count = std::min<u32>(
                    static_cast<u32>(triangles.size()),
                    kMaxEmissiveTriangles);
                EmissiveTriangleHeader header{};
                header.Count = count;
                header.TotalWeight = mRayTracing.GetEmissiveTotalWeight();
                mEmissiveBuffers[frameIndex]->Update(&header, 0,
                                                     sizeof(header));
                if (count > 0) {
                    mEmissiveBuffers[frameIndex]->Update(
                        triangles.data(), sizeof(header),
                        count * static_cast<u32>(sizeof(EmissiveTriangle)));
                }
            }

            struct RayTracePushConstants {
                uvec2 screenSize;
                uvec2 gridJitter;
                u32 atlasTilesX;
                f32 maxRayDistance;
                f32 directionJitterX;
                f32 directionJitterY;
                u32 frameIndex;
            } push{passData.extent, mGridJitter, mSettings.ProbesPerAtlasRow,
                   1000.0f, mDirectionJitter.x, mDirectionJitter.y,
                   mFrameCounter};

            mRayTracePipeline->Bind(cmd);
            mRayTracePipeline->PushConstant(cmd, "PushConstants", &push,
                                            sizeof(push));
            mRayTracePipeline->BindDescriptorSet(cmd, mRayTraceDescriptorSet);
            if (auto bindlessSet =
                    MaterialManager::Get()
                        .GetOrCreateComputeBindlessTextureSet(
                            mRayTracePipeline)) {
                mRayTracePipeline->BindDescriptorSet(cmd, bindlessSet);
            }
            mRayTracePipeline->Dispatch(cmd, uvec3{mSettings.MaxProbes, 1, 1});
        });

    struct ProjectToSHData {
        BufferHandle shBuffer;
        BufferHandle probesBuffer;
    };

    graph.AddPass<ProjectToSHData>(
        "Project To SH", PassType::Compute,
        [this](RgBuilder &builder, ProjectToSHData &passData) {
            passData.shBuffer = builder.CreateBuffer(
                "ProbeSH", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mRayAtlasHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mNEEShBufferHandle, ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.shBuffer, ResourceUsage::ShaderWrite);

            mSHBufferHandle = passData.shBuffer;
            passData.probesBuffer = mProbesBufferHandle;
        },
        [this]([[maybe_unused]] ProjectToSHData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mProjectToSHDescriptorSet) {
                return;
            }

            struct ProjectToSHPushConstants {
                uvec2 gridJitter;
                u32 atlasTilesX;
                f32 directionJitterX;
                f32 directionJitterY;
                u32 frameIndex;
            } push{mGridJitter, mSettings.ProbesPerAtlasRow,
                   mDirectionJitter.x, mDirectionJitter.y, mFrameCounter};

            mProjectToSHPipeline->Bind(cmd);
            mProjectToSHPipeline->PushConstant(cmd, "PushConstants", &push,
                                               sizeof(push));
            mProjectToSHPipeline->BindDescriptorSet(cmd,
                                                    mProjectToSHDescriptorSet);
            mProjectToSHPipeline->Dispatch(cmd,
                                           (mSettings.MaxProbes + 63) / 64);
        });

    struct AccumulateProbeSHData {
        BufferHandle accumSHBuffer;
        BufferHandle probesBuffer;
    };

    graph.AddPass<AccumulateProbeSHData>(
        "Accumulate Probe SH", PassType::Compute,
        [this](RgBuilder &builder, AccumulateProbeSHData &passData) {
            passData.accumSHBuffer = builder.CreateBuffer(
                "ProbeSHAccumulated", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mSHBufferHandle, ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.accumSHBuffer,
                                ResourceUsage::ShaderWrite);

            mAccumSHBufferHandle = passData.accumSHBuffer;
            passData.probesBuffer = mProbesBufferHandle;
        },
        [this]([[maybe_unused]] AccumulateProbeSHData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mAccumulateProbeSHDescriptorSet) {
                return;
            }

            struct AccumulateProbeSHPushConstants {
                uvec2 screenSize;
                uvec2 gridJitter;
                u32 gridSize;
                u32 cellsX;
                u32 maxHistorySamples;
                u32 historyValid;
            } push{uvec2{0, 0}, mGridJitter, mSettings.ProbeHistoryGridSize,
                   mProbeHistoryCellsX, mSettings.ProbeHistoryMaxSamples,
                   mResetProbeHistory ? 0u : 1u};
            if (auto depthImage = ctx.GetTexture(mGDepthHandle)) {
                push.screenSize = depthImage->GetExtent();
            }
            mResetProbeHistory = false;

            mAccumulateProbeSHPipeline->Bind(cmd);
            mAccumulateProbeSHPipeline->PushConstant(cmd, "PushConstants",
                                                     &push, sizeof(push));
            mAccumulateProbeSHPipeline->BindDescriptorSet(
                cmd, mAccumulateProbeSHDescriptorSet);
            mAccumulateProbeSHPipeline->Dispatch(
                cmd, (mSettings.MaxProbes + 63) / 64);
            // History buffers are external to the render graph, so make the
            // writes visible before the next frame reads them.
            cmd->MemoryBarrier();
        });

    struct FilterProbeSHData {
        BufferHandle filteredSHBuffer;
        BufferHandle probesBuffer;
    };

    graph.AddPass<FilterProbeSHData>(
        "Filter Probe SH", PassType::Compute,
        [this](RgBuilder &builder, FilterProbeSHData &passData) {
            passData.filteredSHBuffer = builder.CreateBuffer(
                "ProbeSHFiltered", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionDensifiedHandle,
                                ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle, ResourceUsage::ShaderRead);
            builder.ReadBuffer(mAccumSHBufferHandle, ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.filteredSHBuffer,
                                ResourceUsage::ShaderWrite);

            mFilteredSHBufferHandle = passData.filteredSHBuffer;
            passData.probesBuffer = mProbesBufferHandle;
        },
        [this]([[maybe_unused]] FilterProbeSHData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mFilterProbeSHDescriptorSet) {
                return;
            }

            struct FilterProbeSHPushConstants {
                uvec2 gridJitter;
            } push{mGridJitter};

            mFilterProbeSHPipeline->Bind(cmd);
            mFilterProbeSHPipeline->PushConstant(cmd, "PushConstants", &push,
                                                 sizeof(push));
            mFilterProbeSHPipeline->BindDescriptorSet(
                cmd, mFilterProbeSHDescriptorSet);
            mFilterProbeSHPipeline->Dispatch(cmd,
                                             (mSettings.MaxProbes + 63) / 64);
        });

    struct LightGatherData {
        ResourceHandle radiance;
        uvec2 extent;
    };

    graph.AddPass<LightGatherData>(
        "Light Gather", PassType::Compute,
        [this, extent](RgBuilder &builder, LightGatherData &passData) {
            passData.radiance = builder.CreateTexture(
                "GatherRadiance", {.Width = extent.x,
                                   .Height = extent.y,
                                   .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionDensifiedHandle,
                                ResourceUsage::ShaderRead);

            builder.ReadBuffer(mFilteredSHBufferHandle,
                               ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle, ResourceUsage::ShaderRead);

            builder.WriteTexture(passData.radiance, ResourceUsage::ShaderWrite);

            mGatherRadianceHandle = passData.radiance;
            passData.extent = extent;
        },
        [this](LightGatherData &passData, [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mEvaluateRadianceDescriptorSet) {
                return;
            }

            struct EvaluateRadiancePushConstants {
                uvec2 gridJitter;
            } push{mGridJitter};

            mEvaluateRadiancePipeline->Bind(cmd);
            mEvaluateRadiancePipeline->PushConstant(cmd, "PushConstants", &push,
                                                    sizeof(push));
            mEvaluateRadiancePipeline->BindDescriptorSet(
                cmd, mEvaluateRadianceDescriptorSet);
            mEvaluateRadiancePipeline->Dispatch(
                cmd, uvec2{(passData.extent.x + 15) / 16,
                           (passData.extent.y + 15) / 16});
        });

    struct TemporalAccumulatePassData {
        ResourceHandle temporalRadiance;
        uvec2 extent;
    };

    graph.AddPass<TemporalAccumulatePassData>(
        "Temporal Accumulate", PassType::Compute,
        [this, extent](RgBuilder &builder,
                       TemporalAccumulatePassData &passData) {
            passData.temporalRadiance = builder.CreateTexture(
                "TemporalRadiance",
                {.Width = extent.x,
                 .Height = extent.y,
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGatherRadianceHandle,
                                ResourceUsage::ShaderRead);
            builder.ReadTexture(mGDepthHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle, ResourceUsage::ShaderRead);
            builder.ReadTexture(mGMotionHandle, ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.temporalRadiance,
                                 ResourceUsage::ShaderWrite);

            mTemporalRadianceHandle = passData.temporalRadiance;
            passData.extent = extent;
        },
        [this](TemporalAccumulatePassData &passData,
               [[maybe_unused]] const RgContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mTemporalAccumulatePipeline) {
                return;
            }

            HistoryState &history = mHistory;
            if (!history.Images[0] || !history.Images[1] ||
                !history.CountImages[0] || !history.CountImages[1] ||
                !history.NormalImages[0] || !history.NormalImages[1]) {
                return;
            }

            u32 readIndex = history.Parity;
            u32 writeIndex = history.Parity ^ 1u;

            history.Images[readIndex]->ChangeLayout(
                cmd, ImageLayout::ShaderReadOnly);
            history.Images[writeIndex]->ChangeLayout(cmd, ImageLayout::General);
            history.CountImages[readIndex]->ChangeLayout(
                cmd, ImageLayout::ShaderReadOnly);
            history.CountImages[writeIndex]->ChangeLayout(cmd,
                                                          ImageLayout::General);
            history.NormalImages[readIndex]->ChangeLayout(
                cmd, ImageLayout::ShaderReadOnly);
            history.NormalImages[writeIndex]->ChangeLayout(
                cmd, ImageLayout::General);

            f32 maxHistorySamples = mSettings.MaxHistorySamples;

            struct TemporalPushConstants {
                vec4 prevCameraPos;
                u32 historyValid;
                f32 maxHistorySamples;
            } push{mPrevCameraPos, history.Valid ? 1u : 0u, maxHistorySamples};

            mTemporalAccumulatePipeline->Bind(cmd);
            mTemporalAccumulatePipeline->PushConstant(cmd, "PushConstants",
                                                      &push, sizeof(push));
            mTemporalAccumulatePipeline->BindDescriptorSet(
                cmd, mTemporalAccumulateDescriptorSets[readIndex]);
            mTemporalAccumulatePipeline->Dispatch(
                cmd, uvec2{(passData.extent.x + 15) / 16,
                           (passData.extent.y + 15) / 16});

            history.Parity = writeIndex;
            history.Valid = true;
        });
}

void GlobalIllumination::Rebuild(
    u32 imageCount, RenderGraph &graph, LightManager &lightManager,
    const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
        &lightCountsBuffers,
    const std::vector<std::unique_ptr<UniformBuffer<SkySettings>>>
        &skyUniformBuffers) {
    mMotionTextures.resize(imageCount);
    mRayAtlasTextures.resize(imageCount);
    mCurrentRadianceTextures.resize(imageCount);
    mGatherDepthTextures.resize(imageCount);
    mGatherNormalTextures.resize(imageCount);
    while (mRayTraceCameraBuffers.size() < imageCount) {
        mRayTraceCameraBuffers.push_back(
            std::unique_ptr<UniformBuffer<RayTraceCameraData>>(
                UniformBuffer<RayTraceCameraData>::Create(nullptr)));
    }

    mGatherIndirectionTextures.resize(imageCount);
    const u32 emissiveBufferSize = static_cast<u32>(
        sizeof(EmissiveTriangleHeader) +
        sizeof(EmissiveTriangle) * kMaxEmissiveTriangles);
    mEmissiveBuffers.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        if (mEmissiveBuffers[i]) {
            continue;
        }
        mEmissiveBuffers[i] = std::shared_ptr<StorageBufferImpl>(
            StorageBufferImpl::Create(emissiveBufferSize, nullptr,
                                      "EmissiveTriangles_" +
                                          std::to_string(i)));
        EmissiveTriangleHeader header{};
        mEmissiveBuffers[i]->Update(&header, 0, sizeof(header));
    }
    for (u32 i = 0; i < imageCount; ++i) {
        mMotionTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGMotionHandle, i));
        mRayAtlasTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mRayAtlasHandle, i));
        mCurrentRadianceTextures[i] = std::make_shared<Texture>(
            graph.GetTexture(mGatherRadianceHandle, i));
        mGatherDepthTextures[i] = std::make_shared<Texture>(
            graph.GetTexture(mGDepthHandle, i),
            ImageSampler::Create(AddressMode::ClampToEdge,
                                 FilterMode::Nearest));
        mGatherNormalTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGNormalHandle, i));
        mGatherIndirectionTextures[i] = std::make_shared<Texture>(
            graph.GetTexture(mProbeIndirectionDensifiedHandle, i),
            ImageSampler::Create(AddressMode::ClampToEdge,
                                 FilterMode::Nearest));
    }

    std::shared_ptr<Image> temporalImage =
        imageCount > 0 ? graph.GetTexture(mTemporalRadianceHandle, 0) : nullptr;
    if (temporalImage) {
        uvec2 extent = temporalImage->GetExtent();
        for (u32 parity = 0; parity < 2; ++parity) {
            mHistory.Images[parity] = std::shared_ptr<Image>(Image::Create(
                extent.x, extent.y, ImageFormat::R16G16B16A16_SFLOAT,
                ImageLayout::General));
            mHistory.Textures[parity] = std::make_shared<Texture>(
                mHistory.Images[parity],
                ImageSampler::Create(AddressMode::ClampToEdge,
                                     FilterMode::Linear));
            mHistory.CountImages[parity] = std::shared_ptr<Image>(
                Image::Create(extent.x, extent.y, ImageFormat::R16_SFLOAT,
                              ImageLayout::General));
            mHistory.CountTextures[parity] = std::make_shared<Texture>(
                mHistory.CountImages[parity],
                ImageSampler::Create(AddressMode::ClampToEdge,
                                     FilterMode::Linear));
            mHistory.NormalImages[parity] = std::shared_ptr<Image>(
                Image::Create(extent.x, extent.y, ImageFormat::R16G16_SFLOAT,
                              ImageLayout::General));
            mHistory.NormalTextures[parity] = std::make_shared<Texture>(
                mHistory.NormalImages[parity],
                ImageSampler::Create(AddressMode::ClampToEdge,
                                     FilterMode::Nearest));
        }
    }
    mHistory.Parity = 0;
    mHistory.Valid = false;

    // Persistent per-cell SH history for the coarsest probe level. Indexed by
    // 16px screen cell, so it only needs one entry per cell rather than one
    // per probe slot. Zero-initialized so stale counts are never trusted.
    const uvec2 historyExtent =
        temporalImage ? temporalImage->GetExtent() : uvec2{1, 1};
    const u32 historyGridSize = mSettings.ProbeHistoryGridSize;
    mProbeHistoryCellsX =
        (historyExtent.x + historyGridSize - 1) / historyGridSize;
    const u32 historyCellsY =
        (historyExtent.y + historyGridSize - 1) / historyGridSize;
    mProbeHistoryCells =
        std::max(1u, mProbeHistoryCellsX * historyCellsY);
    const u32 historySHBytes = mProbeHistoryCells * mSettings.SHProbeBytes;
    const u32 historyMetaBytes = mProbeHistoryCells * 32u;
    {
        std::vector<u8> zeroSH(historySHBytes, 0);
        mProbeHistorySH = std::shared_ptr<StorageBufferImpl>(
            StorageBufferImpl::Create(zeroSH.data(), historySHBytes, nullptr,
                                      "ProbeSHHistory"));
        std::vector<u8> zeroMeta(historyMetaBytes, 0);
        mProbeHistoryMeta = std::shared_ptr<StorageBufferImpl>(
            StorageBufferImpl::Create(zeroMeta.data(), historyMetaBytes,
                                      nullptr, "ProbeSHHistoryMeta"));
    }
    mResetProbeHistory = true;
    mHasPrevCameraForward = false;

    std::vector<std::shared_ptr<Image>> indirection(imageCount);
    std::vector<std::shared_ptr<Image>> errorMask(imageCount);
    std::vector<std::shared_ptr<Image>> indirectionDensified(imageCount);
    std::vector<std::shared_ptr<StorageBufferImpl>> probesBuffer(imageCount);
    mProbesBuffers.clear();
    for (u32 i = 0; i < imageCount; ++i) {
        indirection[i] = graph.GetTexture(mProbeIndirectionHandle, i);
        errorMask[i] = graph.GetTexture(mProbeErrorMaskHandle, i);
        indirectionDensified[i] =
            graph.GetTexture(mProbeIndirectionDensifiedHandle, i);
        probesBuffer[i] = graph.GetBuffer(mProbesBufferHandle, i);
        mProbesBuffers.push_back(probesBuffer[i]);
    }

    mPlaceProbesDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mPlaceProbesPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        if (!indirection[i] || !errorMask[i] || !probesBuffer[i]) {
            continue;
        }
        mPlaceProbesDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mPlaceProbesDescriptorSet->BindTexture("gDepthTexture",
                                               mGatherDepthTextures[i].get(), i,
                                               ImageLayout::ShaderReadOnly);
        mPlaceProbesDescriptorSet->BindTexture("gNormalTexture",
                                               mGatherNormalTextures[i].get(),
                                               i, ImageLayout::ShaderReadOnly);
        mPlaceProbesDescriptorSet->BindImage("uErrorMask", errorMask[i].get(),
                                             i, ImageLayout::General);
        mPlaceProbesDescriptorSet->BindImage("uProbeIndirectionMap",
                                             indirection[i].get(), i,
                                             ImageLayout::General);
        mPlaceProbesDescriptorSet->BindStorageBuffer(
            "ProbesBuffer", probesBuffer[i].get(), i, 0,
            mSettings.ProbesBufferSize());
    }

    mFloodFillDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mFloodFillPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        if (!indirection[i] || !indirectionDensified[i]) {
            continue;
        }
        mFloodFillDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mFloodFillDescriptorSet->BindTexture("gDepthTexture",
                                             mGatherDepthTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);
        mFloodFillDescriptorSet->BindTexture("gNormalTexture",
                                             mGatherNormalTextures[i].get(), i,
                                             ImageLayout::ShaderReadOnly);
        mFloodFillDescriptorSet->BindImage("uProbeIndirectionMapIn",
                                           indirection[i].get(), i,
                                           ImageLayout::General);
        mFloodFillDescriptorSet->BindImage("uProbeIndirectionMapOut",
                                           indirectionDensified[i].get(), i,
                                           ImageLayout::General);
    }

    mRayTraceDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mRayTracePipeline.get(), 0, imageCount));
    mLightManager = &lightManager;
    mBoundTlasGeneration.assign(imageCount, 0);
    mBoundRtInstanceGeneration.assign(imageCount, 0);
    mBoundLightGeneration.assign(imageCount, 0);
    mBoundMaterialBufferGeneration.assign(imageCount, 0);
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<Image> atlasImage =
            graph.GetTexture(mRayAtlasHandle, i);
        if (!atlasImage || !probesBuffer[i]) {
            continue;
        }
        mRayTraceDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mRayTraceDescriptorSet->BindTexture("gDepthTexture",
                                            mGatherDepthTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);
        mRayTraceDescriptorSet->BindTexture("gNormalTexture",
                                            mGatherNormalTextures[i].get(), i,
                                            ImageLayout::ShaderReadOnly);
        mRayTraceDescriptorSet->BindImage("outRadianceAtlas", atlasImage.get(),
                                          i, ImageLayout::General);
        mRayTraceDescriptorSet->BindStorageBuffer("ProbesBuffer",
                                                  probesBuffer[i].get(), i, 0,
                                                  mSettings.ProbesBufferSize());
        mRayTraceDescriptorSet->BindStorageBuffer(
            "Materials", MaterialManager::Get().GetMaterialsBuffer(i), i);
        mBoundMaterialBufferGeneration[i] =
            MaterialManager::Get().GetMaterialsBufferGeneration(i);
        if (auto *meshAddresses = MeshManager::Get().GetAddressBuffer(i)) {
            mRayTraceDescriptorSet->BindStorageBuffer("MeshAddresses",
                                                      meshAddresses, i);
        }
        if (auto *rtInstances = mRayTracing.GetInstanceInfoBuffer(i)) {
            mRayTraceDescriptorSet->BindStorageBuffer("RtInstances",
                                                      rtInstances, i);
            mBoundRtInstanceGeneration[i] =
                mRayTracing.GetInstanceInfoGeneration(i);
        }
        if (i < mEmissiveBuffers.size() && mEmissiveBuffers[i]) {
            mRayTraceDescriptorSet->BindStorageBuffer(
                "EmissiveTriangles", mEmissiveBuffers[i].get(), i, 0,
                emissiveBufferSize);
        }
        std::shared_ptr<StorageBufferImpl> neeShBuffer =
            graph.GetBuffer(mNEEShBufferHandle, i);
        if (neeShBuffer) {
            mRayTraceDescriptorSet->BindStorageBuffer(
                "ProbeNEESH", neeShBuffer.get(), i, 0,
                mSettings.SHBufferSize());
        }
        if (i < lightCountsBuffers.size()) {
            mRayTraceDescriptorSet->BindUniformBuffer(
                "LightCounts", lightCountsBuffers[i].get(), i);
        }
        if (i < skyUniformBuffers.size()) {
            mRayTraceDescriptorSet->BindUniformBuffer(
                "Settings", skyUniformBuffers[i].get(), i);
        }
        mBoundTlasGeneration[i] = 0;
    }

    mProjectToSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mProjectToSHPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> shBuffer =
            graph.GetBuffer(mSHBufferHandle, i);
        std::shared_ptr<StorageBufferImpl> neeShBuffer =
            graph.GetBuffer(mNEEShBufferHandle, i);
        if (!shBuffer || !probesBuffer[i] || !mRayAtlasTextures[i] ||
            !neeShBuffer) {
            continue;
        }
        mProjectToSHDescriptorSet->BindTexture("uRadianceAtlas",
                                               mRayAtlasTextures[i].get(), i,
                                               ImageLayout::ShaderReadOnly);
        mProjectToSHDescriptorSet->BindTexture("gNormalTexture",
                                               mGatherNormalTextures[i].get(),
                                               i, ImageLayout::ShaderReadOnly);
        mProjectToSHDescriptorSet->BindStorageBuffer(
            "ProbesBuffer", probesBuffer[i].get(), i, 0,
            mSettings.ProbesBufferSize());
        mProjectToSHDescriptorSet->BindStorageBuffer(
            "SHBuffer", shBuffer.get(), i, 0, mSettings.SHBufferSize());
        mProjectToSHDescriptorSet->BindStorageBuffer(
            "ProbeNEESH", neeShBuffer.get(), i, 0,
            mSettings.SHBufferSize());
    }

    mAccumulateProbeSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mAccumulateProbeSHPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> shBuffer =
            graph.GetBuffer(mSHBufferHandle, i);
        std::shared_ptr<StorageBufferImpl> accumSHBuffer =
            graph.GetBuffer(mAccumSHBufferHandle, i);
        if (!shBuffer || !accumSHBuffer || !probesBuffer[i] ||
            !mProbeHistorySH || !mProbeHistoryMeta) {
            continue;
        }
        mAccumulateProbeSHDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mAccumulateProbeSHDescriptorSet->BindTexture(
            "gDepthTexture", mGatherDepthTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mAccumulateProbeSHDescriptorSet->BindTexture(
            "gNormalTexture", mGatherNormalTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mAccumulateProbeSHDescriptorSet->BindStorageBuffer(
            "ProbesBuffer", probesBuffer[i].get(), i, 0,
            mSettings.ProbesBufferSize());
        mAccumulateProbeSHDescriptorSet->BindStorageBuffer(
            "SHBuffer", shBuffer.get(), i, 0, mSettings.SHBufferSize());
        mAccumulateProbeSHDescriptorSet->BindStorageBuffer(
            "AccumSHBuffer", accumSHBuffer.get(), i, 0,
            mSettings.SHBufferSize());
        mAccumulateProbeSHDescriptorSet->BindStorageBuffer(
            "HistorySHBuffer", mProbeHistorySH.get(), i, 0, historySHBytes);
        mAccumulateProbeSHDescriptorSet->BindStorageBuffer(
            "HistoryMetaBuffer", mProbeHistoryMeta.get(), i, 0,
            historyMetaBytes);
    }

    mFilterProbeSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mFilterProbeSHPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> shBuffer =
            graph.GetBuffer(mAccumSHBufferHandle, i);
        std::shared_ptr<StorageBufferImpl> filteredSHBuffer =
            graph.GetBuffer(mFilteredSHBufferHandle, i);
        if (!shBuffer || !filteredSHBuffer || !probesBuffer[i]) {
            continue;
        }
        mFilterProbeSHDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mFilterProbeSHDescriptorSet->BindTexture(
            "gDepthTexture", mGatherDepthTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mFilterProbeSHDescriptorSet->BindTexture(
            "gNormalTexture", mGatherNormalTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mFilterProbeSHDescriptorSet->BindTexture(
            "uProbeIndirectionMap", mGatherIndirectionTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mFilterProbeSHDescriptorSet->BindStorageBuffer(
            "ProbesBuffer", probesBuffer[i].get(), i, 0,
            mSettings.ProbesBufferSize());
        mFilterProbeSHDescriptorSet->BindStorageBuffer(
            "SHBuffer", shBuffer.get(), i, 0, mSettings.SHBufferSize());
        mFilterProbeSHDescriptorSet->BindStorageBuffer(
            "FilteredSHBuffer", filteredSHBuffer.get(), i, 0,
            mSettings.SHBufferSize());
    }

    mEvaluateRadianceDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mEvaluateRadiancePipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> filteredSHBuffer =
            graph.GetBuffer(mFilteredSHBufferHandle, i);
        std::shared_ptr<Image> radianceImage =
            graph.GetTexture(mGatherRadianceHandle, i);
        if (!filteredSHBuffer || !radianceImage) {
            continue;
        }
        mEvaluateRadianceDescriptorSet->BindUniformBuffer(
            "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
        mEvaluateRadianceDescriptorSet->BindTexture(
            "uDepthTexture", mGatherDepthTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mEvaluateRadianceDescriptorSet->BindTexture(
            "uNormalTexture", mGatherNormalTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mEvaluateRadianceDescriptorSet->BindTexture(
            "uProbeIndirectionMap", mGatherIndirectionTextures[i].get(), i,
            ImageLayout::ShaderReadOnly);
        mEvaluateRadianceDescriptorSet->BindStorageBuffer(
            "SHBuffer", filteredSHBuffer.get(), i, 0, mSettings.SHBufferSize());
        if (probesBuffer[i]) {
            mEvaluateRadianceDescriptorSet->BindStorageBuffer(
                "ProbesBuffer", probesBuffer[i].get(), i, 0,
                mSettings.ProbesBufferSize());
        }
        mEvaluateRadianceDescriptorSet->BindImage(
            "outRadiance", radianceImage.get(), i, ImageLayout::General);
    }

    for (u32 parity = 0; parity < 2; ++parity) {
        mTemporalAccumulateDescriptorSets[parity] =
            std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                mTemporalAccumulatePipeline.get(), 0, imageCount));
    }

    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<Image> frameTemporalImage =
            graph.GetTexture(mTemporalRadianceHandle, i);
        if (!frameTemporalImage || !mCurrentRadianceTextures[i] ||
            !mHistory.Images[0] || !mHistory.Images[1]) {
            continue;
        }

        for (u32 parity = 0; parity < 2; ++parity) {
            u32 readIndex = parity;
            u32 writeIndex = parity ^ 1u;
            DescriptorSet *descriptorSet =
                mTemporalAccumulateDescriptorSets[parity].get();

            descriptorSet->BindUniformBuffer(
                "CameraFrag", mRayTraceCameraBuffers[i].get(), i);
            descriptorSet->BindTexture("uCurrentRadiance",
                                       mCurrentRadianceTextures[i].get(), i,
                                       ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uDepthTexture",
                                       mGatherDepthTextures[i].get(), i,
                                       ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uNormalTexture",
                                       mGatherNormalTextures[i].get(), i,
                                       ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uMotionTexture",
                                       mMotionTextures[i].get(), i,
                                       ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uHistoryRadiance",
                                       mHistory.Textures[readIndex].get(), i,
                                       ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uHistoryCount",
                                       mHistory.CountTextures[readIndex].get(),
                                       i, ImageLayout::ShaderReadOnly);
            descriptorSet->BindTexture("uHistoryNormal",
                                       mHistory.NormalTextures[readIndex].get(),
                                       i, ImageLayout::ShaderReadOnly);
            descriptorSet->BindImage("outRadiance", frameTemporalImage.get(), i,
                                     ImageLayout::General);
            descriptorSet->BindImage("outHistory",
                                     mHistory.Images[writeIndex].get(), i,
                                     ImageLayout::General);
            descriptorSet->BindImage("outHistoryCount",
                                     mHistory.CountImages[writeIndex].get(), i,
                                     ImageLayout::General);
            descriptorSet->BindImage("outHistoryNormal",
                                     mHistory.NormalImages[writeIndex].get(), i,
                                     ImageLayout::General);
        }
    }
}
} // namespace SnowEngine
