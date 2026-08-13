#pragma once

#include <vector>

#include "Core/ILayer.h"
#include "RHI/VkGraphicsPipeline.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"

#include <glfw/glfw3.h>

namespace SnowEngine {
struct Camera {
    glm::mat4 View;
    glm::mat4 Projection;
};

class Graphics : public ILayer {
public:
    Graphics(const std::shared_ptr<VkRenderPass> &renderPass,
             const std::vector<VkShader *> &shaders,
             const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers,
             FramebufferResizedEvent *framebufferResizedEvent);

    const std::shared_ptr<VkRenderPass> &RenderPass() const {
        return mRenderPass;
    }
    const std::shared_ptr<VkGraphicsPipeline> &Pipeline() const {
        return mPipeline;
    }
    const Camera &CameraData() const { return mCameraData; }
    void SetCameraData(const Camera &cameraData) { mCameraData = cameraData; }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    void
    OnResize(const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers);

    std::shared_ptr<VkRenderPass> mRenderPass;
    std::vector<std::shared_ptr<VkFramebuffer>> mFramebuffers;

    FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mResizedSubscriptionId;

    std::shared_ptr<VkGraphicsPipeline> mPipeline;
    std::unique_ptr<VkDescriptorSet> mGlobalDescriptorSet;
    std::unique_ptr<VkUniformBuffer<Camera>> mCameraUniformBuffer;

    struct SkySettings {
        glm::mat4 InverseViewProjection;
        glm::vec3 SunDirection;
        float Time;
    } mSkySettings;

    std::shared_ptr<VkGraphicsPipeline> mSkyPipeline;
    std::unique_ptr<VkDescriptorSet> mSkyDescriptorSet;
    std::unique_ptr<VkUniformBuffer<SkySettings>> mSkyUniformBuffer;

    Camera mCameraData;
};
} // namespace SnowEngine