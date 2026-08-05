#include "Graphics.h"

#include "Core/Application.h"

namespace SnowEngine {
Graphics::Graphics(VkRenderPass *renderPass,
                   const std::vector<VkFramebuffer *> &framebuffers,
                   FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void Graphics::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));
}

void Graphics::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);

    delete mRenderPass;
}

void Graphics::OnUpdate(float dt) {}

void Graphics::OnRender() {
    VkCommandBuffer *commandBuffer = Application::Get()->CommandBuffer();

    commandBuffer->BeginRenderPass(
        mRenderPass, mFramebuffers[commandBuffer->CurrentCommandBufferIndex()],
        {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0}});

    commandBuffer->EndRenderPass();
}

void Graphics::OnResize(std::vector<VkFramebuffer *> framebuffers) {
    mFramebuffers = framebuffers;
}
} // namespace SnowEngine