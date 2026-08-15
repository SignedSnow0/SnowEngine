#include "VkBuffers.h"

#include "VkUtils.h"

namespace SnowEngine {
VkBuffer::VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
                   VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
    : mCore(core), mSize(size) {
    CreateBuffer(usage, properties);
}

VkBuffer::~VkBuffer() {
    vkDestroyBuffer(mCore->Device(), mBuffer, nullptr);
    vkFreeMemory(mCore->Device(), mBufferMemory, nullptr);
}

void VkBuffer::CreateBuffer(VkBufferUsageFlags usage,
                            VkMemoryPropertyFlags properties) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = mSize;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateBuffer(mCore->Device(), &bufferInfo, nullptr, &mBuffer));

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(mCore->Device(), mBuffer, &memRequirements);

    mBufferMemory = AllocateMemory(mCore->PhysicalDevice(), mCore->Device(),
                                   properties, memRequirements);

    VK_CHECK(vkBindBufferMemory(mCore->Device(), mBuffer, mBufferMemory, 0));
}

VkVertexBuffer::VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data,
                               uint32_t count)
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
    vkMapMemory(core->Device(), stagingBuffer.Memory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->Device(), stagingBuffer.Memory());

    CopyBuffer(core, stagingBuffer.Buffer(), mBuffer, bufferSize);
}

VkIndexBuffer::VkIndexBuffer(std::shared_ptr<VkCore> core, const uint32_t *data,
                             uint32_t count)
    : VkBuffer(core, sizeof(uint32_t) * count,
               VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(uint32_t) * count;

    VkBuffer stagingBuffer(core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(core->Device(), stagingBuffer.Memory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->Device(), stagingBuffer.Memory());

    CopyBuffer(core, stagingBuffer.Buffer(), mBuffer, bufferSize);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, uint32_t width, uint32_t height,
                 VkFormat format, VkImageUsageFlags usage, VkImageLayout layout)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mImageLayout(layout) {
    CreateImage(usage);
    VkImageAspectFlags aspectFlags;
    if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) {
        aspectFlags = VK_IMAGE_ASPECT_DEPTH_BIT;
    } else {
        aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
    }
    CreateImageView(aspectFlags);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, uint32_t width, uint32_t height,
                 VkFormat format, const void *data)
    : mCore(core), mExtent({width, height}), mFormat(format),
      mImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
    CreateImage(VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);

    VkDeviceSize imageSize = width * height * 4;

    VkBuffer stagingBuffer(mCore, imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(mCore->Device(), stagingBuffer.Memory(), 0, imageSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(imageSize));
    vkUnmapMemory(mCore->Device(), stagingBuffer.Memory());

    CopyBufferToImage(mCore, stagingBuffer.Buffer(), mImage, width, height);

    TransitionImageLayout(mCore, mImage, mFormat,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    mImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    CreateImageView(VK_IMAGE_ASPECT_COLOR_BIT);
}

VkImage::VkImage(std::shared_ptr<VkCore> core, ::VkImage image, uint32_t width,
                 uint32_t height, VkFormat format)
    : mCore(core), mImage(image), mExtent({width, height}), mFormat(format) {
    CreateImageView(VK_IMAGE_ASPECT_COLOR_BIT);
}

VkImage::~VkImage() {
    vkDestroyImageView(mCore->Device(), mImageView, nullptr);

    if (mImageMemory != VK_NULL_HANDLE) {
        vkDestroyImage(mCore->Device(), mImage, nullptr);
        vkFreeMemory(mCore->Device(), mImageMemory, nullptr);
    }
}

void VkImage::CreateImage(VkImageUsageFlags usage) {
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = mExtent.width;
    imageInfo.extent.height = mExtent.height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = mFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(vkCreateImage(mCore->Device(), &imageInfo, nullptr, &mImage));

    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(mCore->Device(), mImage, &memRequirements);

    VkMemoryPropertyFlags properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    mImageMemory = AllocateMemory(mCore->PhysicalDevice(), mCore->Device(),
                                  properties, memRequirements);

    VK_CHECK(vkBindImageMemory(mCore->Device(), mImage, mImageMemory, 0));

    TransitionImageLayout(mCore, mImage, mFormat, VK_IMAGE_LAYOUT_UNDEFINED,
                          mImageLayout);
}

void VkImage::CreateImageView(VkImageAspectFlags aspectFlags) {
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = mImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = mFormat;
    viewInfo.subresourceRange.aspectMask = aspectFlags;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VK_CHECK(
        vkCreateImageView(mCore->Device(), &viewInfo, nullptr, &mImageView));
}
} // namespace SnowEngine