#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/Lights.h"
#include "Graphics/Postprocessing.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
struct Camera {
    mat4 View;
    mat4 Projection;
};

struct SkySettings {
    mat4 InverseViewProjection;
    vec3 SunDirection{-1.0f, 0.5f, 1.0f};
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

    uvec2 GetFramebufferSize() const { return mFramebuffers[0]->GetExtent(); }
    const std::shared_ptr<RenderPass> &GetRenderPass() const {
        return mRenderPass;
    }
    std::shared_ptr<Image> GetOutputImage(u32 frameIndex) const {
        return mCompositeImages[frameIndex];
    }
    const Camera &GetCameraData() const { return mCameraData; }
    void SetCameraData(const Camera &cameraData) { mCameraData = cameraData; }
    const SkySettings &GetSkySettings() const { return mSkySettings; }
    void SetSkySettings(const SkySettings &skySettings) {
        mSkySettings = skySettings;
    }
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
        return mCompositeImages[frameIndex];
    }

    DirectionalLightComponent AddDirectionalLight();
    PointLightComponent AddPointLight();
    SpotLightComponent AddSpotLight();
    void RemoveDirectionalLight(DirectionalLightComponent &lightComponent);
    void RemovePointLight(PointLightComponent &lightComponent);
    void RemoveSpotLight(SpotLightComponent &lightComponent);

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(f32 dt) override;
    virtual void OnRender() override;

private:
    void OnResize(uvec2 newSize);

    std::shared_ptr<RenderPass> mRenderPass;
    std::vector<std::shared_ptr<Framebuffer>> mFramebuffers;

    SceneResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId;

    std::shared_ptr<DescriptorSet> mGlobalDescriptorSet{nullptr};
    std::unique_ptr<UniformBuffer<Camera>> mCameraUniformBuffer;
    std::unique_ptr<UniformBuffer<vec3>> mCameraFragUniformBuffer;
    std::unique_ptr<UniformBuffer<AmbientLight>> mAmbientLightUniformBuffer;

    std::unique_ptr<StorageBuffer<DirectionalLight>>
        mDirectionalLightStorageBuffer;
    std::unique_ptr<StorageBuffer<PointLight>> mPointLightStorageBuffer;
    std::unique_ptr<StorageBuffer<SpotLight>> mSpotLightStorageBuffer;

    SkySettings mSkySettings;

    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;

    std::vector<std::shared_ptr<Texture>> mSceneTextures;

    BloomPass mBloomPass;
    std::vector<std::shared_ptr<Texture>> mBloomTextures;

    CompositeSettings mCompositeSettings;
    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;
    std::vector<std::shared_ptr<Image>> mCompositeImages;

    Camera mCameraData;
};
} // namespace SnowEngine