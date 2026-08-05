#pragma once

#include <vector>

#include "Core/ILayer.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
class Graphics : public ILayer {
public:
    Graphics(VkRenderPass *renderPass,
             const std::vector<VkFramebuffer *> &framebuffers,
             FramebufferResizedEvent *framebufferResizedEvent);

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnRender() override;

private:
    void OnResize(std::vector<VkFramebuffer *> framebuffers);

    VkRenderPass *mRenderPass;
    std::vector<VkFramebuffer *> mFramebuffers;
    FramebufferResizedEvent *mFramebufferResizedEvent;
    uint32_t mSubscriptionId;
};
} // namespace SnowEngine