#pragma once

#include <memory>
#include <optional>
#include <unordered_map>

#include <vk_mem_alloc.h>

#include "Core/Types.h"
#include "Graphics/Renderer/MemoryPool.h"

namespace SnowEngine::Vulkan {
class VkCore;

/**
 * Vulkan implementation of SnowEngine::MemoryPool. Wraps a VMA pool that
 * allocations (buffers, images, virtual buffer regions) can be carved out of.
 */
class VkMemoryPool : public MemoryPool {
public:
    /**
     * @brief Creates a host-visible, persistently mapped dynamic pool.
     *
     * @param core The Vulkan core.
     * @param blockSize The size of each memory block in bytes.
     * @param usageFlags The buffer usage flags supported by the pool.
     * @return std::shared_ptr<VkMemoryPool> The created pool.
     */
    static std::shared_ptr<VkMemoryPool>
    CreateDynamic(std::shared_ptr<VkCore> core, VkDeviceSize blockSize,
                  VkBufferUsageFlags usageFlags =
                      VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                      VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);
    /**
     * @brief Creates a device-local static pool for buffers.
     *
     * @param core The Vulkan core.
     * @param blockSize The size of each memory block in bytes.
     * @param usageFlags The buffer usage flags supported by the pool.
     * @return std::shared_ptr<VkMemoryPool> The created pool.
     */
    static std::shared_ptr<VkMemoryPool> CreateStatic(
        std::shared_ptr<VkCore> core,
        VkDeviceSize blockSize = 256ULL * 1024 * 1024,
        VkBufferUsageFlags usageFlags =
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT |
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);
    /**
     * @brief Creates a device-local static pool tuned for images.
     *
     * @param core The Vulkan core.
     * @param blockSize The size of each memory block in bytes.
     * @param usageFlags The image usage flags supported by the pool.
     * @return std::shared_ptr<VkMemoryPool> The created image pool.
     */
    static std::shared_ptr<VkMemoryPool> CreateStaticImage(
        std::shared_ptr<VkCore> core,
        VkDeviceSize blockSize = 256ULL * 1024 * 1024,
        VkImageUsageFlags usageFlags = VK_IMAGE_USAGE_SAMPLED_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_SRC_BIT);

    /** @brief Destroys the VMA pool. */
    ~VkMemoryPool() override;

    VkMemoryPool(const VkMemoryPool &) = delete;
    VkMemoryPool &operator=(const VkMemoryPool &) = delete;

    /**
     * @brief Gets the VMA pool handle.
     *
     * @return VmaPool The pool handle.
     */
    VmaPool GetPool() const { return mPool; }
    /**
     * @brief Checks whether the pool is host-visible and linear-allocated.
     *
     * @return b8 True for a dynamic pool.
     */
    b8 IsDynamic() const { return mIsDynamic; }
    /**
     * @brief Gets the Vulkan memory type index served by the pool.
     *
     * @return u32 The memory type index.
     */
    u32 GetMemoryType() const override { return mMemoryType; }

private:
    VkMemoryPool(std::shared_ptr<VkCore> core,
                 const VmaPoolCreateInfo &poolInfo, bool isDynamic,
                 const char *debugName = nullptr);

    std::shared_ptr<VkCore> mCore;
    VmaPool mPool{VK_NULL_HANDLE};
    u32 mMemoryType{0};
    b8 mIsDynamic{false};
};

/**
 * Vulkan implementation of SnowEngine::PoolBuffer: one buffer allocated from
 * a memory pool plus a virtual block that hands out sub-allocations.
 */
class VkVirtualBuffer : public VirtualBuffer {
public:
    /**
     * @brief Creates a virtual buffer from a memory pool.
     *
     * @param core The Vulkan core.
     * @param pool The pool to allocate from.
     * @param capacity The buffer capacity in bytes.
     * @param usageFlags The buffer usage flags.
     * @param debugName An optional debug name.
     */
    VkVirtualBuffer(std::shared_ptr<VkCore> core,
                    std::shared_ptr<VkMemoryPool> pool, VkDeviceSize capacity,
                    VkBufferUsageFlags usageFlags,
                    const std::string &debugName = "");
    /** @brief Releases the virtual buffer and its VMA allocation. */
    ~VkVirtualBuffer() override;

    VkVirtualBuffer(const VkVirtualBuffer &) = delete;
    VkVirtualBuffer &operator=(const VkVirtualBuffer &) = delete;

    /**
     * @brief Reserves a sub-allocation from the virtual block.
     *
     * @param size The requested size in bytes.
     * @param alignment The requested alignment in bytes; 0 uses the default.
     * @return std::optional<Slice> The reserved slice, or std::nullopt if full.
     */
    std::optional<Slice> Allocate(u64 size, u64 alignment = 0) override;
    /**
     * @brief Frees a previously reserved region.
     *
     * @param slice The region to free.
     */
    void Free(const Slice &slice) override;

    /**
     * @brief Uploads data into a slice of the virtual buffer.
     *
     * @param slice The destination slice.
     * @param data Pointer to the source data.
     * @param size The number of bytes to upload.
     * @param offset The byte offset into the slice.
     */
    void Upload(const Slice &slice, const void *data, u64 size,
                u64 offset = 0) override;
    /**
     * @brief Uploads multiple regions into the virtual buffer in one batch.
     *
     * @param regions The regions to upload.
     * @param regionCount The number of regions.
     */
    void UploadBatch(const UploadRegion *regions, u32 regionCount) override;

    /**
     * @brief Gets the GPU device address at an offset into the buffer.
     *
     * @param offset The byte offset into the buffer.
     * @return u64 The device address.
     */
    u64 GetDeviceAddress(u64 offset = 0) const override;
    /**
     * @brief Gets the persistently mapped CPU pointer, if host-visible.
     *
     * @return void* The mapped data pointer, or nullptr.
     */
    void *GetMappedData() override;

    /**
     * @brief Gets the underlying Vulkan buffer handle.
     *
     * @return ::VkBuffer The buffer handle.
     */
    ::VkBuffer GetBuffer() const { return mBuffer; }
    /**
     * @brief Gets the VMA allocation backing the virtual buffer.
     *
     * @return VmaAllocation The allocation handle.
     */
    VmaAllocation GetAllocation() const { return mAllocation; }

private:
    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkMemoryPool> mPool;
    ::VkBuffer mBuffer{VK_NULL_HANDLE};
    VmaAllocation mAllocation{VK_NULL_HANDLE};
    VkDeviceAddress mDeviceAddress{0};
    VmaVirtualBlock mVirtualBlock{VK_NULL_HANDLE};
    void *mMappedData{nullptr};

    // Virtual allocations keyed by their offset so slices can be freed through
    // the backend-agnostic Free(Slice) API.
    std::unordered_map<u64, VmaVirtualAllocation> mSliceAllocations;
};

} // namespace SnowEngine::Vulkan
