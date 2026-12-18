#pragma once

#include <memory>
#include <optional>
#include <unordered_map>

#include <vk_mem_alloc.h>
#include <volk.h>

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
    static std::shared_ptr<VkMemoryPool>
    CreateDynamic(std::shared_ptr<VkCore> core, VkDeviceSize blockSize,
                  VkBufferUsageFlags usageFlags =
                      VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                      VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);
    static std::shared_ptr<VkMemoryPool>
    CreateStatic(std::shared_ptr<VkCore> core,
                 VkDeviceSize blockSize = 256ULL * 1024 * 1024,
                 VkBufferUsageFlags usageFlags =
                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                     VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                     VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
                     VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT);
    static std::shared_ptr<VkMemoryPool> CreateStaticImage(
        std::shared_ptr<VkCore> core,
        VkDeviceSize blockSize = 256ULL * 1024 * 1024,
        VkImageUsageFlags usageFlags = VK_IMAGE_USAGE_SAMPLED_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_SRC_BIT);

    ~VkMemoryPool() override;

    VmaPool GetPool() const { return mPool; }
    b8 IsDynamic() const { return mIsDynamic; }
    u32 GetMemoryType() const override { return mMemoryType; }

private:
    VkMemoryPool(std::shared_ptr<VkCore> core,
                 const VmaPoolCreateInfo &poolInfo, bool isDynamic);

    std::shared_ptr<VkCore> mCore;
    VmaPool mPool;
    u32 mMemoryType{0};
    b8 mIsDynamic{false};
};

/**
 * Vulkan implementation of SnowEngine::PoolBuffer: one buffer allocated from
 * a memory pool plus a virtual block that hands out sub-allocations.
 */
class VkVirtualBuffer : public VirtualBuffer {
public:
    VkVirtualBuffer(std::shared_ptr<VkCore> core,
                    std::shared_ptr<VkMemoryPool> pool, VkDeviceSize capacity,
                    VkBufferUsageFlags usageFlags,
                    const std::string &debugName = "");
    ~VkVirtualBuffer() override;

    std::optional<Slice> Allocate(u64 size, u64 alignment = 0) override;
    void Free(const Slice &slice) override;

    void Upload(const Slice &slice, const void *data, u64 size,
                u64 offset = 0) override;
    void UploadBatch(const UploadRegion *regions, u32 regionCount) override;

    u64 GetDeviceAddress(u64 offset = 0) const override;
    void *GetMappedData() override;

    ::VkBuffer GetBuffer() const { return mBuffer; }
    VmaAllocation GetAllocation() const { return mAllocation; }

private:
    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkMemoryPool> mPool;
    ::VkBuffer mBuffer;
    VmaAllocation mAllocation;
    VkDeviceAddress mDeviceAddress;
    VmaVirtualBlock mVirtualBlock;
    void *mMappedData{nullptr};

    // Virtual allocations keyed by their offset so slices can be freed through
    // the backend-agnostic Free(Slice) API.
    std::unordered_map<u64, VmaVirtualAllocation> mSliceAllocations;
};

} // namespace SnowEngine::Vulkan
