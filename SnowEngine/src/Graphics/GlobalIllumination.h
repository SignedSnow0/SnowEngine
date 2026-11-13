#pragma once

#include <memory>
#include <random>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/LightManager.h"
#include "Graphics/Lights.h"
#include "Graphics/RayTracing.h"
#include "Graphics/RenderGraph.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class CommandBuffer;
class ComputePipeline;
class DescriptorSet;
class ICamera;
class Image;
class Scene;
class Texture;

class GlobalIllumination {
public:
    GlobalIllumination() = default;

    void OnAttach(u32 imageCount);
    void OnSceneChanged(const std::shared_ptr<Scene> &scene);
    void OnUpdate(const std::shared_ptr<ICamera> &camera, u32 frameIndex);

    void AddPasses(RenderGraph::RenderGraph &graph, uvec2 extent,
                   RenderGraph::ResourceID gNormal,
                   RenderGraph::ResourceID gDepth,
                   RenderGraph::ResourceID gMotion);

    void Rebuild(u32 imageCount, RenderGraph::RenderGraph &graph,
                 LightManager &lightManager,
                 const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
                     &lightCountsBuffers);

    RayTracing &GetRayTracing() { return mRayTracing; }

    RenderGraph::ResourceID GetGatherRadianceHandle() const {
        return mGatherRadianceHandle;
    }

    RenderGraph::ResourceID GetTemporalRadianceHandle() const {
        return mTemporalRadianceHandle;
    }

    void ResetHistory();

private:
    struct RayTraceCameraData {
        mat4 ViewProj;
        mat4 InvViewProj;
        vec4 CameraPos;
    };

    struct Settings {
        u32 MaxProbes{16384};
        u32 ProbeTexelSize{8};
        u32 ProbesPerAtlasRow{128};
        u32 ProbeGridSizes[3]{16, 8, 4};
        u32 ProbeGridLevels{static_cast<u32>(std::size(ProbeGridSizes))};
        u32 FloodFillStep{ProbeGridSizes[0]};
        u32 SHProbeBytes{9u * 16u};
        f32 MaxHistorySamples{256.0f};

        uvec2 AtlasExtent() const;
        u64 ProbesBufferSize() const;
        u64 SHBufferSize() const;
    } mSettings;

    RenderGraph::ResourceID mGDepthHandle{0};
    RenderGraph::ResourceID mGNormalHandle{0};
    RenderGraph::ResourceID mGMotionHandle{0};
    RenderGraph::ResourceID mRayAtlasHandle{0};
    RenderGraph::BufferID mSHBufferHandle{0};
    RenderGraph::BufferID mFilteredSHBufferHandle{0};
    RenderGraph::ResourceID mGatherRadianceHandle{0};
    RenderGraph::ResourceID mTemporalRadianceHandle{0};

    RenderGraph::ResourceID mProbeIndirectionHandle{0};
    RenderGraph::ResourceID mProbeIndirectionDensifiedHandle{0};
    RenderGraph::ResourceID mProbeErrorMaskHandle{0};
    RenderGraph::BufferID mProbesBufferHandle{0};

    RayTracing mRayTracing;

    struct HistoryState {
        std::shared_ptr<Image> Images[2];
        std::shared_ptr<Texture> Textures[2];
        std::shared_ptr<Image> CountImages[2];
        std::shared_ptr<Texture> CountTextures[2];
        u32 Parity{0};
        b8 Valid{false};
    };

    uvec2 mGridJitter{0};
    vec2 mDirectionJitter{0.0f};
    std::mt19937 mJitterRng{std::random_device{}()};

    std::shared_ptr<ComputePipeline> mPlaceProbesPipeline;
    std::shared_ptr<DescriptorSet> mPlaceProbesDescriptorSet;

    std::shared_ptr<ComputePipeline> mFloodFillPipeline;
    std::shared_ptr<DescriptorSet> mFloodFillDescriptorSet;

    std::shared_ptr<ComputePipeline> mRayTracePipeline;
    std::shared_ptr<DescriptorSet> mRayTraceDescriptorSet;

    std::shared_ptr<ComputePipeline> mProjectToSHPipeline;
    std::shared_ptr<DescriptorSet> mProjectToSHDescriptorSet;

    std::shared_ptr<ComputePipeline> mFilterProbeSHPipeline;
    std::shared_ptr<DescriptorSet> mFilterProbeSHDescriptorSet;

    std::shared_ptr<ComputePipeline> mEvaluateRadiancePipeline;
    std::shared_ptr<DescriptorSet> mEvaluateRadianceDescriptorSet;

    std::shared_ptr<ComputePipeline> mTemporalAccumulatePipeline;
    std::shared_ptr<DescriptorSet> mTemporalAccumulateDescriptorSets[2];

    std::vector<std::unique_ptr<UniformBuffer<RayTraceCameraData>>>
        mRayTraceCameraBuffers;
    std::vector<std::shared_ptr<Texture>> mMotionTextures;
    std::vector<std::shared_ptr<Texture>> mRayAtlasTextures;
    std::vector<std::shared_ptr<Texture>> mCurrentRadianceTextures;
    HistoryState mHistory;

    std::vector<std::shared_ptr<Texture>> mGatherDepthTextures;
    std::vector<std::shared_ptr<Texture>> mGatherNormalTextures;
    std::vector<std::shared_ptr<Texture>> mGatherIndirectionTextures;

    std::vector<const TopLevelAccelerationStructure *> mBoundTlas;
    LightManager *mLightManager{nullptr};
    std::vector<u32> mBoundLightGeneration;

    // TODO: GPU only storage buffer class
    std::vector<std::shared_ptr<StorageBufferImpl>> mProbesBuffers;
};
} // namespace SnowEngine