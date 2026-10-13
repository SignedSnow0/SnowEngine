#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/LightManager.h"
#include "Graphics/Lights.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Postprocessing.h"
#include "Graphics/ProbePlacer.h"
#include "Graphics/RayTracing.h"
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

struct CompositeSettings {
    f32 BloomIntensity{1.0f};
    f32 Exposure{1.0f};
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
    };

    struct FragmentCameraData {
        mat4 View;
        vec3 Position;
    };

    struct RayTraceCameraData {
        mat4 ViewProj;
        mat4 InvViewProj;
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
    RenderGraph::ResourceID mGDepthHandle{0};

    RenderGraph::ResourceID mProbeDepthHandle{0};
    RenderGraph::ResourceID mProbeNormalsHandle{0};
    RenderGraph::ResourceID mRayAtlasHandle{0};

    std::shared_ptr<Image> GetRayAtlasImage(u32 frameIndex) const {
        return mRenderGraph.GetTexture(mRayAtlasHandle, frameIndex);
    }

    ProbePlacer mProbePlacer;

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

    RayTracing mRayTracing;

    std::shared_ptr<ComputePipeline> mRayTracePipeline;
    std::shared_ptr<DescriptorSet> mRayTraceDescriptorSet;
    std::vector<std::unique_ptr<UniformBuffer<RayTraceCameraData>>>
        mRayTraceCameraBuffers;
    std::vector<std::shared_ptr<Texture>> mRayProbeDepthTextures;
    std::vector<std::shared_ptr<Texture>> mRayProbeNormalTextures;

    CompositeSettings mCompositeSettings;
    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;

    std::shared_ptr<Scene> mScene;
};
} // namespace SnowEngine