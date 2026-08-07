#pragma once

#include <vector>

#include "Core/ILayer.h"
#include "RHI/VkGraphicsPipeline.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
class Graphics : public ILayer {
public:
    Graphics(VkRenderPass *renderPass, std::vector<VkShader *> shaders,
             const std::vector<VkFramebuffer *> &framebuffers,
             FramebufferResizedEvent *framebufferResizedEvent);

    VkRenderPass *RenderPass() const { return mRenderPass; }
    VkGraphicsPipeline *Pipeline() const { return mPipeline; }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    struct Camera {
        glm::mat4 view;
        glm::mat4 projection;
    } mCameraData;

    void OnResize(std::vector<VkFramebuffer *> framebuffers);

    VkRenderPass *mRenderPass;
    std::vector<VkFramebuffer *> mFramebuffers;
    FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mSubscriptionId;

    VkGraphicsPipeline *mPipeline;
    VkDescriptorSet *mGlobalDescriptorSet;
    VkUniformBuffer<Camera> *mCameraUniformBuffer;
};
} // namespace SnowEngine