#pragma once

#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Lights.h"
#include "Graphics/ProbePlacer.h"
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
class Texture;

struct RayTraceCameraData {
    mat4 ViewProj;
    mat4 InvViewProj;
    vec4 CameraPos;
};

class GlobalIllumination {
public:
    GlobalIllumination();

    void OnAttach(u32 imageCount);
    void OnUpdate(const std::shared_ptr<ICamera> &camera, u32 frameIndex);

    void
    AddPasses(RenderGraph::RenderGraph &graph, uvec2 extent,
              RenderGraph::ResourceID gColor, RenderGraph::ResourceID gNormal,
              RenderGraph::ResourceID gDepth, RenderGraph::ResourceID gMotion,
              class LightManager &lightManager,
              const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
                  &lightCountsBuffers);
    void Rebuild(u32 imageCount, RenderGraph::RenderGraph &graph);

    RayTracing &GetRayTracing() { return mRayTracing; }

    RenderGraph::ResourceID GetProbeDepthHandle() const {
        return mProbeDepthHandle;
    }
    RenderGraph::ResourceID GetProbeNormalsHandle() const {
        return mProbeNormalsHandle;
    }
    RenderGraph::ResourceID GetRayAtlasHandle() const {
        return mRayAtlasHandle;
    }
    RenderGraph::ResourceID GetGatherRadianceHandle() const {
        return mGatherRadianceHandle;
    }

private:
    RenderGraph::ResourceID mGDepthHandle{0};
    RenderGraph::ResourceID mGNormalHandle{0};
    RenderGraph::ResourceID mGMotionHandle{0};
    RenderGraph::ResourceID mProbeDepthHandle{0};
    RenderGraph::ResourceID mProbeNormalsHandle{0};
    RenderGraph::ResourceID mRayAtlasHandle{0};
    RenderGraph::BufferID mSHBufferHandle{0};
        RenderGraph::ResourceID mGatherRadianceHandle{0};
    RenderGraph::ResourceID mDynamicProbeIndirectionHandle{0};
    RenderGraph::ResourceID mDynamicProbeUnusedMaskHandle{0};
    RenderGraph::ResourceID mDynamicProbeMaskHandles[4]{};
    RenderGraph::BufferID mDynamicProbeBufferHandle{0};

    ProbePlacer mProbePlacer;
    RayTracing mRayTracing;

    std::shared_ptr<ComputePipeline> mRayTracePipeline;
    std::shared_ptr<DescriptorSet> mRayTraceDescriptorSet;

    std::vector<std::unique_ptr<UniformBuffer<RayTraceCameraData>>>
        mRayTraceCameraBuffers;
    std::vector<std::shared_ptr<Texture>> mRayProbeDepthTextures;
    std::vector<std::shared_ptr<Texture>> mRayProbeNormalTextures;
    std::vector<std::shared_ptr<Texture>> mRayAtlasTextures;
    std::vector<std::shared_ptr<Texture>> mMotionTextures;

    std::shared_ptr<ComputePipeline> mProjectToSHPipeline;
    std::shared_ptr<DescriptorSet> mProjectToSHDescriptorSet;

    std::shared_ptr<ComputePipeline> mEvaluateRadiancePipeline;
    std::shared_ptr<DescriptorSet> mEvaluateRadianceDescriptorSet;

    std::shared_ptr<ComputePipeline> mDynamicProbePipeline;
    std::shared_ptr<DescriptorSet> mDynamicProbeDescriptorSet;

    std::vector<std::shared_ptr<Texture>> mGatherDepthTextures;
    std::vector<std::shared_ptr<Texture>> mGatherNormalTextures;
    std::vector<std::shared_ptr<Texture>> mGatherProbeDepthTextures;
    std::vector<std::shared_ptr<Texture>> mGatherProbeNormalTextures;
    std::vector<std::shared_ptr<Texture>> mGatherRadianceTextures;

    std::vector<std::shared_ptr<Texture>> mDynamicProbeDepthTextures;
    std::vector<std::shared_ptr<Texture>> mDynamicProbeNormalTextures;
};
} // namespace SnowEngine
