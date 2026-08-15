#pragma once

#include <array>
#include <string>

#include "VkCore.h"
#include "VkRenderPass.h"
#include "VkVertex.hpp"

namespace SnowEngine {
class VkSurface;

class VkBuffer {
public:
    VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
             VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
    ~VkBuffer();

    ::VkBuffer Buffer() const { return mBuffer; }
    VkDeviceMemory Memory() const { return mBufferMemory; }
    VkDeviceSize Size() const { return mSize; }

protected:
    std::shared_ptr<VkCore> mCore;
    ::VkBuffer mBuffer;
    VkDeviceMemory mBufferMemory;
    VkDeviceSize mSize;

private:
    void CreateBuffer(VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties);
};

class VkVertexBuffer : public VkBuffer {
public:
    VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data,
                   uint32_t count);

    uint32_t Count() const { return mCount; }

private:
    uint32_t mCount;
};

class VkIndexBuffer : public VkBuffer {
public:
    VkIndexBuffer(std::shared_ptr<VkCore> core, const uint32_t *data,
                  uint32_t count);

    uint32_t Count() const { return mCount; }

private:
    uint32_t mCount;
};

template <typename T> class VkUniformBuffer : public VkBuffer {
public:
    VkUniformBuffer(std::shared_ptr<VkCore> core)
        : VkBuffer(core, sizeof(T), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                       VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {}
    VkUniformBuffer(std::shared_ptr<VkCore> core, const T *data)
        : VkBuffer(core, sizeof(T), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                       VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
        Update(data);
    }

    void Update(const T *data) {
        void *mappedData;
        vkMapMemory(mCore->Device(), mBufferMemory, 0, mSize, 0, &mappedData);
        memcpy(mappedData, data, static_cast<size_t>(mSize));
        vkUnmapMemory(mCore->Device(), mBufferMemory);
    }
};

class VkImage {
public:
    VkImage(std::shared_ptr<VkCore> core, uint32_t width, uint32_t height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout);
    VkImage(std::shared_ptr<VkCore> core, uint32_t width, uint32_t height,
            VkFormat format, const void *data);
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, uint32_t width,
            uint32_t height, VkFormat format);
    ~VkImage();

    ::VkImage Image() const { return mImage; }
    VkImageView ImageView() const { return mImageView; }
    VkImageLayout Layout() const { return mImageLayout; }
    VkFormat Format() const { return mFormat; }
    VkExtent2D Extent() const { return mExtent; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageAspectFlags aspectFlags);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    VkDeviceMemory mImageMemory{VK_NULL_HANDLE};
    VkImageView mImageView;
    VkImageLayout mImageLayout;
};
} // namespace SnowEngine