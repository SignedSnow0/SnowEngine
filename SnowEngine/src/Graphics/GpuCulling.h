#pragma once

#include <array>
#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/GpuScene.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class CommandBuffer;
class ComputePipeline;
class DescriptorSet;
class Texture;

/**
 * @brief Camera data for the GPU cull dispatch.
 *
 * Layout must match the GpuCullCamera uniform block in gpuCull.comp
 * (std140: three mat4 at 0, planes at 192, HZB size at 288, counters at 304,
 * padded to 320).
 */
struct alignas(16) GpuCullCameraData {
    mat4 ViewProj;
    mat4 View;
    mat4 Proj;
    std::array<vec4, 6> FrustumPlanes;
    /** x,y = HZB mip 0 extent; z,w = reciprocal extent. */
    vec4 HzbSize{0.0f, 0.0f, 0.0f, 0.0f};
    u32 EntityCount{0};
    u32 HzbMipCount{0};
    u32 EnableOcclusion{0};
    u32 FlagsMask{0}; ///< 0 = accept all; non-zero requires (Flags & FlagsMask) != 0.
};
static_assert(sizeof(GpuCullCameraData) == 320,
              "GpuCullCameraData layout must match gpuCull.comp");

/**
 * @brief Exact per-view counters produced by the GPU.
 *
 * Instances come from gpuCull.comp; meshlets and vertices are accumulated by
 * meshletCuller.task for every meshlet that survives its frustum test, so the
 * values describe work actually submitted rather than an estimate.
 */
struct GpuViewStats {
    u32 Instances{0};
    u32 Meshlets{0};
    u32 Vertices{0};
};

/**
 * @brief GPU draw-list generation: culls the GPU scene against a camera and
 *        writes compacted indirect mesh-task commands.
 *
 * Every cull target (main view, depth prepass, each shadow cascade) owns an
 * independent @c view slot. A view keeps one output set per frame-in-flight,
 * so several dispatches can be recorded into the same command buffer without
 * aliasing each other's descriptor set or buffers.
 *
 * The scene entity buffer is uploaded once per frame by the caller; culling
 * only reads it.
 */
class GpuCulling {
public:
    /** Must match local_size_x in gpuCull.comp. */
    static constexpr u32 kGroupSize = 64;

    /** View slot assignments. 0 is opaque main view, 1 is two-sided/mask
     *  main view, 2 is depth prepass, 3..6 are opaque shadow cascades, and
     *  7..10 are alpha-mask shadow cascades. */
    static constexpr u32 kMainView = 0;
    static constexpr u32 kMainTwoSidedMaskView = 1;
    static constexpr u32 kPrepassView = 2;
    static constexpr u32 kFirstCascadeView = 3;
    static constexpr u32 kFirstCascadeAlphaMaskView = 7;

    /** Elements of the per-view draw count buffer. Element 0 is consumed by
     *  DrawMeshTasksIndirectCount; the task shader accumulates the others. */
    static constexpr u32 kStatsElementInstances = 0;
    static constexpr u32 kStatsElementMeshlets = 1;
    static constexpr u32 kStatsElementVertices = 2;
    static constexpr u32 kStatsElementCount = 4;

    /**
     * @brief Creates the per-image culling resources.
     *
     * @param imageCount The number of images in flight.
     */
    void Initialize(u32 imageCount);

    /**
     * @brief Re-creates per-image resources after the swapchain image count
     *        changes (window resize with a different surface format).
     */
    void Resize(u32 imageCount);

    /**
     * @brief Records the cull dispatch that fills a view's compacted draw
     *        buffers, including the indirect-readiness barrier.
     *
     * The caller must have uploaded @p gpuScene for @p frameIndex already.
     * Pass @p hzb only for the main view; other views bind a 1x1 dummy HZB so
     * the shared descriptor layout stays valid while occlusion is skipped.
     */
    void Record(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 viewIndex, u32 frameIndex, const mat4 &viewProj,
                const mat4 &view, const mat4 &proj,
                const std::array<vec4, 6> &frustumPlanes, GpuScene &gpuScene,
                u32 entityCount, Texture *hzb, uvec2 hzbExtent, u32 hzbMipCount,
                b8 occlusion, u32 flagsMask = 0u);

    /**
     * @brief Gets a view's culled draw instance buffer.
     *
     * @param viewIndex The view slot index.
     * @param frameIndex The frame-in-flight index.
     * @return StorageBuffer<MeshDrawInstance>* The draw instance buffer.
     */
    StorageBuffer<MeshDrawInstance> *GetDrawInstances(u32 viewIndex,
                                                      u32 frameIndex) const;
    /**
     * @brief Gets a view's indirect mesh task command buffer.
     *
     * @param viewIndex The view slot index.
     * @param frameIndex The frame-in-flight index.
     * @return IndirectBuffer<MeshTasksIndirectCommand>* The indirect buffer.
     */
    IndirectBuffer<MeshTasksIndirectCommand> *GetIndirect(u32 viewIndex,
                                                          u32 frameIndex) const;
    /**
     * @brief Gets a view's draw count buffer.
     *
     * @param viewIndex The view slot index.
     * @param frameIndex The frame-in-flight index.
     * @return IndirectBuffer<u32>* The draw count buffer.
     */
    IndirectBuffer<u32> *GetDrawCount(u32 viewIndex, u32 frameIndex) const;

    /**
     * @brief Reads the counters written by the last completed submission that
     *        used @p frameIndex.
     *
     * The swapchain image slot must have been re-acquired before calling this;
     * at that point the submission that last used the slot has completed, so
     * the host-visible counters are safe to read without a device wait.
     *
     * @return false when the view has no unread counters for that slot.
     */
    bool ConsumeViewStats(u32 viewIndex, u32 frameIndex, GpuViewStats &out);

    /** Drops unread counters for one view/image slot. */
    void DiscardViewStats(u32 viewIndex, u32 frameIndex);

    /** Drops unread counters for one view across all image slots. */
    void ResetViewStats(u32 viewIndex);

    /** Drops unread counters for every view and image slot. */
    void ResetStats();

    /**
     * @brief Stats buffer bound to the task shader when the CPU draw-list path
     *        is active.
     *
     * meshletCuller.task statically writes its counters, so a valid storage
     * buffer must be bound even when no GPU culling runs. The contents are
     * never read.
     */
    IndirectBuffer<u32> *GetFallbackStats(u32 frameIndex) const;

private:
    struct View {
        std::vector<std::shared_ptr<StorageBuffer<MeshDrawInstance>>>
            drawInstances;
        std::vector<std::unique_ptr<IndirectBuffer<MeshTasksIndirectCommand>>>
            drawCommands;
        std::vector<std::unique_ptr<IndirectBuffer<u32>>> drawCounts;
        std::vector<std::unique_ptr<UniformBuffer<GpuCullCameraData>>>
            cameraBuffers;
        std::shared_ptr<DescriptorSet> descriptorSet;
        /** Per image slot: counters written and not read back yet. */
        std::vector<b8> statsPending;
    };

    View &EnsureView(u32 viewIndex);
    void EnsureCapacity(View &view, u32 frameIndex, u32 maxDrawCount);

    std::shared_ptr<ComputePipeline> mPipeline;

    std::vector<View> mViews;
    u32 mImageCount{0};

    /** Per-image zeroed stats buffers for the CPU draw-list fallback. */
    std::vector<std::unique_ptr<IndirectBuffer<u32>>> mFallbackStats;

    /** 1x1 max-depth image bound when occlusion is off, so the descriptor set
     *  always references a valid combined image sampler. */
    std::shared_ptr<class Image> mDummyHzbImage;
    std::shared_ptr<Texture> mDummyHzbTexture;
};
} // namespace SnowEngine
