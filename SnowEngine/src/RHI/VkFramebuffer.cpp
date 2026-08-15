#include "VkFramebuffer.h"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
VkFramebuffer::VkFramebuffer(std::shared_ptr<VkCore> core,
                             std::shared_ptr<VkRenderPass> renderPass,
                             std::unique_ptr<VkImage> image,
                             std::unique_ptr<VkImage> depthImage)
    : mCore(core), mImage(std::move(image)), mRenderPass(renderPass),
      mExtent(mImage->GetExtent()), mDepthImage(std::move(depthImage)) {
    CreateFramebuffer();
}

VkFramebuffer::~VkFramebuffer() {
    vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
}

void VkFramebuffer::CreateFramebuffer() {
    std::vector<::VkImageView> attachments = {mImage->GetImageView()};
    if (mDepthImage) {
        attachments.push_back(mDepthImage->GetImageView());
    }

    VkFramebufferCreateInfo framebufferInfo{};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = mRenderPass->GetRenderPass();
    framebufferInfo.attachmentCount = attachments.size();
    framebufferInfo.pAttachments = attachments.data();
    framebufferInfo.width = mExtent.width;
    framebufferInfo.height = mExtent.height;
    framebufferInfo.layers = 1;

    VK_CHECK(vkCreateFramebuffer(mCore->GetDevice(), &framebufferInfo, nullptr,
                                 &mFramebuffer));
}

void VkFramebuffer::Resize(std::unique_ptr<VkImage> image,
                           std::unique_ptr<VkImage> depthImage) {
    mImage = std::move(image);
    mDepthImage = std::move(depthImage);
    mExtent = mImage->GetExtent();

    vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
    CreateFramebuffer();
}
} // namespace SnowEngine::Vulkan