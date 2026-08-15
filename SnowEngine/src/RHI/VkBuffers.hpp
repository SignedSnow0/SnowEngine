#pragma once

#include <array>
#include <string>

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkVertex.hpp"

namespace SnowEngine::Vulkan {
class VkSurface;

class VkBuffer {
public:
    VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
             VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
    ~VkBuffer();

    inline ::VkBuffer GetBuffer() const { return mBuffer; }
    inline VkDeviceMemory GetMemory() const { return mBufferMemory; }
    inline VkDeviceSize GetSize() const { return mSize; }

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

    inline uint32_t GetCount() const { return mCount; }

    void Bind(const std::shared_ptr<VkCommandBuffer> &commandBuffer) const;
    void Draw(const std::shared_ptr<VkCommandBuffer> &commandBuffer,
              uint32_t instanceCount = 1, uint32_t firstVertex = 0,
              uint32_t firstInstance = 0) const;

private:
    uint32_t mCount;
};

class VkIndexBuffer : public VkBuffer {
public:
    VkIndexBuffer(std::shared_ptr<VkCore> core, const uint32_t *data,
                  uint32_t count);

    inline uint32_t GetCount() const { return mCount; }

    void Bind(const std::shared_ptr<VkCommandBuffer> &commandBuffer) const;
    void DrawIndexed(const std::shared_ptr<VkCommandBuffer> &commandBuffer,
                     const uint32_t instanceCount = 1,
                     const uint32_t firstIndex = 0, uint32_t vertexOffset = 0,
                     uint32_t firstInstance = 0) const;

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
        vkMapMemory(mCore->GetDevice(), mBufferMemory, 0, mSize, 0,
                    &mappedData);
        memcpy(mappedData, data, static_cast<size_t>(mSize));
        vkUnmapMemory(mCore->GetDevice(), mBufferMemory);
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

    inline ::VkImage GetImage() const { return mImage; }
    inline VkImageView GetImageView() const { return mImageView; }
    inline VkImageLayout GetLayout() const { return mImageLayout; }
    inline VkFormat GetFormat() const { return mFormat; }
    inline VkExtent2D GetExtent() const { return mExtent; }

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
} // namespace SnowEngine::Vulkan