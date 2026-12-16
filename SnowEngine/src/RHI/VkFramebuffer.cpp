#include "RHI/VkCore.h"
#include "RHI/VkFramebuffer.h"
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
        mExtent = {mImage->GetExtent().x, mImage->GetExtent().y};
    } else if (mDepthImage) {
        mExtent = {mDepthImage->GetExtent().x, mDepthImage->GetExtent().y};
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

    VkFramebufferCreateInfo framebufferInfo{
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = mRenderPass->GetRenderPass(),
        .attachmentCount = static_cast<u32>(attachments.size()),
        .pAttachments = attachments.data(),
        .width = mExtent.width,
        .height = mExtent.height,
        .layers = 1,
    };

    VK_CHECK(vkCreateFramebuffer(mCore->GetDevice(), &framebufferInfo, nullptr,
                                 &mFramebuffer));
}

void VkFramebuffer::Resize(std::shared_ptr<VkImage> image,
                           std::shared_ptr<VkImage> depthImage) {
    mImage = image;
    mDepthImage = depthImage;

    if (mImage) {
        mExtent = {mImage->GetExtent().x, mImage->GetExtent().y};
    } else if (mDepthImage) {
        mExtent = {mDepthImage->GetExtent().x, mDepthImage->GetExtent().y};
    }

    if (mFramebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(mCore->GetDevice(), mFramebuffer, nullptr);
    }

    CreateFramebuffer();
}
} // namespace SnowEngine::Vulkan