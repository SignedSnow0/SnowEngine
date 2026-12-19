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

/**
 * @brief Base Vulkan buffer wrapping a VkBuffer and VMA allocation.
 */
class VkBuffer {
public:
    /**
     * @brief Creates and allocates the Vulkan buffer.
     *
     * @param core The Vulkan core.
     * @param size The buffer size in bytes.
     * @param usage The Vulkan buffer usage flags.
     * @param allocationFlags VMA allocation creation flags.
     * @param requiredFlags Required memory property flags.
     * @param alignment Required memory alignment.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
             VkBufferUsageFlags usage, VmaAllocationCreateFlags allocationFlags,
             VkMemoryPropertyFlags requiredFlags, VkDeviceSize alignment,
             VkMemoryPool *pool, const std::string &debugName);
    /** @brief Releases the Vulkan buffer. */
    ~VkBuffer();

    VkBuffer(const VkBuffer &) = delete;
    VkBuffer &operator=(const VkBuffer &) = delete;

    /**
     * @brief Gets the underlying Vulkan buffer handle.
     *
     * @return ::VkBuffer The buffer handle.
     */
    inline ::VkBuffer GetBuffer() const { return mBuffer; }
    /**
     * @brief Gets the VMA allocation backing the buffer.
     *
     * @return VmaAllocation The allocation handle.
     */
    inline VmaAllocation GetAllocation() const { return mAllocation; }
    /**
     * @brief Gets the persistently mapped CPU pointer, if any.
     *
     * @return void* The mapped data pointer, or nullptr.
     */
    inline void *GetMappedData() const { return mMappedData; }

    /**
     * @brief Gets the GPU device address of the buffer.
     *
     * @return VkDeviceAddress The device address.
     */
    VkDeviceAddress GetDeviceAddress() const;

protected:
    std::shared_ptr<VkCore> mCore; ///< Owning Vulkan core.
    std::shared_ptr<VkMemoryPool>
        mPool; ///< Owning memory pool, if allocated from a pool.

    VmaAllocation mAllocation{
        VK_NULL_HANDLE};                ///< VMA allocation backing the buffer.
    VkDeviceSize mSize{0};              ///< Buffer size in bytes.
    ::VkBuffer mBuffer{VK_NULL_HANDLE}; ///< Vulkan buffer handle.
    void *mMappedData{nullptr}; ///< Persistently mapped pointer, if any.

private:
    void CreateBuffer(VkBufferUsageFlags usage,
                      VmaAllocationCreateFlags allocationFlags,
                      VkMemoryPropertyFlags requiredFlags,
                      VkDeviceSize alignment, VmaPool pool);

    b8 mDeviceAddress{false};
};

/**
 * @brief Vulkan vertex buffer implementation.
 */
class VkVertexBuffer : public VkBuffer, public VertexBuffer {
public:
    /**
     * @brief Creates a vertex buffer populated with vertex data.
     *
     * @param core The Vulkan core.
     * @param data The vertex data.
     * @param count The number of vertices.
     * @param debugName An optional debug name.
     */
    VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data, u32 count,
                   const std::string &debugName);

    /**
     * @brief Gets the number of vertices in the buffer.
     *
     * @return u32 The vertex count.
     */
    inline u32 GetCount() const { return mCount; }

    /**
     * @brief Binds the vertex buffer.
     *
     * @param commandBuffer The command buffer to record into.
     */
    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    /**
     * @brief Records a draw call from this vertex buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param instanceCount The number of instances to draw.
     * @param firstVertex The index of the first vertex.
     * @param firstInstance The index of the first instance.
     */
    void Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
              u32 instanceCount = 1, u32 firstVertex = 0,
              u32 firstInstance = 0) const override;

private:
    u32 mCount;
};

/**
 * @brief Vulkan index buffer implementation.
 */
class VkIndexBuffer : public VkBuffer, public IndexBuffer {
public:
    /**
     * @brief Creates an index buffer populated with index data.
     *
     * @param core The Vulkan core.
     * @param data The index data.
     * @param count The number of indices.
     * @param debugName An optional debug name.
     */
    VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data, u32 count,
                  const std::string &debugName);

    /**
     * @brief Gets the number of indices in the buffer.
     *
     * @return u32 The index count.
     */
    inline u32 GetCount() const { return mCount; }

    /**
     * @brief Binds the index buffer.
     *
     * @param commandBuffer The command buffer to record into.
     */
    void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    /**
     * @brief Records an indexed draw call from this index buffer.
     *
     * @param commandBuffer The command buffer to record into.
     * @param instanceCount The number of instances to draw.
     * @param firstIndex The index of the first index.
     * @param vertexOffset The offset added to each index.
     * @param firstInstance The index of the first instance.
     */
    void DrawIndexed(const std::shared_ptr<CommandBuffer> &commandBuffer,
                     u32 instanceCount = 1, u32 firstIndex = 0,
                     u32 vertexOffset = 0,
                     u32 firstInstance = 0) const override;

private:
    u32 mCount;
};

/**
 * @brief Vulkan implementation of UniformBufferImpl.
 */
class VkUniformBuffer : public VkBuffer, public UniformBufferImpl {
public:
    /**
     * @brief Creates an uninitialized uniform buffer.
     *
     * @param core The Vulkan core.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                    const std::string &debugName);
    /**
     * @brief Creates a uniform buffer initialized with data.
     *
     * @param core The Vulkan core.
     * @param data Pointer to the initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                    MemoryPool *pool, const std::string &debugName);

    /**
     * @brief Uploads new data to the uniform buffer.
     *
     * @param data Pointer to the data to upload.
     * @param size The size of the data in bytes.
     */
    void Update(const void *data, u32 size) override;
};

/**
 * @brief Vulkan implementation of StorageBufferImpl.
 */
class VkStorageBuffer : public VkBuffer, public StorageBufferImpl {
public:
    /**
     * @brief Creates a storage buffer, optionally carved out of a memory pool.
     *
     * Buffers from a dynamic pool are host-visible and persistently mapped;
     * buffers from a static pool live in device-local memory and are uploaded
     * through staging transfers instead.
     *
     * @param core The Vulkan core.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkStorageBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                    const std::string &debugName);
    /**
     * @brief Creates a storage buffer initialized with data.
     *
     * @param core The Vulkan core.
     * @param data Pointer to the initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkStorageBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                    MemoryPool *pool, const std::string &debugName);

    /**
     * @brief Uploads data into a range of the buffer.
     *
     * @param data Pointer to the source data.
     * @param offset The byte offset to write at.
     * @param size The number of bytes to write.
     */
    void Update(const void *data, u32 offset, u32 size) override;
    /**
     * @brief Invalidates cached state after GPU writes to the buffer.
     */
    void Invalidate() const override;
    /**
     * @brief Gets the persistently mapped CPU data pointer.
     *
     * @return const void* The mapped data pointer, or nullptr.
     */
    const void *GetDataPointer() const override { return GetMappedData(); }
    /**
     * @brief Copies a range of this buffer to another storage buffer.
     *
     * @param dst The destination buffer.
     * @param srcOffset The source byte offset.
     * @param dstOffset The destination byte offset.
     * @param size The number of bytes to copy.
     */
    void CopyTo(const StorageBufferImpl *dst, u32 srcOffset, u32 dstOffset,
                u32 size) const override;
    /**
     * @brief Gets the GPU device address of the buffer.
     *
     * @return u64 The device address.
     */
    u64 GetDeviceAddress() const override {
        return VkBuffer::GetDeviceAddress();
    }
};

/**
 * @brief Vulkan implementation of IndirectBufferImpl.
 */
class VkIndirectBuffer : public VkBuffer, public IndirectBufferImpl {
public:
    /**
     * @brief Creates an uninitialized indirect buffer.
     *
     * @param core The Vulkan core.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkIndirectBuffer(std::shared_ptr<VkCore> core, u32 size, MemoryPool *pool,
                     const std::string &debugName);
    /**
     * @brief Creates an indirect buffer initialized with data.
     *
     * @param core The Vulkan core.
     * @param data Pointer to the initial data.
     * @param size The buffer size in bytes.
     * @param pool Optional memory pool to allocate from.
     * @param debugName An optional debug name.
     */
    VkIndirectBuffer(std::shared_ptr<VkCore> core, const void *data, u32 size,
                     MemoryPool *pool, const std::string &debugName);

    /**
     * @brief Uploads data into a range of the buffer.
     *
     * @param data Pointer to the source data.
     * @param offset The byte offset to write at.
     * @param size The number of bytes to write.
     */
    void Update(const void *data, u32 offset, u32 size) override;
    /**
     * @brief Gets the buffer size in bytes.
     *
     * @return u32 The buffer size.
     */
    u32 GetSize() const override { return static_cast<u32>(mSize); }
    /**
     * @brief Gets the persistently mapped CPU data pointer.
     *
     * @return const void* The mapped data pointer, or nullptr.
     */
    const void *GetDataPointer() const override { return GetMappedData(); }
};
} // namespace SnowEngine::Vulkan
