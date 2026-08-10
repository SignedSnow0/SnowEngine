#pragma once

#include <vector>

#include "Core/ILayer.h"
#include "RHI/VkGraphicsPipeline.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
class Graphics : public ILayer {
public:
    Graphics(const std::shared_ptr<VkRenderPass> &renderPass,
             const std::vector<std::shared_ptr<VkShader>> &shaders,
             const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers,
             FramebufferResizedEvent *framebufferResizedEvent);

    const std::shared_ptr<VkRenderPass> &RenderPass() const {
        return mRenderPass;
    }
    const std::shared_ptr<VkGraphicsPipeline> &Pipeline() const {
        return mPipeline;
    }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    struct Camera {
        glm::mat4 view;
        glm::mat4 projection;
    } mCameraData;

    void
    OnResize(const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers);

    std::shared_ptr<VkRenderPass> mRenderPass;
    std::vector<std::shared_ptr<VkFramebuffer>> mFramebuffers;
    FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mSubscriptionId;

    std::shared_ptr<VkGraphicsPipeline> mPipeline;
    std::unique_ptr<VkDescriptorSet> mGlobalDescriptorSet;
    std::unique_ptr<VkUniformBuffer<Camera>> mCameraUniformBuffer;
};
} // namespace SnowEngine