#include "RHI/VkImage.h"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
VkFramebuffer::VkFramebuffer(std::shared_ptr<VkCore> core,
                             std::shared_ptr<VkRenderPass> renderPass,
                             std::shared_ptr<VkImage> image,
                             std::shared_ptr<VkImage> depthImage,
                             std::optional<u32> layerIndex)
    : mCore(core), mRenderPass(renderPass), mImage(image),
      mDepthImage(depthImage), mLayerIndex(layerIndex) {

    if (mImage) {
        mExtent = mImage->GetExtent();
    } else if (mDepthImage) {
        mExtent = mDepthImage->GetExtent();
    } else {
        LOG_ERROR("VkFramebuffer created without any valid attachments!");
    }

    CreateFramebuffer();
}

VkFramebuffer::~VkFramebuffer() {
    if (mFramebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
    }
}

void VkFramebuffer::CreateFramebuffer() {
    std::vector<::VkImageView> attachments;

    if (mImage) {
        attachments.push_back(mImage->GetImageView());
    }

    if (mDepthImage) {
        if (mLayerIndex.has_value()) {
            attachments.push_back(
                mDepthImage->GetArrayImageView(mLayerIndex.value()));
        } else {
            attachments.push_back(mDepthImage->GetImageView());
        }
    }

    VkFramebufferCreateInfo framebufferInfo{};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = mRenderPass->GetRenderPass();
    framebufferInfo.attachmentCount = static_cast<u32>(attachments.size());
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

    if (mImage) {
        mExtent = mImage->GetExtent();
    } else if (mDepthImage) {
        mExtent = mDepthImage->GetExtent();
    }

    if (mFramebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
    }

    CreateFramebuffer();
}

} // namespace SnowEngine::Vulkan