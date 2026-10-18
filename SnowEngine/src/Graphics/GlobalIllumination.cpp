#include "Graphics/GlobalIllumination.h"

#include <cmath>
#include <iterator>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/ICamera.h"
#include "Graphics/LightManager.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
static constexpr u64 kSHProbeBytes = 9u * 16u;

static constexpr u32 kMaxDynamicProbes = 1u << 20;

static u64 DynamicProbeBufferSize() {
    return sizeof(u32) * 4 + sizeof(u32) * 2 * kMaxDynamicProbes;
}

static uvec2 ProbeExtent(uvec2 extent) {
    return uvec2(std::ceilf(extent.x / 16.0f), std::ceilf(extent.y / 16.0f));
}

GlobalIllumination::GlobalIllumination() = default;

void GlobalIllumination::OnAttach(u32 imageCount) {
    Asset<Shader> rayTraceShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/rayTrace.comp", ShaderStage::Compute);
    mRayTracePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(rayTraceShader));

    Asset<Shader> projectToSHShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/projectToSH.comp", ShaderStage::Compute);
    mProjectToSHPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(projectToSHShader));

    Asset<Shader> evaluateRadianceShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/evaluateRadiance.comp",
        ShaderStage::Compute);
    mEvaluateRadiancePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(evaluateRadianceShader));

    Asset<Shader> dynamicProbeShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/gi/placeDynamicProbes.comp",
        ShaderStage::Compute);
    mDynamicProbePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(dynamicProbeShader));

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
}

void GlobalIllumination::AddPasses(
    RenderGraph::RenderGraph &graph, uvec2 extent,
    RenderGraph::ResourceID gColor, RenderGraph::ResourceID gNormal,
    RenderGraph::ResourceID gDepth, RenderGraph::ResourceID gMotion,
    LightManager &lightManager,
    const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
        &lightCountsBuffers) {
    (void)gColor;
    mGDepthHandle = gDepth;
    mGNormalHandle = gNormal;
    mGMotionHandle = gMotion;

    struct ProbePassData {
        RenderGraph::ResourceID probeDepths;
        RenderGraph::ResourceID probeNormals;
        uvec2 probeExtent;
    };

    graph.AddPass<ProbePassData>(
        "Probe Placement", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       ProbePassData &passData) {
            passData.probeExtent = ProbeExtent(extent);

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

    graph.AddPass<RayTracePassData>(
        "Ray Trace", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       RayTracePassData &passData) {
            passData.probeExtent = ProbeExtent(extent);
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
        [this, &lightManager, &lightCountsBuffers](
            RayTracePassData &passData, const RenderGraph::ExecuteContext &ctx,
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
                "Materials", MaterialManager::Get().GetMaterialsBuffer(),
                frameIndex);
            lightManager.BindToDescriptorSet(mRayTraceDescriptorSet, frameIndex,
                                             "DirectionalLights", "PointLights",
                                             "SpotLights");
            if (frameIndex < lightCountsBuffers.size()) {
                mRayTraceDescriptorSet->BindUniformBuffer(
                    "LightCounts", lightCountsBuffers[frameIndex].get(),
                    frameIndex);
            }
            mRayTraceDescriptorSet->BindImage("outRadianceAtlas",
                                              atlasImage.get(), frameIndex,
                                              ImageLayout::General);

            mRayTracePipeline->Bind(cmd);
            mRayTracePipeline->BindDescriptorSet(cmd, mRayTraceDescriptorSet);
            mRayTracePipeline->Dispatch(
                cmd, uvec2{passData.probeExtent.x, passData.probeExtent.y});
        });

    struct ProjectToSHData {
        RenderGraph::BufferID shBuffer;
        uvec2 probeExtent;
        u64 shBufferSize;
    };

    graph.AddPass<ProjectToSHData>(
        "Project To SH", RenderGraph::PassType::Compute,
        [this, extent](RenderGraph::RenderGraphBuilder &builder,
                       ProjectToSHData &passData) {
            passData.probeExtent = ProbeExtent(extent);
            passData.shBufferSize = static_cast<u64>(passData.probeExtent.x) *
                                    static_cast<u64>(passData.probeExtent.y) *
                                    kSHProbeBytes;

            passData.shBuffer = builder.CreateBuffer(
                "ProbeSH", {.Size = passData.shBufferSize});

            builder.ReadTexture(mRayAtlasHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.WriteBuffer(passData.shBuffer,
                                RenderGraph::ResourceUsage::ShaderWrite);

            mSHBufferHandle = passData.shBuffer;
        },
        [this](ProjectToSHData &passData,
               const RenderGraph::ExecuteContext &ctx,
               const std::shared_ptr<CommandBuffer> &cmd) {
            u32 frameIndex = cmd->GetCurrentFrameIndex();

            std::shared_ptr<StorageBufferImpl> shBuffer =
                ctx.GetBuffer(passData.shBuffer);
            Texture *atlasTexture = mRayAtlasTextures[frameIndex].get();
            if (!shBuffer || !atlasTexture) {
                return;
            }

            mProjectToSHDescriptorSet->BindTexture(
                "uRadianceAtlas", mRayAtlasTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mProjectToSHDescriptorSet->BindStorageBuffer(
                "SHBuffer", shBuffer.get(), frameIndex, 0,
                passData.shBufferSize);

            mProjectToSHPipeline->Bind(cmd);
            mProjectToSHPipeline->BindDescriptorSet(cmd,
                                                    mProjectToSHDescriptorSet);
            mProjectToSHPipeline->Dispatch(
                cmd, uvec2{(passData.probeExtent.x + 7) / 8,
                           (passData.probeExtent.y + 7) / 8});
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
            builder.ReadTexture(mProbeDepthHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadTexture(mProbeNormalsHandle,
                                RenderGraph::ResourceUsage::ShaderRead);
            builder.ReadBuffer(mSHBufferHandle,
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

            if (!mEvaluateRadianceDescriptorSet ||
                frameIndex >= mRayTraceCameraBuffers.size() ||
                frameIndex >= mGatherDepthTextures.size() ||
                frameIndex >= mGatherNormalTextures.size() ||
                frameIndex >= mGatherProbeDepthTextures.size() ||
                frameIndex >= mGatherProbeNormalTextures.size()) {
                return;
            }

            std::shared_ptr<StorageBufferImpl> shBuffer =
                ctx.GetBuffer(mSHBufferHandle);
            std::shared_ptr<Image> radianceImage =
                ctx.GetTexture(passData.radiance);
            if (!shBuffer || !radianceImage) {
                return;
            }

            uvec2 probeExtent = ProbeExtent(passData.extent);
            u64 shBufferSize = static_cast<u64>(probeExtent.x) *
                               static_cast<u64>(probeExtent.y) * kSHProbeBytes;

            mEvaluateRadianceDescriptorSet->BindUniformBuffer(
                "CameraFrag", mRayTraceCameraBuffers[frameIndex].get(),
                frameIndex);
            mEvaluateRadianceDescriptorSet->BindTexture(
                "uDepthTexture", mGatherDepthTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mEvaluateRadianceDescriptorSet->BindTexture(
                "uNormalTexture", mGatherNormalTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mEvaluateRadianceDescriptorSet->BindTexture(
                "uProbeDepths", mGatherProbeDepthTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mEvaluateRadianceDescriptorSet->BindTexture(
                "uProbeNormals", mGatherProbeNormalTextures[frameIndex].get(),
                frameIndex, ImageLayout::ShaderReadOnly);
            mEvaluateRadianceDescriptorSet->BindStorageBuffer(
                "SHBuffer", shBuffer.get(), frameIndex, 0, shBufferSize);
            mEvaluateRadianceDescriptorSet->BindImage(
                "outRadiance", radianceImage.get(), frameIndex,
                ImageLayout::General);

            mEvaluateRadiancePipeline->Bind(cmd);
            mEvaluateRadiancePipeline->BindDescriptorSet(
                cmd, mEvaluateRadianceDescriptorSet);
            mEvaluateRadiancePipeline->Dispatch(
                cmd, uvec2{(passData.extent.x + 7) / 8,
                           (passData.extent.y + 7) / 8});
        });

    static constexpr u32 kGridSizes[] = {16, 8, 4, 2};
    static constexpr u32 kLevels = static_cast<u32>(std::size(kGridSizes));

    struct DynamicProbePassData {
        RenderGraph::ResourceID inMask;
        RenderGraph::ResourceID outMask;
        RenderGraph::BufferID probeBuffer;
        u32 gridSize;
        u32 maxProbes;
        uvec2 extent;
    };

    for (u32 level = 0; level < kLevels; ++level) {
        u32 gridSize = kGridSizes[level];

        graph.AddPass<DynamicProbePassData>(
            "Dynamic Probes " + std::to_string(gridSize),
            RenderGraph::PassType::Compute,
            [this, extent, level,
             gridSize](RenderGraph::RenderGraphBuilder &builder,
                       DynamicProbePassData &passData) {
                if (level == 0) {
                    mDynamicProbeIndirectionHandle = builder.CreateTexture(
                        "ProbeIndirection", {.Size = uvec3(extent, 1),
                                             .Format = ImageFormat::R32_UINT,
                                             .MultiWriter = true});
                    mDynamicProbeBufferHandle = builder.CreateBuffer(
                        "DynamicProbes", {.Size = DynamicProbeBufferSize(),
                                          .MultiWriter = true});
                    mDynamicProbeUnusedMaskHandle = builder.CreateTexture(
                        "ProbeMaskUnused", {.Size = uvec3(1, 1, 1),
                                            .Format = ImageFormat::R8_UINT});
                }

                passData.inMask = level == 0
                                      ? mDynamicProbeUnusedMaskHandle
                                      : mDynamicProbeMaskHandles[level - 1];
                passData.outMask = builder.CreateTexture(
                    "ProbeMask" + std::to_string(gridSize),
                    {.Size = uvec3(extent, 1), .Format = ImageFormat::R8_UINT});
                mDynamicProbeMaskHandles[level] = passData.outMask;

                passData.probeBuffer = mDynamicProbeBufferHandle;
                passData.gridSize = gridSize;
                passData.maxProbes = kMaxDynamicProbes;
                passData.extent = extent;

                builder.ReadTexture(mGDepthHandle,
                                    RenderGraph::ResourceUsage::ShaderRead);
                builder.ReadTexture(mGNormalHandle,
                                    RenderGraph::ResourceUsage::ShaderRead);
                builder.ReadTexture(
                    mDynamicProbeIndirectionHandle,
                    RenderGraph::ResourceUsage::ShaderReadStorage);
                builder.WriteTexture(mDynamicProbeIndirectionHandle,
                                     RenderGraph::ResourceUsage::ShaderWrite);
                builder.ReadTexture(
                    passData.inMask,
                    RenderGraph::ResourceUsage::ShaderReadStorage);
                builder.WriteTexture(passData.outMask,
                                     RenderGraph::ResourceUsage::ShaderWrite);
                builder.ReadBuffer(passData.probeBuffer,
                                   RenderGraph::ResourceUsage::ShaderRead);
                builder.WriteBuffer(passData.probeBuffer,
                                    RenderGraph::ResourceUsage::ShaderWrite);
            },
            [this, level](DynamicProbePassData &passData,
                          const RenderGraph::ExecuteContext &ctx,
                          const std::shared_ptr<CommandBuffer> &cmd) {
                u32 frameIndex = cmd->GetCurrentFrameIndex();

                if (!mDynamicProbeDescriptorSet ||
                    frameIndex >= mRayTraceCameraBuffers.size() ||
                    frameIndex >= mGatherDepthTextures.size() ||
                    frameIndex >= mGatherNormalTextures.size()) {
                    return;
                }

                std::shared_ptr<Image> indirectionImage =
                    ctx.GetTexture(mDynamicProbeIndirectionHandle);
                std::shared_ptr<Image> inMaskImage =
                    ctx.GetTexture(passData.inMask);
                std::shared_ptr<Image> outMaskImage =
                    ctx.GetTexture(passData.outMask);
                std::shared_ptr<StorageBufferImpl> probeBuffer =
                    ctx.GetBuffer(passData.probeBuffer);
                if (!indirectionImage || !inMaskImage || !outMaskImage ||
                    !probeBuffer) {
                    return;
                }

                if (level == 0) {
                    indirectionImage->Clear(cmd,
                                            ClearColorValue(0u, 0u, 0u, 0u),
                                            ImageLayout::General);
                    u32 zeroHeader[4] = {0u, 0u, 0u, 0u};
                    probeBuffer->Update(zeroHeader, 0, sizeof(zeroHeader));
                }

                mDynamicProbeDescriptorSet->BindUniformBuffer(
                    "CameraFrag", mRayTraceCameraBuffers[frameIndex].get(),
                    frameIndex);
                mDynamicProbeDescriptorSet->BindTexture(
                    "gDepthTexture", mGatherDepthTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly);
                mDynamicProbeDescriptorSet->BindTexture(
                    "gNormalTexture", mGatherNormalTextures[frameIndex].get(),
                    frameIndex, ImageLayout::ShaderReadOnly);
                mDynamicProbeDescriptorSet->BindImage(
                    "uInErrorMask", inMaskImage.get(), frameIndex,
                    ImageLayout::General);
                mDynamicProbeDescriptorSet->BindImage(
                    "uOutErrorMask", outMaskImage.get(), frameIndex,
                    ImageLayout::General);
                mDynamicProbeDescriptorSet->BindImage(
                    "uProbeIndirection", indirectionImage.get(), frameIndex,
                    ImageLayout::General);
                mDynamicProbeDescriptorSet->BindStorageBuffer(
                    "DynamicProbesBuffer", probeBuffer.get(), frameIndex, 0,
                    DynamicProbeBufferSize());

                struct DynamicProbePushConstants {
                    u32 currentGridSize;
                    u32 maxProbes;
                } push{passData.gridSize, passData.maxProbes};

                u32 cellsX = (passData.extent.x + passData.gridSize - 1) /
                             passData.gridSize;
                u32 cellsY = (passData.extent.y + passData.gridSize - 1) /
                             passData.gridSize;

                mDynamicProbePipeline->Bind(cmd);
                mDynamicProbePipeline->PushConstant(cmd, "PushConstants", &push,
                                                    sizeof(push));
                mDynamicProbePipeline->BindDescriptorSet(
                    cmd, mDynamicProbeDescriptorSet);
                mDynamicProbePipeline->Dispatch(
                    cmd, uvec2{(cellsX + 7) / 8, (cellsY + 7) / 8});
            });
    }
}

void GlobalIllumination::Rebuild(u32 imageCount,
                                 RenderGraph::RenderGraph &graph) {
    mProjectToSHDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mProjectToSHPipeline.get(), 0, imageCount));
    mEvaluateRadianceDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mEvaluateRadiancePipeline.get(), 0, imageCount));
    mRayTraceDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mRayTracePipeline.get(), 0, imageCount));
    mDynamicProbeDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(mDynamicProbePipeline.get(), 0, imageCount));

    mRayProbeDepthTextures.resize(imageCount);
    mRayProbeNormalTextures.resize(imageCount);
    mRayAtlasTextures.resize(imageCount);
    mMotionTextures.resize(imageCount);
    mGatherDepthTextures.resize(imageCount);
    mGatherNormalTextures.resize(imageCount);
    mGatherProbeDepthTextures.resize(imageCount);
    mGatherProbeNormalTextures.resize(imageCount);
    mDynamicProbeDepthTextures.resize(imageCount);
    mDynamicProbeNormalTextures.resize(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mRayProbeDepthTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeDepthHandle, i));
        mRayProbeNormalTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeNormalsHandle, i));
        mRayAtlasTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mRayAtlasHandle, i));
        mMotionTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGMotionHandle, i));
        mGatherDepthTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGDepthHandle, i));
        mGatherNormalTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mGNormalHandle, i));
        mGatherProbeDepthTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeDepthHandle, i));
        mGatherProbeNormalTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeNormalsHandle, i));
        mDynamicProbeDepthTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeDepthHandle, i));
        mDynamicProbeNormalTextures[i] =
            std::make_shared<Texture>(graph.GetTexture(mProbeNormalsHandle, i));
    }
}
} // namespace SnowEngine
