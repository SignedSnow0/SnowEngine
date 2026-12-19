#include "VkBuffers.h"

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/Vertex.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkMemoryPool.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
b8 IsDeviceLocal(VmaAllocationCreateFlags allocationFlags,
                 VkMemoryPropertyFlags requiredFlags) {
    return (allocationFlags &
            VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT) == 0 &&
           (requiredFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0;
}

/**
 * @brief Returns the pool for host-written buffers, rejecting static pools.
 *
 * Uniform and indirect buffers are persistently mapped and written by the CPU
 * every frame, so they can only be carved out of a dynamic (host-visible)
 * pool.
 */
static VkMemoryPool *ResolveHostPool(MemoryPool *pool,
                                     const std::string &debugName) {
    if (pool == nullptr) {
        return nullptr;
    }

    auto *vkPool = dynamic_cast<VkMemoryPool *>(pool);
    if (vkPool == nullptr || !vkPool->IsDynamic()) {
        LOG_WARNING("{}: host-written buffers cannot use a static memory "
                    "pool; falling back to a dedicated allocation.",
                    debugName);
        return nullptr;
    }

    return vkPool;
}

/**
 * @brief Allocation flags for pooled storage buffers.
 *
 * Dynamic pools produce host-visible, persistently mapped buffers. Static
 * pools produce device-local buffers without a persistent mapping; their
 * updates go through staging transfers.
 */
static VmaAllocationCreateFlags StorageAllocationFlags(MemoryPool *pool) {
    auto *vkPool = dynamic_cast<VkMemoryPool *>(pool);
    if (vkPool == nullptr || vkPool->IsDynamic()) {
        return VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
               VMA_ALLOCATION_CREATE_MAPPED_BIT;
    }

    return 0;
}

VkBuffer::VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
                   VkBufferUsageFlags usage,
                   VmaAllocationCreateFlags allocationFlags,
                   VkMemoryPropertyFlags requiredFlags, VkDeviceSize alignment,
                   VkMemoryPool *memoryPool, const std::string &debugName)
    : mCore(core), mSize(size) {
    if (IsDeviceLocal(allocationFlags, requiredFlags)) {
        usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    }

    mDeviceAddress = usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

    if (memoryPool != nullptr) {
        mPool = std::dynamic_pointer_cast<VkMemoryPool>(
            memoryPool->weak_from_this().lock());
    }

    CreateBuffer(usage, allocationFlags, requiredFlags, alignment,
                 memoryPool ? memoryPool->GetPool() : VK_NULL_HANDLE);

    SetDebugName(mCore, VK_OBJECT_TYPE_BUFFER, (u64)mBuffer, debugName);
    if (mAllocation != VK_NULL_HANDLE) {
        vmaSetAllocationName(mCore->GetAllocator(), mAllocation,
                             debugName.empty() ? "VkBuffer (unnamed)"
                                               : debugName.c_str());
    }
}

VkBuffer::~VkBuffer() {
    if (mCore && mCore->GetAllocator() != nullptr &&
        mBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(mCore->GetAllocator(), mBuffer, mAllocation);
        mBuffer = VK_NULL_HANDLE;
        mAllocation = VK_NULL_HANDLE;
    }
}

VkDeviceAddress VkBuffer::GetDeviceAddress() const {
    if (!mDeviceAddress) {
        LOG_ERROR("Trying to get device address of a buffer that was not "
                  "created with the flag set");
        return 0;
    }

    VkBufferDeviceAddressInfo bufferAddressInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
        .buffer = mBuffer,
    };

    return vkGetBufferDeviceAddress(mCore->GetDevice(), &bufferAddressInfo);
}

void VkBuffer::CreateBuffer(VkBufferUsageFlags usage,
                            VmaAllocationCreateFlags allocationFlags,
                            VkMemoryPropertyFlags requiredFlags,
                            VkDeviceSize alignment, VmaPool pool) {
    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = mSize,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.flags = allocationFlags;
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocInfo.requiredFlags = requiredFlags;
    if ((allocationFlags & VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT) != 0) {
        allocInfo.preferredFlags |= VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    }
    allocInfo.minAlignment = alignment;
    allocInfo.pool = pool;

    VmaAllocationInfo allocInfoOut{};
    VkResult result =
        vmaCreateBuffer(mCore->GetAllocator(), &bufferInfo, &allocInfo,
                        &mBuffer, &mAllocation, &allocInfoOut);
    if (result != VK_SUCCESS && pool != VK_NULL_HANDLE) {
        // The pool could not fit the allocation (for example the buffer is
        // larger than a pool block); retry with a dedicated allocation so a
        // single oversized buffer does not fail outright.
        LOG_WARNING("VkBuffer: pool allocation failed ({}), falling back to "
                    "dedicated memory.",
                    string_VkResult(result));
        allocInfo.pool = VK_NULL_HANDLE;
        mPool.reset();
        result = vmaCreateBuffer(mCore->GetAllocator(), &bufferInfo, &allocInfo,
                                 &mBuffer, &mAllocation, &allocInfoOut);
    }
    VK_CHECK(result);
    mMappedData = allocInfoOut.pMappedData;
}

VkVertexBuffer::VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data,
                               u32 count, const std::string &debugName)
    : VkBuffer(
          core, sizeof(Vertex) * count,
          VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
              VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
          0, 0, 0, nullptr, debugName),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(Vertex) * count;

    VkBuffer stagingBuffer(
        core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, debugName + "_staging");

    void *mappedData = stagingBuffer.GetMappedData();
    if (mappedData) {
        memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    }

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkVertexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    ::VkBuffer vertexBuffers[] = {mBuffer};
    VkDeviceSize offsets[] = {0};

    vkCmdBindVertexBuffers(vkCommandBuffer->GetCommandBuffer(), 0, 1,
                           vertexBuffers, offsets);
}

void VkVertexBuffer::Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          uint32_t instanceCount, uint32_t firstVertex,
                          uint32_t firstInstance) const {
    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    vkCmdDraw(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
              firstVertex, firstInstance);
}

VkIndexBuffer::VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data,
                             u32 count, const std::string &debugName)
    : VkBuffer(
          core, sizeof(u32) * count,
          VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
              VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
          0, 0, 0, nullptr, debugName),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(u32) * count;

    VkBuffer stagingBuffer(
        core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, debugName + "_staging");

    void *mappedData = stagingBuffer.GetMappedData();
    if (mappedData) {
        memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    }

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkIndexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    vkCmdBindIndexBuffer(vkCommandBuffer->GetCommandBuffer(), mBuffer, 0,
                         VK_INDEX_TYPE_UINT32);
}

void VkIndexBuffer::DrawIndexed(
    const std::shared_ptr<CommandBuffer> &commandBuffer, u32 instanceCount,
    u32 firstIndex, u32 vertexOffset, u32 firstInstance) const {
    auto vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);

    vkCmdDrawIndexed(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
                     firstIndex, vertexOffset, firstInstance);
}

VkUniformBuffer::VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size,
                                 MemoryPool *pool, const std::string &debugName)
    : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
               VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
               0, 0, ResolveHostPool(pool, debugName), debugName) {}

VkUniformBuffer::VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data,
                                 u32 size, MemoryPool *pool,
                                 const std::string &debugName)
    : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
               VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
               0, 0, ResolveHostPool(pool, debugName), debugName) {
    Update(data, size);
}

void VkUniformBuffer::Update(const void *data, u32 size) {
    memcpy(mMappedData, data, static_cast<size_t>(size));
    vmaFlushAllocation(mCore->GetAllocator(), mAllocation, 0, size);
}

VkStorageBuffer::VkStorageBuffer(std::shared_ptr<VkCore> core, u32 size,
                                 MemoryPool *pool, const std::string &debugName)
    : VkBuffer(
          core, size,
          VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
              VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
              VK_BUFFER_USAGE_TRANSFER_DST_BIT |
              VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
          StorageAllocationFlags(pool), 0, 0,
          dynamic_cast<VkMemoryPool *>(pool), debugName) {}

VkStorageBuffer::VkStorageBuffer(std::shared_ptr<VkCore> core, const void *data,
                                 u32 size, MemoryPool *pool,
                                 const std::string &debugName)
    : VkBuffer(
          core, size,
          VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
              VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
              VK_BUFFER_USAGE_TRANSFER_DST_BIT |
              VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
          StorageAllocationFlags(pool), 0, 0,
          dynamic_cast<VkMemoryPool *>(pool), debugName) {
    Update(data, 0, size);
}

void VkStorageBuffer::Update(const void *data, u32 offset, u32 size) {
    if (mMappedData != nullptr) {
        memcpy(static_cast<u8 *>(mMappedData) + offset, data,
               static_cast<size_t>(size));
        vmaFlushAllocation(mCore->GetAllocator(), mAllocation, offset, size);
        return;
    }

    // Device-local pooled buffer: upload through a staging transfer.
    VkBuffer stagingBuffer(
        mCore, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, "VkStorageBuffer_staging");

    memcpy(stagingBuffer.GetMappedData(), data, static_cast<size_t>(size));

    CopyBuffer(mCore, stagingBuffer.GetBuffer(), mBuffer, size, 0, offset);
}

void VkStorageBuffer::Invalidate() const {
    if (mMappedData == nullptr) {
        return;
    }

    vmaInvalidateAllocation(mCore->GetAllocator(), mAllocation, 0,
                            VK_WHOLE_SIZE);
}

void VkStorageBuffer::CopyTo(const StorageBufferImpl *dst, u32 srcOffset,
                             u32 dstOffset, u32 size) const {
    auto *vkDst = static_cast<const VkStorageBuffer *>(dst);

    CopyBuffer(mCore, mBuffer, vkDst->GetBuffer(), size, srcOffset, dstOffset);
}

VkIndirectBuffer::VkIndirectBuffer(std::shared_ptr<VkCore> core, u32 size,
                                   MemoryPool *pool,
                                   const std::string &debugName)
    : VkBuffer(core, size,
               VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
                   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                   VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
               VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
               0, 0, ResolveHostPool(pool, debugName), debugName) {}

VkIndirectBuffer::VkIndirectBuffer(std::shared_ptr<VkCore> core,
                                   const void *data, u32 size, MemoryPool *pool,
                                   const std::string &debugName)
    : VkBuffer(core, size,
               VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
                   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                   VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
               VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
               0, 0, ResolveHostPool(pool, debugName), debugName) {
    Update(data, 0, size);
}

void VkIndirectBuffer::Update(const void *data, u32 offset, u32 size) {
    if (offset + size > mSize) {
        LOG_ERROR("Indirect buffer update out of bounds (offset {}, size {}, "
                  "capacity {})",
                  offset, size, mSize);
        return;
    }
    memcpy(static_cast<u8 *>(mMappedData) + offset, data,
           static_cast<size_t>(size));
    vmaFlushAllocation(mCore->GetAllocator(), mAllocation, offset, size);
}
} // namespace SnowEngine::Vulkan