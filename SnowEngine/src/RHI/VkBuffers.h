#pragma once

#include <array>
#include <string>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Vertex.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"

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
    VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size);
    VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size);

    void Update(const void *data, u32 size) override;
};

class VkStorageBuffer : public VkBuffer, public StorageBufferImpl {
public:
    VkStorageBuffer(std::shared_ptr<VkCore> core, u32 size);
    VkStorageBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size);

    void Update(const void *data, u32 offset, u32 size) override;
    void CopyTo(const StorageBufferImpl *dst, u32 srcOffset, u32 dstOffset,
                u32 size) const override;
};
} // namespace SnowEngine::Vulkan