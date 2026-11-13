#include "Graphics/GlobalIllumination.h"

#include <iterator>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/ICamera.h"
#include "Graphics/MaterialManager.h"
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
    RayTraceCameraData rayTraceCamera{
        .ViewProj = currentViewProj,
        .InvViewProj = glm::inverse(currentViewProj),
        .CameraPos = vec4(camera->GetPosition(), 1.0f),
    };
    mRayTraceCameraBuffers[frameIndex]->Update(&rayTraceCamera);

    std::uniform_int_distribution<u32> gridJitterDistribution(0, 15);
    std::uniform_real_distribution<f32> directionJitterDistribution(-0.5f,
                                                                    0.5f);

    mGridJitter = uvec2(gridJitterDistribution(mJitterRng),
                        gridJitterDistribution(mJitterRng));
    mDirectionJitter = vec2(directionJitterDistribution(mJitterRng),
                            directionJitterDistribution(mJitterRng));
}

void GlobalIllumination::OnSceneChanged(const std::shared_ptr<Scene> &scene) {
    if (Application::Get()) {
        Application::Get()->WaitGpuIdle();
    }

    for (auto &tlas : mBoundTlas) {
        tlas = nullptr;
    }

    mRayTracing.OnSceneChanged(scene);
}

void GlobalIllumination::ResetHistory() {
    mHistory.Parity = 0;
    mHistory.Valid = false;
}

void GlobalIllumination::AddPasses(RenderGraph::RenderGraph &graph,
                                   uvec2 extent,
                                   RenderGraph::ResourceID gNormal,
                                   RenderGraph::ResourceID gDepth,
                                   RenderGraph::ResourceID gMotion) {
    mGDepthHandle = gDepth;
    mGNormalHandle = gNormal;
    mGMotionHandle = gMotion;

    struct ResetProbesPassData {
        RenderGraph::ResourceID indirection;
        RenderGraph::ResourceID errorMask;
        RenderGraph::BufferID probesBuffer;
    };

    graph.AddPass<ResetProbesPassData>(
        "Reset Probes", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       ResetProbesPassData &passData) {
            mProbeIndirectionHandle = builder.CreateTexture(
                "ProbeIndirection", {.Size = uvec3(extent, 1),
                                     .Format = ImageFormat::R32_UINT,
                                     .MultiWriter = true});
            mProbeErrorMaskHandle = builder.CreateTexture(
                "ProbeErrorMask", {.Size = uvec3(extent, 1),
                                   .Format = ImageFormat::R8_UINT,
                                   .MultiWriter = true});
            mProbesBufferHandle = builder.CreateBuffer(
                "ProbesBuffer",
                {.Size = mSettings.ProbesBufferSize(), .MultiWriter = true});

            passData.indirection = mProbeIndirectionHandle;
            passData.errorMask = mProbeErrorMaskHandle;
            passData.probesBuffer = mProbesBufferHandle;

            builder.WriteTexture(mProbeIndirectionHandle,
                                 RenderGraph::ResourceUsage::ShaderWrite);
            builder.WriteTexture(mProbeErrorMaskHandle,
                                 RenderGraph::ResourceUsage::ShaderWrite);
            builder.WriteBuffer(mProbesBufferHandle,
                                RenderGraph::ResourceUsage::ShaderWrite);
        },
        [](ResetProbesPassData &passData,
           const RenderGraph::ExecuteContext &ctx,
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
        RenderGraph::ResourceID indirection;
        RenderGraph::ResourceID errorMask;
        RenderGraph::BufferID probesBuffer;
        u32 gridSize;
        u32 maxProbes;
        uvec2 extent;
    };

    for (u32 level = 0; level < mSettings.ProbeGridLevels; ++level) {
        u32 gridSize = mSettings.ProbeGridSizes[level];

        graph.AddPass<PlaceProbesPassData>(
            "Place Probes " + std::to_string(gridSize),
            RenderGraph::PassType::Compute,
            [this, extent, gridSize](RenderGraph::RenderGraphBuilder &builder,
                                     PlaceProbesPassData &passData) {
                passData.indirection = mProbeIndirectionHandle;
                passData.errorMask = mProbeErrorMaskHandle;
                passData.probesBuffer = mProbesBufferHandle;
                passData.gridSize = gridSize;
                passData.maxProbes = mSettings.MaxProbes;
                passData.extent = extent;

                builder.ReadTexture(mGDepthHandle,
                                    RenderGraph::ResourceUsage::ShaderRead);
                builder.ReadTexture(mGNormalHandle,
                                    RenderGraph::ResourceUsage::ShaderRead);
                builder.ReadTexture(
                    mProbeIndirectionHandle,
                    RenderGraph::ResourceUsage::ShaderReadStorage);
                builder.ReadTexture(
                    mProbeErrorMaskHandle,
                    RenderGraph::ResourceUsage::ShaderReadStorage);

                builder.WriteTexture(mProbeIndirectionHandle,
                                     RenderGraph::ResourceUsage::ShaderWrite);
                builder.WriteTexture(mProbeErrorMaskHandle,
                                     RenderGraph::ResourceUsage::ShaderWrite);

                builder.ReadBuffer(mProbesBufferHandle,
                                   RenderGraph::ResourceUsage::ShaderRead);

                builder.WriteBuffer(mProbesBufferHandle,
                                    RenderGraph::ResourceUsage::ShaderWrite);
            },
            [this](PlaceProbesPassData &passData,
                   const RenderGraph::ExecuteContext &ctx,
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
        RenderGraph::ResourceID indirectionIn;
        RenderGraph::ResourceID indirectionOut;
        uvec2 extent;
    };

    graph.AddPass<FloodFillPassData>(
        "Flood Fill Probes", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       FloodFillPassData &passData) {
            passData.indirectionOut = builder.CreateTexture(
                "ProbeIndirectionDensified",
                {.Size = uvec3(extent, 1), .Format = ImageFormat::R32_UINT});

            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionHandle,
                                RenderGraph::ResourceUsage::ShaderReadStorage);
            builder.WriteTexture(passData.indirectionOut,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mProbeIndirectionDensifiedHandle = passData.indirectionOut;
            passData.indirectionIn = mProbeIndirectionHandle;
            passData.extent = extent;
        },
        [this](FloodFillPassData &passData,
               const RenderGraph::ExecuteContext &ctx,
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
        RenderGraph::ResourceID radianceAtlas;
        RenderGraph::BufferID probesBuffer;
        uvec2 extent;
    };

    graph.AddPass<RayTracePassData>(
        "Ray Trace", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       RayTracePassData &passData) {
            passData.radianceAtlas = builder.CreateTexture(
                "RayRadianceAtlas",
                {.Size = uvec3(mSettings.AtlasExtent(), 1),
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle,
                               RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.radianceAtlas,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mRayAtlasHandle = passData.radianceAtlas;
            passData.probesBuffer = mProbesBufferHandle;
            passData.extent = extent;
        },
        [this](RayTracePassData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            if (frameIndex >= mBoundTlas.size() || !mRayTraceDescriptorSet) {
                return;
            }

            if (mLightManager && mBoundLightGeneration[frameIndex] !=
                                     mLightManager->GetGeneration()) {
                mLightManager->BindToDescriptorSet(
                    mRayTraceDescriptorSet, frameIndex, "DirectionalLights",
                    "PointLights", "SpotLights");
                mBoundLightGeneration[frameIndex] =
                    mLightManager->GetGeneration();
            }

            const TopLevelAccelerationStructure *tlas =
                mRayTracing.GetTopLevelAccelerationStructure();
            if (!tlas) {
                return;
            }
            if (mBoundTlas[frameIndex] != tlas) {
                mRayTraceDescriptorSet->BindAccelerationStructure(3u, tlas,
                                                                  frameIndex);
                mBoundTlas[frameIndex] = tlas;
            }

            struct RayTracePushConstants {
                uvec2 screenSize;
                u32 atlasTilesX;
                f32 maxRayDistance;
                f32 directionJitterX;
                f32 directionJitterY;
            } push{passData.extent, mSettings.ProbesPerAtlasRow, 1000.0f,
                   mDirectionJitter.x, mDirectionJitter.y};

            mRayTracePipeline->Bind(cmd);
            mRayTracePipeline->PushConstant(cmd, "PushConstants", &push,
                                            sizeof(push));
            mRayTracePipeline->BindDescriptorSet(cmd, mRayTraceDescriptorSet);
            mRayTracePipeline->Dispatch(cmd, uvec3{mSettings.MaxProbes, 1, 1});
        });

    struct ProjectToSHData {
        RenderGraph::BufferID shBuffer;
        RenderGraph::BufferID probesBuffer;
    };

    graph.AddPass<ProjectToSHData>(
        "Project To SH", RenderGraph::PassType::Compute,
        [this](RenderGraph::RenderGraphBuilder &builder,
               ProjectToSHData &passData) {
            passData.shBuffer = builder.CreateBuffer(
                "ProbeSH", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mRayAtlasHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle,
                               RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.shBuffer,
                                RenderGraph::ResourceUsage::ShaderWrite);

            mSHBufferHandle = passData.shBuffer;
            passData.probesBuffer = mProbesBufferHandle;
        },
        [this](ProjectToSHData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            if (!mProjectToSHDescriptorSet) {
                return;
            }

            struct ProjectToSHPushConstants {
                u32 atlasTilesX;
                f32 directionJitterX;
                f32 directionJitterY;
            } push{mSettings.ProbesPerAtlasRow, mDirectionJitter.x,
                   mDirectionJitter.y};

            mProjectToSHPipeline->Bind(cmd);
            mProjectToSHPipeline->PushConstant(cmd, "PushConstants", &push,
                                               sizeof(push));
            mProjectToSHPipeline->BindDescriptorSet(cmd,
                                                    mProjectToSHDescriptorSet);
            mProjectToSHPipeline->Dispatch(cmd,
                                           (mSettings.MaxProbes + 63) / 64);
        });

    struct FilterProbeSHData {
        RenderGraph::BufferID filteredSHBuffer;
        RenderGraph::BufferID probesBuffer;
    };

    graph.AddPass<FilterProbeSHData>(
        "Filter Probe SH", RenderGraph::PassType::Compute,
        [this](RenderGraph::RenderGraphBuilder &builder,
               FilterProbeSHData &passData) {
            passData.filteredSHBuffer = builder.CreateBuffer(
                "ProbeSHFiltered", {.Size = mSettings.SHBufferSize()});

            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionDensifiedHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadBuffer(mProbesBufferHandle,
                               RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadBuffer(mSHBufferHandle,
                               RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.filteredSHBuffer,
                                RenderGraph::ResourceUsage::ShaderWrite);

            mFilteredSHBufferHandle = passData.filteredSHBuffer;
            passData.probesBuffer = mProbesBufferHandle;
        },
        [this](FilterProbeSHData &passData,
               const RenderGraph::ExecuteContext &ctx,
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
        RenderGraph::ResourceID radiance;
        uvec2 extent;
    };

    graph.AddPass<LightGatherData>(
        "Light Gather", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       LightGatherData &passData) {
            passData.radiance = builder.CreateTexture(
                "GatherRadiance", {.Size = uvec3(extent, 1),
                                   .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeIndirectionDensifiedHandle,
                                RenderGraph::ResourceUsage::ShaderRead);

            builder.ReadBuffer(mFilteredSHBufferHandle,
                               RenderGraph::ResourceUsage::ShaderRead);

            builder.WriteTexture(passData.radiance,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mGatherRadianceHandle = passData.radiance;
            passData.extent = extent;
        },
        [this](LightGatherData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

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
        RenderGraph::ResourceID temporalRadiance;
        uvec2 extent;
    };

    graph.AddPass<TemporalAccumulatePassData>(
        "Temporal Accumulate", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       TemporalAccumulatePassData &passData) {
            passData.temporalRadiance = builder.CreateTexture(
                "TemporalRadiance",
                {.Size = uvec3(extent, 1),
                 .Format = ImageFormat::R16G16B16A16_SFLOAT});

            builder.ReadTexture(mGatherRadianceHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGNormalHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mGMotionHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteTexture(passData.temporalRadiance,
                                 RenderGraph::ResourceUsage::ShaderWrite);

            mTemporalRadianceHandle = passData.temporalRadiance;
            passData.extent = extent;
        },
        [this](TemporalAccumulatePassData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            if (!mTemporalAccumulatePipeline) {
                return;
            }

            HistoryState &history = mHistory;
            if (!history.Images[0] || !history.Images[1] ||
                !history.CountImages[0] || !history.CountImages[1]) {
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

            f32 maxHistorySamples = mSettings.MaxHistorySamples;

            struct TemporalPushConstants {
                u32 historyValid;
                f32 maxHistorySamples;
            } push{history.Valid ? 1u : 0u, maxHistorySamples};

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
    u32 imageCount, RenderGraph::RenderGraph &graph, LightManager &lightManager,
    const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
        &lightCountsBuffers) {
    mMotionTextures.resize(imageCount);
    mRayAtlasTextures.resize(imageCount);
    mCurrentRadianceTextures.resize(imageCount);
    mGatherDepthTextures.resize(imageCount);
    mGatherNormalTextures.resize(imageCount);
    mGatherIndirectionTextures.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mMotionTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGMotionHandle, i));
        mRayAtlasTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mRayAtlasHandle, i));
        mCurrentRadianceTextures[i] = std::make_shared<Texture>(
            graph.GetTexture(mGatherRadianceHandle, i));
        mGatherDepthTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGDepthHandle, i));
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
        }
    }
    mHistory.Parity = 0;
    mHistory.Valid = false;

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
    mBoundTlas.assign(imageCount, nullptr);
    mBoundLightGeneration.assign(imageCount, ~0u);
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
            "Materials", MaterialManager::Get().GetMaterialsBuffer(), i);
        if (i < lightCountsBuffers.size()) {
            mRayTraceDescriptorSet->BindUniformBuffer(
                "LightCounts", lightCountsBuffers[i].get(), i);
        }
        mBoundTlas[i] = nullptr;
    }

    mProjectToSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mProjectToSHPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> shBuffer =
            graph.GetBuffer(mSHBufferHandle, i);
        if (!shBuffer || !probesBuffer[i] || !mRayAtlasTextures[i]) {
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
    }

    mFilterProbeSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mFilterProbeSHPipeline.get(), 0, imageCount));
    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<StorageBufferImpl> shBuffer =
            graph.GetBuffer(mSHBufferHandle, i);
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
        mEvaluateRadianceDescriptorSet->BindImage(
            "outRadiance", radianceImage.get(), i, ImageLayout::General);
    }

    for (u32 parity = 0; parity < 2; ++parity) {
        mTemporalAccumulateDescriptorSets[parity] =
            std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                mTemporalAccumulatePipeline.get(), 0, imageCount));
    }

    for (u32 i = 0; i < imageCount; ++i) {
        std::shared_ptr<Image> temporalImage =
            graph.GetTexture(mTemporalRadianceHandle, i);
        if (!temporalImage || !mCurrentRadianceTextures[i] ||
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
            descriptorSet->BindImage("outRadiance", temporalImage.get(), i,
                                     ImageLayout::General);
            descriptorSet->BindImage("outHistory",
                                     mHistory.Images[writeIndex].get(), i,
                                     ImageLayout::General);
            descriptorSet->BindImage("outHistoryCount",
                                     mHistory.CountImages[writeIndex].get(), i,
                                     ImageLayout::General);
        }
    }
}
} // namespace SnowEngine
