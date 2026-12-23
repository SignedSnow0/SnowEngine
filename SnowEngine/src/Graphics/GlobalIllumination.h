#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/LightManager.h"
#include "Graphics/Lights.h"
#include "Graphics/RayTracing.h"
#include "Graphics/RenderGraph.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
class CommandBuffer;
class ComputePipeline;
class DescriptorSet;
class ICamera;
class Image;
class Scene;
class Texture;

/**
 * @brief Screen-space global illumination driven by ray-traced irradiance
 * probes and spherical harmonics.
 *
 * Owns the probe placement, flood-fill, ray tracing, SH projection/filtering,
 * radiance evaluation, and temporal accumulation compute passes, and exposes
 * the resulting radiance textures to the render graph.
 */
class GlobalIllumination {
public:
    GlobalIllumination() = default;

    /**
     * @brief Initializes per-image GI resources.
     *
     * @param imageCount The number of images in flight.
     */
    void OnAttach(u32 imageCount);
    /**
     * @brief Rebinds the GI pipeline to a new scene.
     *
     * @param scene The new active scene.
     */
    void OnSceneChanged(const std::shared_ptr<Scene> &scene);
    /**
     * @brief Advances the probe grid, jitter, and history for a frame.
     *
     * @param camera The active camera.
     * @param frameIndex The frame-in-flight index.
     */
    void OnUpdate(const std::shared_ptr<ICamera> &camera, u32 frameIndex);

    /**
     * @brief Registers the GI passes and resources with a render graph.
     *
     * @param graph The render graph to add passes to.
     * @param extent The render extent.
     * @param gNormal The G-buffer normal resource.
     * @param gDepth The G-buffer depth resource.
     * @param gMotion The motion vector resource.
     */
    void AddPasses(RenderGraph &graph, uvec2 extent, ResourceHandle gNormal,
                   ResourceHandle gDepth, ResourceHandle gMotion);

    /**
     * @brief Rebuilds the GI descriptor sets and pipeline bindings.
     *
     * @param imageCount The number of images in flight.
     * @param graph The render graph owning the GI resources.
     * @param lightManager The light manager to bind.
     * @param lightCountsBuffers Per-frame light count uniform buffers.
     * @param skyUniformBuffers Per-frame sky uniform buffers.
     */
    void Rebuild(u32 imageCount, RenderGraph &graph, LightManager &lightManager,
                 const std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
                     &lightCountsBuffers,
                 const std::vector<std::unique_ptr<UniformBuffer<SkySettings>>>
                     &skyUniformBuffers);

    /**
     * @brief Gets the ray tracing subsystem.
     *
     * @return RayTracing& The ray tracing instance.
     */
    RayTracing &GetRayTracing() { return mRayTracing; }

    /**
     * @brief Gets the render graph handle of the gathered radiance texture.
     *
     * @return ResourceHandle The gather radiance resource.
     */
    ResourceHandle GetGatherRadianceHandle() const {
        return mGatherRadianceHandle;
    }

    /**
     * @brief Gets the render graph handle of the temporally accumulated
     * radiance texture.
     *
     * @return ResourceHandle The temporal radiance resource.
     */
    ResourceHandle GetTemporalRadianceHandle() const {
        return mTemporalRadianceHandle;
    }

    /**
     * @brief Invalidates the temporal history (e.g. after a camera change).
     */
    void ResetHistory();

private:
    struct RayTraceCameraData {
        mat4 ViewProj;
        mat4 InvViewProj;
        vec4 CameraPos;
    };

    struct Settings {
        u32 MaxProbes{32768};
        u32 ProbeTexelSize{8};
        u32 ProbesPerAtlasRow{128};
        u32 ProbeGridSizes[3]{16, 8, 4};
        u32 ProbeGridLevels{static_cast<u32>(std::size(ProbeGridSizes))};
        u32 FloodFillStep{ProbeGridSizes[0]};
        u32 SHProbeBytes{9u * 16u};
        f32 MaxHistorySamples{64.0f};
        // Coarsest probe grid size; also the cell size used to key the
        // persistent per-probe SH history.
        u32 ProbeHistoryGridSize{ProbeGridSizes[0]};
        u32 ProbeHistoryMaxSamples{128};

        uvec2 AtlasExtent() const;
        u64 ProbesBufferSize() const;
        u64 SHBufferSize() const;
    } mSettings;

    ResourceHandle mGDepthHandle;
    ResourceHandle mGNormalHandle;
    ResourceHandle mGMotionHandle;
    ResourceHandle mRayAtlasHandle;
    BufferHandle mSHBufferHandle;
    BufferHandle mFilteredSHBufferHandle;
    ResourceHandle mGatherRadianceHandle;
    ResourceHandle mTemporalRadianceHandle;

    ResourceHandle mProbeIndirectionHandle;
    ResourceHandle mProbeIndirectionDensifiedHandle;
    ResourceHandle mProbeErrorMaskHandle;
    BufferHandle mProbesBufferHandle;
    BufferHandle mAccumSHBufferHandle;
    BufferHandle mNEEShBufferHandle;

    // Per-frame world-space emissive triangle list for NEE (header + array).
    std::vector<std::shared_ptr<StorageBufferImpl>> mEmissiveBuffers;

    // Persistent per-cell SH history for the coarsest probe level.
    std::shared_ptr<StorageBufferImpl> mProbeHistorySH;
    std::shared_ptr<StorageBufferImpl> mProbeHistoryMeta;
    u32 mProbeHistoryCells{0};
    u32 mProbeHistoryCellsX{0};

    RayTracing mRayTracing;

    struct HistoryState {
        std::shared_ptr<Image> Images[2];
        std::shared_ptr<Texture> Textures[2];
        std::shared_ptr<Image> CountImages[2];
        std::shared_ptr<Texture> CountTextures[2];
        std::shared_ptr<Image> NormalImages[2];
        std::shared_ptr<Texture> NormalTextures[2];
        u32 Parity{0};
        b8 Valid{false};
    };

    uvec2 mGridJitter{0};
    vec2 mDirectionJitter{0.0f};
    u32 mFrameCounter{0};
    vec4 mCurrCameraPos{0.0f};
    vec4 mPrevCameraPos{0.0f};
    b8 mHasPrevCameraPos{false};
    vec3 mPrevCameraForward{0.0f};
    b8 mHasPrevCameraForward{false};
    b8 mResetProbeHistory{true};

    std::shared_ptr<ComputePipeline> mPlaceProbesPipeline;
    std::shared_ptr<DescriptorSet> mPlaceProbesDescriptorSet;

    std::shared_ptr<ComputePipeline> mFloodFillPipeline;
    std::shared_ptr<DescriptorSet> mFloodFillDescriptorSet;

    std::shared_ptr<ComputePipeline> mRayTracePipeline;
    std::shared_ptr<DescriptorSet> mRayTraceDescriptorSet;

    std::shared_ptr<ComputePipeline> mProjectToSHPipeline;
    std::shared_ptr<DescriptorSet> mProjectToSHDescriptorSet;

    std::shared_ptr<ComputePipeline> mAccumulateProbeSHPipeline;
    std::shared_ptr<DescriptorSet> mAccumulateProbeSHDescriptorSet;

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

    std::vector<u64> mBoundTlasGeneration;
    std::vector<u64> mBoundRtInstanceGeneration;
    LightManager *mLightManager{nullptr};
    std::vector<u64> mBoundLightGeneration;
    std::vector<u64> mBoundMaterialBufferGeneration;

    // TODO: GPU only storage buffer class
    std::vector<std::shared_ptr<StorageBufferImpl>> mProbesBuffers;
};
} // namespace SnowEngine