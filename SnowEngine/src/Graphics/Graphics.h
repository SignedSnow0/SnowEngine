#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "Core/ILayer.h"
#include "Graphics/Buffers.hpp"
#include "Graphics/DescriptorSet.h"
#include "Graphics/Framebuffer.h"
#include "Graphics/Pipeline.h"
#include "Graphics/RenderPass.h"
#include "Graphics/Surface.h"

namespace SnowEngine {
struct Camera {
    glm::mat4 View;
    glm::mat4 Projection;
};

struct SkySettings {
    glm::mat4 InverseViewProjection;
    glm::vec3 SunDirection{0.0f, 1.0f, 0.0f};
    float Time{0.0f};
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

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    void
    OnResize(const std::vector<std::shared_ptr<Framebuffer>> &framebuffers);

    std::shared_ptr<RenderPass> mRenderPass;
    std::vector<std::shared_ptr<Framebuffer>> mFramebuffers;

    FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mResizedSubscriptionId;

    std::shared_ptr<DescriptorSet> mGlobalDescriptorSet{nullptr};
    std::unique_ptr<UniformBuffer<Camera>> mCameraUniformBuffer;
    std::unique_ptr<UniformBuffer<glm::vec3>> mCameraFragUniformBuffer;

    SkySettings mSkySettings;

    std::shared_ptr<Pipeline> mSkyPipeline;
    std::shared_ptr<DescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<UniformBuffer<SkySettings>> mSkyUniformBuffer;

    Camera mCameraData;
};
} // namespace SnowEngine