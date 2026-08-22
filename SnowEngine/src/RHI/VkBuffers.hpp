#pragma once

#include <array>
#include <string>

#include "Core/Types.h"
#include "Graphics/Buffers.hpp"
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

class VkVertexBuffer : public VkBuffer, public VertexBuffer {
public:
    VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data, u32 count);

    inline u32 GetCount() const { return mCount; }

    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
              u32 instanceCount = 1, u32 firstVertex = 0,
              u32 firstInstance = 0) const override;

private:
    u32 mCount;
};

class VkIndexBuffer : public VkBuffer, public IndexBuffer {
public:
    VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data, u32 count);

    inline u32 GetCount() const { return mCount; }

    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void DrawIndexed(const std::shared_ptr<CommandBuffer> &commandBuffer,
                     u32 instanceCount = 1, u32 firstIndex = 0,
                     u32 vertexOffset = 0,
                     u32 firstInstance = 0) const override;

private:
    u32 mCount;
};

class VkUniformBuffer : public VkBuffer, public UniformBufferImpl {
public:
    VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size)
        : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                       VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {}
    VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size)
        : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                       VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
        Update(data, size);
    }

    void Update(const void *data, u64 size) override {
        void *mappedData;
        vkMapMemory(mCore->GetDevice(), mBufferMemory, 0, mSize, 0,
                    &mappedData);
        memcpy(mappedData, data, static_cast<size_t>(size));
        vkUnmapMemory(mCore->GetDevice(), mBufferMemory);
    }
};

class VkImage : public Image {
public:
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 mipLevels = 1, bool separateViews = false);
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, const void *data, u32 mipLevels = 1,
            bool separateViews = false);
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format);
    ~VkImage();

    void ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                Image *dstImage) override;

    inline ::VkImage GetImage() const { return mImage; }
    inline VkImageView GetImageView(u32 mipLevel = 0) const {
        return mImageViews[mipLevel];
    }
    inline VkImageLayout GetLayout(u32 mipLevel = 0) const {
        return mImageLayouts[mipLevel];
    }
    inline VkFormat GetFormat() const { return mFormat; }
    inline VkExtent2D GetExtent() const { return mExtent; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageAspectFlags aspectFlags, bool separateViews);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    VkDeviceMemory mImageMemory{VK_NULL_HANDLE};
    std::vector<VkImageView> mImageViews;
    std::vector<VkImageLayout> mImageLayouts;
    u32 mMipLevels{1};
};

template <typename T> class VkStorageBuffer : public VkBuffer {
public:
    VkStorageBuffer(std::shared_ptr<VkCore> core, const T *data, u32 count)
        : mCount(count), VkBuffer(core, sizeof(T) * count,
                                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                      VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
        VkDeviceSize bufferSize = sizeof(T) * count;
        VkBuffer stagingBuffer(core, bufferSize,
                               VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        void *mappedData;
        vkMapMemory(core->GetDevice(), stagingBuffer.GetMemory(), 0, bufferSize,
                    0, &mappedData);
        memcpy(mappedData, data, static_cast<size_t>(bufferSize));
        vkUnmapMemory(core->GetDevice(), stagingBuffer.GetMemory());

        CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
    }

    void Update(const T *data, u32 count = 0, u32 offset = 0) {
        VkDeviceSize bufferSize = sizeof(T) * (count > 0 ? count : mCount);
        VkDeviceSize offsetSize = sizeof(T) * offset;

        VkBuffer stagingBuffer(mCore, bufferSize,
                               VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        void *mappedData;
        vkMapMemory(mCore->GetDevice(), stagingBuffer.GetMemory(), offsetSize,
                    bufferSize, 0, &mappedData);
        memcpy(mappedData, data, static_cast<size_t>(bufferSize));
        vkUnmapMemory(mCore->GetDevice(), stagingBuffer.GetMemory());

        CopyBuffer(mCore, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
    }

private:
    u32 mCount;
};
} // namespace SnowEngine::Vulkan