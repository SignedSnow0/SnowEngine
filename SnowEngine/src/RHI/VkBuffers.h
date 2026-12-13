#pragma once

#include <memory>

#include <vk_mem_alloc.h>
#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine::Vulkan {
class VkCore;
class VkMemoryPool;

class VkBuffer {
public:
    VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
             VkBufferUsageFlags usage, VmaAllocationCreateFlags allocationFlags,
             VkMemoryPropertyFlags requiredFlags, VkDeviceSize alignment,
             VkMemoryPool *pool, const std::string &debugName);
    ~VkBuffer();

    inline ::VkBuffer GetBuffer() const { return mBuffer; }
    inline VmaAllocation GetAllocation() const { return mAllocation; }
    inline void *GetMappedData() const { return mMappedData; }

    VkDeviceAddress GetDeviceAddress() const;

protected:
    std::shared_ptr<VkCore> mCore;

    VmaAllocation mAllocation;
    VkDeviceSize mSize{0};
    ::VkBuffer mBuffer{VK_NULL_HANDLE};
    void *mMappedData{nullptr};

private:
    void CreateBuffer(VkBufferUsageFlags usage,
                      VmaAllocationCreateFlags allocationFlags,
                      VkMemoryPropertyFlags requiredFlags,
                      VkDeviceSize alignment, VmaPool pool);

    b8 mDeviceAddress{false};
};

class VkVertexBuffer : public VkBuffer, public VertexBuffer {
public:
    VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data, u32 count,
                   const std::string &debugName);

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
    VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data, u32 count,
                  const std::string &debugName);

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
    VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                    const std::string &debugName);
    VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                    MemoryPool *pool, const std::string &debugName);

    void Update(const void *data, u32 size) override;
};

class VkStorageBuffer : public VkBuffer, public StorageBufferImpl {
public:
    /**
     * @brief Creates a storage buffer, optionally carved out of a memory pool.
     *
     * Buffers from a dynamic pool are host-visible and persistently mapped;
     * buffers from a static pool live in device-local memory and are uploaded
     * through staging transfers instead.
     */
    VkStorageBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                    const std::string &debugName);
    VkStorageBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                    MemoryPool *pool, const std::string &debugName);

    void Update(const void *data, u32 offset, u32 size) override;
    void Invalidate() const override;
    const void *GetDataPointer() const override { return GetMappedData(); }
    void CopyTo(const StorageBufferImpl *dst, u32 srcOffset, u32 dstOffset,
                u32 size) const override;
    u64 GetDeviceAddress() const override {
        return VkBuffer::GetDeviceAddress();
    }
};

class VkIndirectBuffer : public VkBuffer, public IndirectBufferImpl {
public:
    VkIndirectBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                     const std::string &debugName);
    VkIndirectBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                     MemoryPool *pool, const std::string &debugName);

    void Update(const void *data, u32 offset, u32 size) override;
    u32 GetSize() const override { return static_cast<u32>(mSize); }
    const void *GetDataPointer() const override { return GetMappedData(); }
};
} // namespace SnowEngine::Vulkan