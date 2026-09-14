#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "Core/ICamera.h"
#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/Lights.h"
#include "Graphics/Postprocessing.h"
#include "Graphics/RenderGraph.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/ShadowMapping.h"

namespace SnowEngine {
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

struct DirectionalLightComponent;
struct PointLightComponent;
struct SpotLightComponent;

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

    DirectionalLightComponent AddDirectionalLight();
    PointLightComponent AddPointLight();
    SpotLightComponent AddSpotLight();
    void RemoveDirectionalLight(DirectionalLightComponent &lightComponent);
    void RemovePointLight(PointLightComponent &lightComponent);
    void RemoveSpotLight(SpotLightComponent &lightComponent);
    AmbientLight GetAmbientLightSettings() const { return mAmbientLight; }
    void SetAmbientLightSettings(const AmbientLight &ambientLight);
    ShadowMapping *GetShadowMapping() { return &mShadowMapping; }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(f32 dt) override;
    virtual void OnRender(f32 dt) override;

private:
    struct CameraVert {
        mat4 ViewProj;
    };

    struct CameraFrag {
        mat4 View;
        vec3 Position;
    };

    void OnResize(uvec2 newSize);
    void RebuildRenderGraph();

    SceneResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId;

    uvec2 mFramebufferSize;

    RenderGraph::ResourceID mSceneColorHandle{0};
    RenderGraph::ResourceID mSceneDepthHandle{0};
    RenderGraph::ResourceID mShadowMapHandle{0};
    RenderGraph::ResourceID mBloomHandle{0};
    RenderGraph::ResourceID mCompositeHandle{0};

    std::shared_ptr<DescriptorSet> mGlobalDescriptorSet{nullptr};
    std::vector<std::unique_ptr<UniformBuffer<CameraVert>>>
        mCameraUniformBuffers;
    std::vector<std::unique_ptr<UniformBuffer<CameraFrag>>>
        mCameraFragUniformBuffers;
    std::shared_ptr<ICamera> mCamera{nullptr};

    AmbientLight mAmbientLight;
    std::unique_ptr<UniformBuffer<AmbientLight>> mAmbientLightUniformBuffer;

    std::unique_ptr<StorageBuffer<DirectionalLight>>
        mDirectionalLightStorageBuffer;
    std::unique_ptr<StorageBuffer<PointLight>> mPointLightStorageBuffer;
    std::unique_ptr<StorageBuffer<SpotLight>> mSpotLightStorageBuffer;

    SkySettings mSkySettings;
    DirectionalLightComponent *mSkyDirectionalLight;

    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;

    std::vector<std::shared_ptr<Texture>> mSceneTextures;
    std::vector<std::shared_ptr<Texture>> mShadowMapTextures;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;

    ShadowMapping mShadowMapping;
    std::vector<std::unique_ptr<UniformBuffer<CascadeData>>>
        mCascadeDataUniformBuffers;

    BloomPass mBloomPass;

    CompositeSettings mCompositeSettings;
    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;

    RenderGraph::RenderGraph mRenderGraph;
};
} // namespace SnowEngine