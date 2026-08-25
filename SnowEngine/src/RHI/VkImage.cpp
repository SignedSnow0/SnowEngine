#include "VkImage.h"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
                 u32 mipLevels, bool separateViews)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mMipLevels(mipLevels) {
    if (mipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    mImageLayouts = std::vector<VkImageLayout>(mMipLevels, layout);

    CreateImage(usage);

    VkImageAspectFlags aspectFlags;
    if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
        aspectFlags = VK_IMAGE_ASPECT_DEPTH_BIT;
    } else {
        aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    }
    CreateImageView(aspectFlags, separateViews);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
                 VkFormat format, VkImageLayout layout, const void *data,
                 u32 mipLevels, bool separateViews)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mMipLevels(mipLevels) {
    VkImageUsageFlags usage =
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (mipLevels > 1) {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    mImageLayouts = std::vector<VkImageLayout>(
        mMipLevels, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    CreateImage(usage);

    VkDeviceSize imageSize = width * height * 4;

    VkBuffer stagingBuffer(mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    VK_CHECK(vkMapMemory(mCore->GetDevice(), stagingBuffer.GetMemory(), 0,
                         imageSize, 0, &mappedData));
    memcpy(mappedData, data, static_cast<size_t>(imageSize));
    vkUnmapMemory(mCore->GetDevice(), stagingBuffer.GetMemory());

    CopyBufferToImage(mCore, stagingBuffer.GetBuffer(), mImage, width, height);

    if (mMipLevels > 1) {
        GenerateMipmaps(mCore, mImage, mFormat, width, height, mMipLevels,
                        mImageLayouts[0], layout);
        mImageLayouts.assign(mMipLevels, layout);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat, mImageLayouts[0], layout);
        mImageLayouts[0] = layout;
    }

    mImageLayouts.assign(mMipLevels, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    CreateImageView(VK_IMAGE_ASPECT_COLOR_BIT, separateViews);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
                 u32 height, VkFormat format)
    : mCore(core), mImage(image), mExtent({width, height}), mFormat(format) {
    CreateImageView(VK_IMAGE_ASPECT_COLOR_BIT, false);
}

VkImage::~VkImage() {
    for (u32 i = 0; i < mImageViews.size(); i++) {
        vkDestroyImageView(mCore->GetDevice(), mImageViews[i], nullptr);
    }

    if (mImageMemory != VK_NULL_HANDLE) {
        vkDestroyImage(mCore->GetDevice(), mImage, nullptr);
        vkFreeMemory(mCore->GetDevice(), mImageMemory, nullptr);
    }
}

void VkImage::ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           ImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels) {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    VkImageLayout newVkLayout = ConvertImageLayout(newLayout);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                          mImageLayouts[0], newVkLayout, baseMipLevel,
                          mipLevels ? mipLevels : mMipLevels);

    u32 endMipLevel = mipLevels ? baseMipLevel + mipLevels : mMipLevels;
    for (u32 i = baseMipLevel; i < endMipLevel; i++) {
        mImageLayouts[i] = newVkLayout;
    }
}

void VkImage::ChangeLayout(ImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels) {
    VkImageLayout newVkLayout = ConvertImageLayout(newLayout);

    mCore->SubmitInstantCommand([&](::VkCommandBuffer cmdBuffer) {
        TransitionImageLayout(cmdBuffer, mImage, mFormat, mImageLayouts,
                              newVkLayout, baseMipLevel,
                              mipLevels ? mipLevels : mMipLevels);
    });

    u32 endMipLevel = mipLevels ? baseMipLevel + mipLevels : mMipLevels;
    for (u32 i = baseMipLevel; i < endMipLevel; i++) {
        mImageLayouts[i] = newVkLayout;
    }
}

void VkImage::CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                     Image *dstImage) {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    VkImage *vkDstImage = reinterpret_cast<VkImage *>(dstImage);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                          mImageLayouts, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          0, mMipLevels);

    VkImageLayout dstLayout = vkDstImage->mImageLayouts[0];
    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(),
                          vkDstImage->mImage, vkDstImage->mFormat, dstLayout,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                          vkDstImage->mMipLevels);

    VkImageCopy copyRegion{};
    copyRegion.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copyRegion.srcOffset = {0, 0, 0};
    copyRegion.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copyRegion.dstOffset = {0, 0, 0};
    copyRegion.extent = {mExtent.width, mExtent.height, 1};
    vkCmdCopyImage(vkCommandBuffer->GetCommandBuffer(), mImage,
                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, vkDstImage->mImage,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(),
                          vkDstImage->mImage, vkDstImage->mFormat,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, dstLayout, 0,
                          vkDstImage->mMipLevels);

    TransitionImageLayout(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                          VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          mImageLayouts[0], 0, mMipLevels);
}

void VkImage::CreateImage(VkImageUsageFlags usage) {
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = mExtent.width;
    imageInfo.extent.height = mExtent.height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = mMipLevels;
    imageInfo.arrayLayers = 1;
    imageInfo.format = mFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateImage(mCore->GetDevice(), &imageInfo, nullptr, &mImage));

    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(mCore->GetDevice(), mImage, &memRequirements);

    VkMemoryPropertyFlags properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    mImageMemory =
        AllocateMemory(mCore->GetPhysicalDevice(), mCore->GetDevice(),
                       properties, memRequirements);

    VK_CHECK(vkBindImageMemory(mCore->GetDevice(), mImage, mImageMemory, 0));

    TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                          mImageLayouts[0], 0, mMipLevels);
}

void VkImage::CreateImageView(VkImageAspectFlags aspectFlags,
                              bool separateViews) {
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = mImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = mFormat;
    viewInfo.subresourceRange.aspectMask = aspectFlags;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (separateViews) {
        mImageViews.resize(mMipLevels);
        for (u32 i = 0; i < mMipLevels; i++) {
            viewInfo.subresourceRange.baseMipLevel = i;
            viewInfo.subresourceRange.levelCount = 1;

            VK_CHECK(vkCreateImageView(mCore->GetDevice(), &viewInfo, nullptr,
                                       &mImageViews[i]));
        }
    } else {
        mImageViews.resize(1);
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = mMipLevels;

        VK_CHECK(vkCreateImageView(mCore->GetDevice(), &viewInfo, nullptr,
                                   &mImageViews[0]));
    }
}
} // namespace SnowEngine::Vulkan