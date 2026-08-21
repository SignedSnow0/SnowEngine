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

class Graphics : public ILayer {
public:
    Graphics(const std::shared_ptr<RenderPass> &renderPass,
             const std::vector<std::shared_ptr<Framebuffer>> &framebuffers,
             FramebufferResizedEvent *framebufferResizedEvent);

    const std::shared_ptr<RenderPass> &GetRenderPass() const {
        return mRenderPass;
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

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(f32 dt) override;
    virtual void OnRender() override;

private:
    void
    OnResize(const std::vector<std::shared_ptr<Framebuffer>> &framebuffers);

    std::shared_ptr<RenderPass> mRenderPass;
    std::vector<std::shared_ptr<Framebuffer>> mFramebuffers;

    FramebufferResizedEvent *mFramebufferResizedEvent;
    u32 mResizedSubscriptionId;

    std::shared_ptr<DescriptorSet> mGlobalDescriptorSet{nullptr};
    std::unique_ptr<UniformBuffer<Camera>> mCameraUniformBuffer;
    std::unique_ptr<UniformBuffer<glm::vec3>> mCameraFragUniformBuffer;

    SkySettings mSkySettings;

    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;

    std::shared_ptr<ComputePipeline> mPostProcessPipeline;
    std::vector<std::unique_ptr<Image>> mPostProcessImages;
    std::shared_ptr<DescriptorSet> mPostProcessDescriptorSet;
    std::vector<Texture *> mSceneTextures;
    b8 mEnablePostProcessing{true};

    Camera mCameraData;
};
} // namespace SnowEngine