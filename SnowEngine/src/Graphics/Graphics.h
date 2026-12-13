#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/IEvent.hpp"
#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/GlobalIllumination.h"
#include "Graphics/GpuCulling.h"
#include "Graphics/GpuScene.h"
#include "Graphics/LightManager.h"
#include "Graphics/Lights.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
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

struct SkySettings {
    mat4 InverseViewProjection;
    vec3 SunPosition{0.0f, 1.0f, 0.2f};
    f32 Time{0.0f};
    f32 SunIntensity{1.0f};
};

enum class CompositeDebugView : i32 {
    Final = 0,
    Motion = 1,
    Albedo = 2,
    Normal = 3,
    MetallicRoughnessAo = 4,
    Emissive = 5,
    Indirect = 6,
};

struct CompositeSettings {
    f32 BloomIntensity{1.0f};
    f32 Exposure{1.0f};
    i32 DebugView{0};
    f32 MotionScale{20.0f};
    f32 CameraNear{0.1f};
    f32 CameraFar{1000.0f};
    vec2 _padding{0.0f, 0.0f};
    ivec3 ShowAOMetalnessRoughness{1, 1, 1};
};

/**
 * @brief Statistics for GPU-driven rendering.
 *
 * Tracks total vs actually drawn vertices, instances, and meshlets
 * across different render passes (main view, prepass, shadow cascades).
 */
struct RenderStats {
    struct PassStats {
        u32 TotalVertices{0};
        u32 DrawnVertices{0};
        u32 TotalInstances{0};
        u32 DrawnInstances{0};
        u32 TotalMeshlets{0};
        u32 DrawnMeshlets{0};
        u32 DrawCalls{0};
        f32 CullingTimeMs{0.0f};
        /** False until a completed GPU submission provided counters for this
         *  pass, or when the pass is currently disabled. */
        bool Valid{false};
        bool IsValid() const { return Valid; }
    };

    PassStats MainView;
    PassStats Prepass;
    PassStats Shadows;

    /** Total across all passes for the frame. */
    u32 TotalVerticesDrawn{0};
    u32 TotalInstancesDrawn{0};
    u32 TotalMeshletsDrawn{0};

    /** Cumulative time spent culling across all view slots. */
    f32 TotalCullingTimeMs{0.0f};
};

class SceneResizedEvent : public IAnonymousEvent<uvec2> {};

class Graphics : public ILayer {
public:
    Graphics(SceneResizedEvent *framebufferResizedEvent);

    uvec2 GetFramebufferSize() const { return mFramebufferSize; }
    std::shared_ptr<Image> GetOutputImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mCompositeHandle, frameIndex);
    }

    void SetCamera(const std::shared_ptr<ICamera> &camera) { mCamera = camera; }
    const SkySettings &GetSkySettings() const { return mSkySettings; }
    void SetSkySettings(const SkySettings &skySettings);
    BloomSettings GetBloomSettings() const {
        return mBloomPass.GetBloomSettings();
    }
    void SetBloomSettings(const BloomSettings &bloomSettings) {
        mBloomPass.SetBloomSettings(bloomSettings);
    }
    CompositeSettings GetCompositeSettings() const {
        return mCompositeSettings;
    }
    void SetCompositeSettings(const CompositeSettings &compositeSettings) {
        mCompositeSettings = compositeSettings;
    }

    std::shared_ptr<Image> GetFinalCompositeImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mCompositeHandle, frameIndex);
    }
    std::shared_ptr<Image> GetMotionImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mGMotionHandle, frameIndex);
    }

    ShadowMapping *GetShadowMapping() { return &mShadowMapping; }
    LightManager &GetLightManager() { return mLightManager; }

    /** Get rendering statistics (vertices/instances vs drawn counts). */
    const RenderStats &GetRenderStats() const { return mRenderStats; }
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
    void SetGpuCullingEnabled(b8 enabled) { mUseGpuCulling = enabled; }

    /** Toggles HZB occlusion culling for the main view (requires GPU
     *  culling). Shadow cascades stay frustum-culled. */
    b8 IsOcclusionCullingEnabled() const { return mUseOcclusionCulling; }
    void SetOcclusionCullingEnabled(b8 enabled) {
        mUseOcclusionCulling = enabled;
    }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(f32 dt) override;
    virtual void OnRender(f32 dt) override;

private:
    struct VertexCameraData {
        mat4 ViewProj;
        mat4 PrevViewProj;
    };

    struct FragmentCameraData {
        mat4 View;
        mat4 InverseViewProjection;
        vec3 Position;
    };

    void OnResize(uvec2 newSize);
    void RebuildRenderGraph();

    void OnSceneChanged(const Application *app,
                        const std::shared_ptr<Scene> &scene);

    SceneResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId;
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
    std::unordered_map<u32, mat4> mPrevModelMatrices;

    GlobalIllumination mGI;

    std::vector<std::unique_ptr<UniformBuffer<VertexCameraData>>>
        mCameraUniformBuffers;
    std::vector<std::unique_ptr<UniformBuffer<FragmentCameraData>>>
        mCameraFragUniformBuffers;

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
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;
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

    std::shared_ptr<Scene> mScene;
};
} // namespace SnowEngine