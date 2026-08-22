#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "Core/ILayer.h"
#include "Core/Types.h"
#include "Graphics/Buffers.hpp"
#include "Graphics/DescriptorSet.h"
#include "Graphics/Framebuffer.h"
#include "Graphics/Pipeline.h"
#include "Graphics/RenderPass.h"
#include "Graphics/Surface.h"
#include "Graphics/Texture.h"

namespace SnowEngine {
struct Camera {
    mat4 View;
    mat4 Projection;
};

struct SkySettings {
    mat4 InverseViewProjection;
    vec3 SunDirection{0.0f, 1.0f, 0.0f};
    f32 Time{0.0f};
};

struct BloomSettings {
    f32 Treshold{1.0f};
    f32 Radius{0.005f};
    f32 Intensity{1.0f};
    f32 Exposure{1.0f};
};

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
    b8 GetEnablePostProcessing() const { return mEnablePostProcessing; }
    void SetEnablePostProcessing(b8 enablePostProcessing) {
        mEnablePostProcessing = enablePostProcessing;
    }

    BloomSettings GetBloomSettings() const { return mBloomSettings; }
    void SetBloomSettings(BloomSettings bloomSettings) {
        mBloomSettings = bloomSettings;
    }

    std::shared_ptr<Image> GetFinalCompositeImage(u32 frameIndex) const {
        return mCompositeImages[frameIndex];
    }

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
    std::unique_ptr<UniformBuffer<glm::vec3>> mCameraFragUniformBuffer;

    SkySettings mSkySettings;

    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;

    std::vector<Texture *> mSceneTextures;

    BloomSettings mBloomSettings;
    b8 mEnablePostProcessing{true};
    std::shared_ptr<ComputePipeline> mBloomDownsamplePipeline;
    std::shared_ptr<ComputePipeline> mBloomUpsamplePipeline;
    std::vector<Texture *> mBloomTextures;
    u32 mBloomMipLevels{10};

    std::vector<std::vector<std::shared_ptr<DescriptorSet>>>
        mBloomDownsampleDescriptorSets;
    std::vector<std::vector<std::shared_ptr<DescriptorSet>>>
        mBloomUpsampleDescriptorSets;

    std::shared_ptr<ComputePipeline> mCompositePipeline;
    std::shared_ptr<DescriptorSet> mCompositeDescriptorSet;
    std::vector<std::shared_ptr<Image>> mCompositeImages;

    Camera mCameraData;
};
} // namespace SnowEngine