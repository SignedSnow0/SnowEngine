#pragma once

#include <memory>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/IEvent.hpp"
#include "Core/ISystem.h"
#include "Core/Types.h"
#include "Graphics/AutoExposure.h"
#include "Graphics/GlobalIllumination.h"
#include "Graphics/GpuCulling.h"
#include "Graphics/GpuScene.h"
#include "Graphics/LightManager.h"
#include "Graphics/Lights.h"
#include "Graphics/Mesh.h"
#include "Graphics/Postprocessing.h"
#include "Graphics/RenderGraph.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"
#include "Graphics/ShadowMapping.h"

namespace SnowEngine {
struct DirectionalLightComponent;
class Application;
class ICamera;
class Scene;
class Texture;
class Image;
class DescriptorSet;
class Pipeline;
class ComputePipeline;

/**
 * @brief Debug visualization modes for the final composite pass.
 */
enum class CompositeDebugView : i32 {
    Final = 0,               ///< Final shaded image.
    Motion = 1,              ///< Motion vectors.
    Albedo = 2,              ///< Base color buffer.
    Normal = 3,              ///< World-space normals.
    MetallicRoughnessAo = 4, ///< Metallic/roughness/AO buffer.
    Emissive = 5,            ///< Emissive buffer.
    Indirect = 6,            ///< Indirect (global illumination) radiance.
};

/**
 * @brief Parameters of the final composite pass.
 */
struct CompositeSettings {
    f32 BloomIntensity{1.0f};   ///< Bloom contribution multiplier.
    f32 Exposure{1.0f};         ///< Exposure multiplier (manual mode).
    i32 DebugView{0};           ///< Active CompositeDebugView value.
    f32 MotionScale{20.0f};     ///< Motion vector visualization scale.
    f32 CameraNear{0.1f};       ///< Camera near plane distance.
    f32 CameraFar{1000.0f};     ///< Camera far plane distance.
    u32 AutoExposureEnabled{1}; ///< Non-zero uses GPU auto-exposure buffer.
    f32 _padding{0.0f};         ///< Alignment padding.
    ivec3 ShowAOMetalnessRoughness{1, 1, 1}; ///< Channel enable flags.
};
static_assert(sizeof(CompositeSettings) == 44,
              "CompositeSettings layout must match composite.comp");

/**
 * @brief Statistics for GPU-driven rendering.
 *
 * Tracks total vs actually drawn vertices, instances, and meshlets
 * across different render passes (main view, prepass, shadow cascades).
 */
struct RenderStats {
    /**
     * @brief Statistics for a single render pass.
     */
    struct PassStats {
        u32 TotalVertices{0};    ///< Vertices in the pass's input.
        u32 DrawnVertices{0};    ///< Vertices actually drawn.
        u32 TotalInstances{0};   ///< Instances in the pass's input.
        u32 DrawnInstances{0};   ///< Instances actually drawn.
        u32 TotalMeshlets{0};    ///< Meshlets in the pass's input.
        u32 DrawnMeshlets{0};    ///< Meshlets actually drawn.
        u32 DrawCalls{0};        ///< Number of draw calls.
        f32 CullingTimeMs{0.0f}; ///< Time spent culling in milliseconds.
        /** False until a completed GPU submission provided counters for this
         *  pass, or when the pass is currently disabled. */
        bool Valid{false};
        /**
         * @brief Checks whether the pass statistics are valid.
         *
         * @return bool True if the statistics were populated.
         */
        bool IsValid() const { return Valid; }
    };

    PassStats MainView; ///< Statistics for the main view pass.
    PassStats Prepass;  ///< Statistics for the depth prepass.
    PassStats Shadows;  ///< Statistics for the shadow cascade passes.

    /** Total across all passes for the frame. */
    u32 TotalVerticesDrawn{0};  ///< Total vertices drawn.
    u32 TotalInstancesDrawn{0}; ///< Total instances drawn.
    u32 TotalMeshletsDrawn{0};  ///< Total meshlets drawn.

    /** Cumulative time spent culling across all view slots. */
    f32 TotalCullingTimeMs{0.0f}; ///< Total culling time in milliseconds.
};

/// Event fired when the render viewport is resized.
class SceneResizedEvent : public IAnonymousEvent<uvec2> {};

/**
 * @brief Result of a GPU ray-query viewport mouse pick.
 */
struct PickResult {
    b8 Hit{false};             ///< True when a visible mesh was intersected.
    u32 EntityId{0xFFFFFFFFu}; ///< ECS entity ID of the hit object.
    f32 Distance{0.0f};        ///< Euclidean distance from the camera to hit.
    vec3 WorldPosition{0.0f};  ///< World-space intersection point.
};

/**
 * @brief Rendering system that owns the render graph, GPU scene, culling,
 * shadows, global illumination, post-processing, and the final output image.
 */
class Graphics : public ISystem {
public:
    /**
     * @brief Constructs the rendering system.
     *
     * @param framebufferResizedEvent Event used to notify the viewport size
     * changes.
     */
    Graphics(SceneResizedEvent *framebufferResizedEvent);
    /** @brief Shuts down the graphics system and releases render resources. */
    ~Graphics() override;

    /**
     * @brief Gets the system name used for diagnostics.
     *
     * @return const char* The system name.
     */
    const char *GetName() const override { return "Graphics"; }

    /**
     * @brief Gets the current framebuffer size.
     *
     * @return uvec2 The framebuffer width and height in pixels.
     */
    uvec2 GetFramebufferSize() const { return mFramebufferSize; }
    /**
     * @brief Gets the composited output image for a frame.
     *
     * @param frameIndex The frame-in-flight index.
     * @return std::shared_ptr<Image> The output image.
     */
    std::shared_ptr<Image> GetOutputImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mCompositeHandle, frameIndex);
    }

    /**
     * @brief Sets the camera used for rendering.
     *
     * Resets previous-frame history when the camera instance changes.
     *
     * @param camera The new camera.
     */
    void SetCamera(const std::shared_ptr<ICamera> &camera) {
        if (mCamera != camera) {
            mCamera = camera;
            mHasPrevFrame = false;
            mGI.ResetHistory();
        }
    }
    /**
     * @brief Gets the sky rendering settings.
     *
     * @return const SkySettings& The sky settings.
     */
    const SkySettings &GetSkySettings() const { return mSkySettings; }
    /**
     * @brief Sets the sky rendering settings.
     *
     * @param skySettings The new sky settings.
     */
    void SetSkySettings(const SkySettings &skySettings);
    /**
     * @brief Gets the bloom settings.
     *
     * @return BloomSettings The bloom settings.
     */
    BloomSettings GetBloomSettings() const {
        return mBloomPass.GetBloomSettings();
    }
    /**
     * @brief Sets the bloom settings.
     *
     * @param bloomSettings The new bloom settings.
     */
    void SetBloomSettings(const BloomSettings &bloomSettings) {
        mBloomPass.SetBloomSettings(bloomSettings);
    }
    /**
     * @brief Gets the composite pass settings.
     *
     * @return CompositeSettings The composite settings.
     */
    CompositeSettings GetCompositeSettings() const {
        return mCompositeSettings;
    }
    /**
     * @brief Sets the composite pass settings.
     *
     * @param compositeSettings The new composite settings.
     */
    void SetCompositeSettings(const CompositeSettings &compositeSettings) {
        mCompositeSettings = compositeSettings;
    }

    /**
     * @brief Gets the auto-exposure settings.
     */
    const AutoExposureSettings &GetAutoExposureSettings() const {
        return mAutoExposure.GetSettings();
    }
    /**
     * @brief Sets the auto-exposure settings.
     */
    void SetAutoExposureSettings(const AutoExposureSettings &settings) {
        mAutoExposure.SetSettings(settings);
        mCompositeSettings.AutoExposureEnabled = settings.Enabled ? 1u : 0u;
    }

    /**
     * @brief Gets the final composite image for a frame.
     *
     * @param frameIndex The frame-in-flight index.
     * @return std::shared_ptr<Image> The composite image.
     */
    std::shared_ptr<Image> GetFinalCompositeImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mCompositeHandle, frameIndex);
    }
    /**
     * @brief Gets the motion vector image for a frame.
     *
     * @param frameIndex The frame-in-flight index.
     * @return std::shared_ptr<Image> The motion vector image.
     */
    std::shared_ptr<Image> GetMotionImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mGMotionHandle, frameIndex);
    }

    /**
     * @brief Gets the shadow mapping subsystem.
     *
     * @return ShadowMapping* The shadow mapping instance.
     */
    ShadowMapping *GetShadowMapping() { return &mShadowMapping; }
    /**
     * @brief Gets the light manager.
     *
     * @return LightManager& The light manager instance.
     */
    LightManager &GetLightManager() { return mLightManager; }

    /** Get rendering statistics (vertices/instances vs drawn counts). */
    const RenderStats &GetRenderStats() const { return mRenderStats; }
    /**
     * @brief Resets all accumulated rendering statistics.
     */
    void ResetRenderStats();

    /**
     * @brief Collects the exact counters of the last completed submission that
     *        used @p frameIndex.
     *
     * Must be called at the start of a frame, after the swapchain image slot
     * has been re-acquired (which guarantees the previous submission using it
     * has completed) and before this frame's cull dispatches zero the
     * counters. Statistics are therefore one use of the slot old, which is
     * invisible at normal frame rates.
     */
    void CollectRenderStats(u32 frameIndex);

    /** Toggles GPU draw-list generation; false falls back to the CPU
     *  draw-list path (useful for debugging culling results). */
    b8 IsGpuCullingEnabled() const { return mUseGpuCulling; }
    /**
     * @brief Enables or disables GPU draw-list generation.
     *
     * @param enabled True to use GPU culling.
     */
    void SetGpuCullingEnabled(b8 enabled) { mUseGpuCulling = enabled; }

    /** Toggles HZB occlusion culling for the main view (requires GPU
     *  culling). Shadow cascades stay frustum-culled. */
    b8 IsOcclusionCullingEnabled() const { return mUseOcclusionCulling; }
    /**
     * @brief Enables or disables HZB occlusion culling.
     *
     * @param enabled True to enable occlusion culling.
     */
    void SetOcclusionCullingEnabled(b8 enabled) {
        mUseOcclusionCulling = enabled;
    }

    /**
     * @brief Performs an on-demand GPU ray-query mouse pick against the active
     * scene's TLAS using normalized viewport coordinates in [0, 1]^2
     * ((0, 0) top-left, (1, 1) bottom-right).
     *
     * @param normalizedX Horizontal viewport coordinate in [0, 1].
     * @param normalizedY Vertical viewport coordinate in [0, 1].
     * @return PickResult Hit details, or a miss if no entity was intersected.
     */
    PickResult PickEntity(f32 normalizedX, f32 normalizedY);

    /**
     * @brief Called when the graphics system is attached to the application.
     */
    void OnAttach() override;
    /**
     * @brief Called when the graphics system is detached from the application.
     */
    void OnDetach() override;
    /**
     * @brief Rebuilds GPU resources for a new active scene.
     *
     * @param scene The new active scene.
     */
    void OnSceneChanged(const std::shared_ptr<Scene> &scene) override;
    /**
     * @brief Advances per-frame rendering state during the update phase.
     *
     * @param ctx The frame step context.
     */
    void OnUpdate(const StepContext &ctx) override;
    /**
     * @brief Extracts renderable data during the extract phase.
     *
     * @param ctx The frame step context.
     */
    void OnExtract(const StepContext &ctx) override;
    /**
     * @brief Records and submits the frame during the render phase.
     *
     * @param ctx The frame step context.
     */
    void OnRender(const StepContext &ctx) override;

private:
    struct VertexCameraData {
        mat4 ViewProj;
        mat4 PrevViewProj;
    };

    struct FragmentCameraData {
        mat4 View;
        mat4 InverseViewProjection;
        vec4 Position;
        vec4 ClusterParams; // x = near, y = far, z = sliceScale, w = sliceBias
    };

    struct ClusterCameraData {
        mat4 View;
        mat4 InvProj;
        vec4 NearFar; // x = near, y = far
    };

    struct alignas(16) GpuPickResult {
        u32 Hit{0};
        u32 EntityId{0xFFFFFFFFu};
        f32 Distance{0.0f};
        u32 _pad0{0};
        vec4 WorldPosition{0.0f};
    };
    static_assert(sizeof(GpuPickResult) == 32,
                  "GpuPickResult layout must match mousePick.comp");

    static constexpr u32 kClusterX = 16;
    static constexpr u32 kClusterY = 9;
    static constexpr u32 kClusterZ = 24;
    static constexpr u32 kClusterCount = kClusterX * kClusterY * kClusterZ;
    static constexpr u32 kMaxLightsPerCluster = 64;

    void OnResize(uvec2 newSize);
    void EnsureFrameUniformBuffers(u32 imageCount);
    void RebuildRenderGraph();
    void AddDepthAndHzbPasses(uvec2 extent, u32 imageCount);
    void AddGBufferPass(uvec2 extent);
    void AddShadowAndLightingPasses(uvec2 extent);
    void AddTransparentPass(uvec2 extent);
    void AddPostprocessPasses(uvec2 extent);
    void BindGraphDescriptors(u32 imageCount, uvec2 extent);

    SceneResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId{0};
    uvec2 mFramebufferSize;

    RenderGraph mRenderGraph;
    ResourceHandle mSceneColorHandle;
    ResourceHandle mShadowMapHandle;
    ResourceHandle mBloomHandle;
    ResourceHandle mCompositeHandle;

    ResourceHandle mGColorHandle;
    ResourceHandle mGNormalHandle;
    ResourceHandle mGMotionHandle;
    ResourceHandle mGDepthHandle;
    ResourceHandle mGMetallicRoughnessAoHandle;
    ResourceHandle mGEmissiveHandle;

    // Depth prepass + HZB occlusion resources.
    ResourceHandle mPrepassDepthHandle;
    ResourceHandle mHzbHandle;
    uvec2 mHzbExtent{0, 0};
    u32 mHzbMipCount{1};
    Asset<Pipeline> mPrepassPipeline;
    std::shared_ptr<ComputePipeline> mHzbPipeline;
    std::shared_ptr<DescriptorSet> mPrepassDescriptorSet;
    std::vector<std::shared_ptr<DescriptorSet>> mHzbDescriptorSets;
    std::vector<std::shared_ptr<Texture>> mPrepassDepthTextures;
    std::vector<std::shared_ptr<Texture>> mHzbTextures;

    mat4 mPrevViewProj{1.0f};
    mat4 mCurrentViewProj{1.0f};
    b8 mHasPrevFrame{false};

    GlobalIllumination mGI;
    AutoExposure mAutoExposure;

    // Two-sided / alpha-cutout G-Pass pipeline (CullMode::None).
    Asset<Pipeline> mGPassTwoSidedPipeline;

    // Forward transparent pipeline (CullMode::None with per-material
    // double-sided check in shader, premultiplied alpha blending, depth test
    // GreaterEqual, depth write off).
    std::unique_ptr<Pipeline> mTransparentPipeline;
    std::shared_ptr<DescriptorSet> mTransparentDescriptorSet;
    std::vector<u64> mBoundTransparentLightGeneration;
    DrawBufferSet<MeshDrawInstance, MeshTasksIndirectCommand>
        mTransparentDrawBuffers;

    std::vector<std::unique_ptr<UniformBuffer<VertexCameraData>>>
        mCameraUniformBuffers;
    std::vector<std::unique_ptr<UniformBuffer<FragmentCameraData>>>
        mCameraFragUniformBuffers;
    std::vector<std::unique_ptr<UniformBuffer<ClusterCameraData>>>
        mClusterCameraBuffers;

    std::vector<std::unique_ptr<UniformBuffer<TaskCameraData>>>
        mTaskCameraBuffers;
    std::vector<std::unique_ptr<UniformBuffer<LightCounts>>>
        mLightCountsBuffers;

    ShadowMapping mShadowMapping;
    std::vector<std::shared_ptr<Texture>> mShadowMapTextures;
    std::vector<std::unique_ptr<UniformBuffer<CascadeData>>>
        mCascadeDataUniformBuffers;

    GpuScene mGpuScene;
    GpuCulling mGpuCulling;
    b8 mUseGpuCulling{true};
    b8 mUseOcclusionCulling{true};

    // Cached total counts computed from GPU scene before render
    u32 mTotalVertexCount{0};
    u32 mTotalInstanceCount{0};
    u32 mTotalMeshletCount{0};

    // Scene totals paired with the image slot whose counters describe them.
    std::vector<u32> mSlotTotalVertices;
    std::vector<u32> mSlotTotalInstances;
    std::vector<u32> mSlotTotalMeshlets;
    std::vector<b8> mSlotHasStats;

    RenderStats mRenderStats;

    LightManager mLightManager;
    std::shared_ptr<ICamera> mCamera{nullptr};
    SkySettings mSkySettings;
    DirectionalLightComponent *mSkyDirectionalLight{nullptr};

    std::shared_ptr<DescriptorSet> mLightingDescriptorSet;
    std::vector<u64> mBoundLightingLightGeneration;
    std::shared_ptr<ComputePipeline> mClusterCullPipeline;
    std::shared_ptr<DescriptorSet> mClusterCullDescriptorSet;
    std::vector<u64> mBoundClusterLightGeneration;
    BufferHandle mClusterCountsHandle;
    BufferHandle mClusterPointIndicesHandle;
    BufferHandle mClusterSpotIndicesHandle;
    std::vector<std::unique_ptr<UniformBuffer<SkySettings>>> mSkyUniformBuffers;
    std::vector<std::shared_ptr<Texture>> mSceneTextures;

    BloomPass mBloomPass;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;
    std::vector<std::shared_ptr<Texture>> mTemporalRadianceTextures;
    std::vector<std::shared_ptr<Texture>> mMotionTextures;
    std::vector<std::shared_ptr<Texture>> mGColorTextures;
    std::vector<std::shared_ptr<Texture>> mGNormalTextures;
    std::vector<std::shared_ptr<Texture>> mGDepthTextures;
    std::vector<std::shared_ptr<Texture>> mGMetallicRoughnessAoTextures;
    std::vector<std::shared_ptr<Texture>> mGEmissiveTextures;

    CompositeSettings mCompositeSettings;
    std::shared_ptr<ComputePipeline> mPbrPipeline;
    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;

    // On-demand GPU ray-query mouse picking resources (1x1x1 compute dispatch).
    std::shared_ptr<ComputePipeline> mPickPipeline;
    std::shared_ptr<DescriptorSet> mPickDescriptorSet;
    std::shared_ptr<CommandBuffer> mPickCommandBuffer;
    std::unique_ptr<StorageBuffer<GpuPickResult>> mPickResultBuffer;

    // Shared immutable samplers reused across resizes instead of creating new
    // VkSampler handles on every render graph rebuild.
    std::shared_ptr<ImageSampler> mDefaultSampler;
    std::shared_ptr<ImageSampler> mLinearClampSampler;
    std::shared_ptr<ImageSampler> mNearestClampSampler;
    std::shared_ptr<ImageSampler> mShadowSampler;
};
} // namespace SnowEngine