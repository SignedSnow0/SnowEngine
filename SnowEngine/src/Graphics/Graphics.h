#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/GlobalIllumination.h"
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
    GDepth = 4,
    SceneColor = 5,
    SceneDepth = 6,
    Bloom = 7,
    Indirect = 8,
};

struct CompositeSettings {
    f32 BloomIntensity{1.0f};
    f32 Exposure{1.0f};
    i32 DebugView{0}; // See CompositeDebugView
    f32 MotionScale{20.0f};
    f32 CameraNear{0.1f};
    f32 CameraFar{1000.0f};
};

struct LightCounts {
    u32 NumDirectionalLights{0};
    u32 NumPointLights{0};
    u32 NumSpotLights{0};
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

    AmbientLight GetAmbientLightSettings() const { return mAmbientLight; }
    void SetAmbientLightSettings(const AmbientLight &ambientLight);
    ShadowMapping *GetShadowMapping() { return &mShadowMapping; }
    LightManager &GetLightManager() { return mLightManager; }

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
        vec3 Position;
    };

    void OnResize(uvec2 newSize);
    void RebuildRenderGraph();

    void OnSceneChanged(const Application *app,
                        const std::shared_ptr<Scene> &scene);

    SceneResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId;
    uvec2 mFramebufferSize;

    RenderGraph::RenderGraph mRenderGraph;
    RenderGraph::ResourceID mSceneColorHandle{0};
    RenderGraph::ResourceID mSceneDepthHandle{0};
    RenderGraph::ResourceID mShadowMapHandle{0};
    RenderGraph::ResourceID mBloomHandle{0};
    RenderGraph::ResourceID mCompositeHandle{0};

    RenderGraph::ResourceID mGColorHandle{0};
    RenderGraph::ResourceID mGNormalHandle{0};
    RenderGraph::ResourceID mGMotionHandle{0};
    RenderGraph::ResourceID mGDepthHandle{0};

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

    LightManager mLightManager;
    std::shared_ptr<ICamera> mCamera{nullptr};
    AmbientLight mAmbientLight;
    SkySettings mSkySettings;
    DirectionalLightComponent *mSkyDirectionalLight{nullptr};

    std::unique_ptr<UniformBuffer<AmbientLight>> mAmbientLightUniformBuffer;
    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;
    std::vector<std::shared_ptr<Texture>> mSceneTextures;

    BloomPass mBloomPass;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;
    std::vector<std::shared_ptr<Texture>> mGatherRadianceTextures;
    std::vector<std::shared_ptr<Texture>> mMotionTextures;
    std::vector<std::shared_ptr<Texture>> mGColorTextures;
    std::vector<std::shared_ptr<Texture>> mGNormalTextures;
    std::vector<std::shared_ptr<Texture>> mGDepthTextures;
    std::vector<std::shared_ptr<Texture>> mSceneDepthTextures;

    CompositeSettings mCompositeSettings;
    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;

    std::shared_ptr<Scene> mScene;
};
} // namespace SnowEngine