#include "VkFramebuffer.h"

#include "RHI/VkImage.h"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
VkFramebuffer::VkFramebuffer(std::shared_ptr<VkCore> core,
                             std::shared_ptr<VkRenderPass> renderPass,
                             std::shared_ptr<VkImage> image,
                             std::shared_ptr<VkImage> depthImage)
    : mCore(core), mRenderPass(renderPass), mImage(image),
      mDepthImage(depthImage), mExtent(mImage->GetExtent()) {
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

void VkFramebuffer::Resize(std::shared_ptr<VkImage> image,
                           std::shared_ptr<VkImage> depthImage) {
    mImage = image;
    mDepthImage = depthImage;
    mExtent = mImage->GetExtent();

    vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
    CreateFramebuffer();
}
} // namespace SnowEngine::Vulkan