#include "VkBuffers.hpp"

#include "Core/Application.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkBuffer::VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
                   VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
    : mCore(core), mSize(size) {
    CreateBuffer(usage, properties);
}

VkBuffer::~VkBuffer() {
    vkDestroyBuffer(mCore->GetDevice(), mBuffer, nullptr);
    vkFreeMemory(mCore->GetDevice(), mBufferMemory, nullptr);
}

void VkBuffer::CreateBuffer(VkBufferUsageFlags usage,
                            VkMemoryPropertyFlags properties) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = mSize;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(
        vkCreateBuffer(mCore->GetDevice(), &bufferInfo, nullptr, &mBuffer));

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(mCore->GetDevice(), mBuffer,
                                  &memRequirements);

    mBufferMemory =
        AllocateMemory(mCore->GetPhysicalDevice(), mCore->GetDevice(),
                       properties, memRequirements);

    VK_CHECK(vkBindBufferMemory(mCore->GetDevice(), mBuffer, mBufferMemory, 0));
}

VkVertexBuffer::VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data,
                               u32 count)
    : VkBuffer(core, sizeof(Vertex) * count,
               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(Vertex) * count;

    VkBuffer stagingBuffer(core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(core->GetDevice(), stagingBuffer.GetMemory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->GetDevice(), stagingBuffer.GetMemory());

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkVertexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    ::VkBuffer vertexBuffers[] = {mBuffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(vkCommandBuffer->GetCommandBuffer(), 0, 1,
                           vertexBuffers, offsets);
}

void VkVertexBuffer::Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          uint32_t instanceCount, uint32_t firstVertex,
                          uint32_t firstInstance) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdDraw(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
              firstVertex, firstInstance);
}

VkIndexBuffer::VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data,
                             u32 count)
    : VkBuffer(core, sizeof(u32) * count,
               VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(u32) * count;

    VkBuffer stagingBuffer(core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(core->GetDevice(), stagingBuffer.GetMemory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->GetDevice(), stagingBuffer.GetMemory());

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkIndexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdBindIndexBuffer(vkCommandBuffer->GetCommandBuffer(), mBuffer, 0,
                         VK_INDEX_TYPE_UINT32);
}

void VkIndexBuffer::DrawIndexed(
    const std::shared_ptr<CommandBuffer> &commandBuffer, u32 instanceCount,
    u32 firstIndex, u32 vertexOffset, u32 firstInstance) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdDrawIndexed(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
                     firstIndex, vertexOffset, firstInstance);
}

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
                 VkFormat format, const void *data, u32 mipLevels,
                 bool separateViews)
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
                        mImageLayouts[0],
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    } else {
        TransitionImageLayout(mCore, mImage, mFormat,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 1);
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

    TransitionImageStage(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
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

    std::shared_ptr<VkCore> vkCore = Application::Get()->GetGraphicsCore();
    vkCore->SubmitInstantCommand([&](::VkCommandBuffer cmdBuffer) {
        TransitionImageStage(cmdBuffer, mImage, mFormat, mImageLayouts,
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

    TransitionImageStage(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                         mImageLayouts, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, 0,
                         mMipLevels);

    VkImageLayout dstLayout = vkDstImage->mImageLayouts[0];
    TransitionImageStage(vkCommandBuffer->GetCommandBuffer(),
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

    TransitionImageStage(vkCommandBuffer->GetCommandBuffer(),
                         vkDstImage->mImage, vkDstImage->mFormat,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, dstLayout, 0,
                         vkDstImage->mMipLevels);

    TransitionImageStage(vkCommandBuffer->GetCommandBuffer(), mImage, mFormat,
                         VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, mImageLayouts[0],
                         0, mMipLevels);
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
                          mImageLayouts[0], mMipLevels);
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