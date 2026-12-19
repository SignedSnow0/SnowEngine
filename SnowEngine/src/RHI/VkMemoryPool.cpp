#include "VkMemoryPool.h"

#include <fstream>

#include "Core/Logger.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
std::shared_ptr<VkMemoryPool>
VkMemoryPool::CreateDynamic(std::shared_ptr<VkCore> core,
                            VkDeviceSize blockSize,
                            VkBufferUsageFlags usageFlags) {
    VkBufferCreateInfo sampleBuf{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 1024,
        .usage = usageFlags,
    };

    VmaAllocationCreateInfo sampleAlloc{
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                 VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };

    uint32_t memTypeIndex = 0;
    VK_CHECK(vmaFindMemoryTypeIndexForBufferInfo(
        core->GetAllocator(), &sampleBuf, &sampleAlloc, &memTypeIndex));

    VmaPoolCreateInfo poolInfo{
        .memoryTypeIndex = memTypeIndex,
        .flags = 0,
        .blockSize = blockSize,
        .minBlockCount = 0,
        .maxBlockCount = 0,
    };

    return std::shared_ptr<VkMemoryPool>(new VkMemoryPool(
        std::move(core), poolInfo, true, "VkMemoryPool_Dynamic"));
}

std::shared_ptr<VkMemoryPool>
VkMemoryPool::CreateStatic(std::shared_ptr<VkCore> core, VkDeviceSize blockSize,
                           VkBufferUsageFlags usageFlags) {
    VkBufferCreateInfo sampleBuf{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 1024,
        .usage = usageFlags,
    };

    VmaAllocationCreateInfo sampleAlloc{
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };

    uint32_t memTypeIndex = 0;
    VK_CHECK(vmaFindMemoryTypeIndexForBufferInfo(
        core->GetAllocator(), &sampleBuf, &sampleAlloc, &memTypeIndex));

    VmaPoolCreateInfo poolInfo{
        .memoryTypeIndex = memTypeIndex,
        .flags = 0,
        .blockSize = blockSize,
        .minBlockCount = 0,
        .maxBlockCount = 0,
    };

    return std::shared_ptr<VkMemoryPool>(new VkMemoryPool(
        std::move(core), poolInfo, false, "VkMemoryPool_Static"));
}

std::shared_ptr<VkMemoryPool>
VkMemoryPool::CreateStaticImage(std::shared_ptr<VkCore> core,
                                VkDeviceSize blockSize,
                                VkImageUsageFlags usageFlags) {
    VkImageCreateInfo sampleImg{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = {256, 256, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usageFlags,
    };

    VmaAllocationCreateInfo sampleAlloc{
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };

    u32 memTypeIndex = 0;
    VK_CHECK(vmaFindMemoryTypeIndexForImageInfo(
        core->GetAllocator(), &sampleImg, &sampleAlloc, &memTypeIndex));

    VmaPoolCreateInfo poolInfo{
        .memoryTypeIndex = memTypeIndex,
        .flags = 0,
        .blockSize = blockSize,
        .minBlockCount = 0,
        .maxBlockCount = 0,
    };

    return std::shared_ptr<VkMemoryPool>(new VkMemoryPool(
        std::move(core), poolInfo, false, "VkMemoryPool_StaticImage"));
}
VkMemoryPool::~VkMemoryPool() {
    if (!mCore || mCore->GetAllocator() == nullptr || mPool == VK_NULL_HANDLE) {
        return;
    }

    VmaStatistics stats{};
    vmaGetPoolStatistics(mCore->GetAllocator(), mPool, &stats);
    if (stats.allocationCount > 0) {
        const char *poolName = nullptr;
        vmaGetPoolName(mCore->GetAllocator(), mPool, &poolName);
        LOG_ERROR("VMA pool '{}' destroyed with {} unfreed allocation(s) "
                  "({} bytes) still alive",
                  poolName ? poolName : "unnamed", stats.allocationCount,
                  stats.allocationBytes);

        char *statsString = nullptr;
        vmaBuildStatsString(mCore->GetAllocator(), &statsString, VK_TRUE);
        if (statsString != nullptr) {
            constexpr const char *kDumpPath = "vma_pool_leak_dump.json";
            std::ofstream dumpFile(kDumpPath, std::ios::out | std::ios::trunc);
            if (dumpFile.is_open()) {
                dumpFile << statsString;
                LOG_ERROR("Wrote detailed VMA allocation map to '{}'",
                          kDumpPath);
            }
            vmaFreeStatsString(mCore->GetAllocator(), statsString);
        }
    }

    vmaDestroyPool(mCore->GetAllocator(), mPool);
    mPool = VK_NULL_HANDLE;
}

VkMemoryPool::VkMemoryPool(std::shared_ptr<VkCore> core,
                           const VmaPoolCreateInfo &poolInfo, bool isDynamic,
                           const char *debugName)
    : mCore(std::move(core)), mMemoryType(poolInfo.memoryTypeIndex),
      mIsDynamic(isDynamic) {
    VK_CHECK(vmaCreatePool(mCore->GetAllocator(), &poolInfo, &mPool));
    if (mPool != VK_NULL_HANDLE && debugName != nullptr) {
        vmaSetPoolName(mCore->GetAllocator(), mPool, debugName);
    }
}

VkVirtualBuffer::VkVirtualBuffer(std::shared_ptr<VkCore> core,
                                 std::shared_ptr<VkMemoryPool> pool,
                                 VkDeviceSize capacity,
                                 VkBufferUsageFlags usageFlags,
                                 const std::string &debugName)
    : mCore(core), mPool(pool) {
    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = capacity,
        .usage =
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT |
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | usageFlags,
    };

    VmaAllocationCreateInfo allocInfo{};
    if (mPool) {
        allocInfo.pool = mPool->GetPool();
        if (mPool->IsDynamic()) {
            allocInfo.flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT;
        }
    } else {
        allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }

    VmaAllocationInfo resultInfo{};
    VkResult result =
        vmaCreateBuffer(mCore->GetAllocator(), &bufferInfo, &allocInfo,
                        &mBuffer, &mAllocation, &resultInfo);
    if (result != VK_SUCCESS && mPool) {
        // The pool could not fit this buffer (for example the capacity is
        // larger than a pool block); retry with a dedicated allocation.
        LOG_WARNING("VkVirtualBuffer: pool allocation failed ({}), falling "
                    "back to dedicated memory.",
                    string_VkResult(result));
        allocInfo.pool = VK_NULL_HANDLE;
        allocInfo.flags =
            mPool->IsDynamic()
                ? (VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT)
                : 0;
        allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        mPool.reset();
        result = vmaCreateBuffer(mCore->GetAllocator(), &bufferInfo, &allocInfo,
                                 &mBuffer, &mAllocation, &resultInfo);
    }
    VK_CHECK(result);

    mMappedData = resultInfo.pMappedData;

    VkBufferDeviceAddressInfo addressInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
        .buffer = mBuffer,
    };
    mDeviceAddress = vkGetBufferDeviceAddress(mCore->GetDevice(), &addressInfo);

    VmaVirtualBlockCreateInfo virtualBlockInfo{
        .size = capacity,
    };
    VK_CHECK(vmaCreateVirtualBlock(&virtualBlockInfo, &mVirtualBlock));

    SetDebugName(mCore, VK_OBJECT_TYPE_BUFFER, (u64)mBuffer, debugName);
    if (mAllocation != VK_NULL_HANDLE) {
        vmaSetAllocationName(mCore->GetAllocator(), mAllocation,
                             debugName.empty() ? "VkVirtualBuffer (unnamed)"
                                               : debugName.c_str());
    }
}

VkVirtualBuffer::~VkVirtualBuffer() {
    if (mVirtualBlock != VK_NULL_HANDLE) {
        vmaClearVirtualBlock(mVirtualBlock);
        vmaDestroyVirtualBlock(mVirtualBlock);
        mVirtualBlock = VK_NULL_HANDLE;
    }
    if (mCore && mCore->GetAllocator() != nullptr &&
        mBuffer != VK_NULL_HANDLE) {
        vmaDestroyBuffer(mCore->GetAllocator(), mBuffer, mAllocation);
        mBuffer = VK_NULL_HANDLE;
        mAllocation = VK_NULL_HANDLE;
    }
}

std::optional<VirtualBuffer::Slice> VkVirtualBuffer::Allocate(u64 size,
                                                              u64 alignment) {
    VmaVirtualAllocationCreateInfo allocInfo{
        .size = static_cast<VkDeviceSize>(size),
        .alignment = static_cast<VkDeviceSize>(alignment),
        .flags = VMA_VIRTUAL_ALLOCATION_CREATE_STRATEGY_MIN_TIME_BIT,
    };

    VkDeviceSize offset;
    VmaVirtualAllocation allocation;
    VkResult result =
        vmaVirtualAllocate(mVirtualBlock, &allocInfo, &allocation, &offset);
    if (result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
        return std::nullopt;
    }

    VK_CHECK(result);
    mSliceAllocations[offset] = allocation;

    return Slice{offset, static_cast<u64>(size)};
}

void VkVirtualBuffer::Free(const Slice &slice) {
    auto it = mSliceAllocations.find(slice.Offset);
    if (it == mSliceAllocations.end()) {
        LOG_ERROR("Trying to free a pool buffer slice that was not allocated "
                  "from this buffer (offset {}).",
                  slice.Offset);
        return;
    }

    vmaVirtualFree(mVirtualBlock, it->second);
    mSliceAllocations.erase(it);
}

void VkVirtualBuffer::Upload(const Slice &slice, const void *data, u64 size,
                             u64 offset) {
    if (!data || offset >= slice.Size) {
        return;
    }
    const u64 remaining = slice.Size - offset;
    const u64 actualSize = (size == 0) ? remaining : std::min(size, remaining);
    if (actualSize == 0) {
        return;
    }

    if (mMappedData != nullptr) {
        std::memcpy(static_cast<uint8_t *>(mMappedData) + slice.Offset + offset,
                    data, static_cast<size_t>(actualSize));
        vmaFlushAllocation(mCore->GetAllocator(), mAllocation,
                           slice.Offset + offset, actualSize);
        return;
    }

    VkBuffer stagingBuffer(
        mCore, actualSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, "VkVirtualBuffer_staging");

    memcpy(stagingBuffer.GetMappedData(), data,
           static_cast<size_t>(actualSize));

    CopyBuffer(mCore, stagingBuffer.GetBuffer(), mBuffer, actualSize, 0,
               slice.Offset + offset);
}

void VkVirtualBuffer::UploadBatch(const UploadRegion *regions,
                                  u32 regionCount) {
    if (!regions || regionCount == 0) {
        return;
    }

    struct ResolvedCopy {
        const void *Data;
        u64 Size;
        u64 SrcOffset;
        u64 DstOffset;
    };

    std::vector<ResolvedCopy> resolved;
    resolved.reserve(regionCount);
    u64 totalStagingSize = 0;

    for (u32 i = 0; i < regionCount; ++i) {
        const UploadRegion &r = regions[i];
        if (!r.Data || r.DstOffset >= r.Target.Size) {
            continue;
        }
        const u64 remaining = r.Target.Size - r.DstOffset;
        const u64 actualSize =
            (r.Size == 0) ? remaining : std::min(r.Size, remaining);
        if (actualSize == 0) {
            continue;
        }
        totalStagingSize = (totalStagingSize + 15ull) & ~15ull;
        resolved.push_back(ResolvedCopy{
            .Data = r.Data,
            .Size = actualSize,
            .SrcOffset = totalStagingSize,
            .DstOffset = r.Target.Offset + r.DstOffset,
        });
        totalStagingSize += actualSize;
    }

    if (resolved.empty()) {
        return;
    }

    if (mMappedData != nullptr) {
        for (const auto &copy : resolved) {
            std::memcpy(static_cast<uint8_t *>(mMappedData) + copy.DstOffset,
                        copy.Data, static_cast<size_t>(copy.Size));
            vmaFlushAllocation(mCore->GetAllocator(), mAllocation,
                               copy.DstOffset, copy.Size);
        }
        return;
    }

    VkBuffer stagingBuffer(
        mCore, totalStagingSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        0, nullptr, "VkVirtualBuffer_batchStaging");

    auto *stagingBase = static_cast<uint8_t *>(stagingBuffer.GetMappedData());
    std::vector<VkBufferCopy> vkCopies;
    vkCopies.reserve(resolved.size());
    for (const auto &copy : resolved) {
        std::memcpy(stagingBase + copy.SrcOffset, copy.Data,
                    static_cast<size_t>(copy.Size));
        vkCopies.push_back(VkBufferCopy{
            .srcOffset = copy.SrcOffset,
            .dstOffset = copy.DstOffset,
            .size = copy.Size,
        });
    }

    mCore->SubmitInstantCommand([&](::VkCommandBuffer cmd) {
        vkCmdCopyBuffer(cmd, stagingBuffer.GetBuffer(), mBuffer,
                        static_cast<u32>(vkCopies.size()), vkCopies.data());
    });
}

u64 VkVirtualBuffer::GetDeviceAddress(u64 offset) const {
    return static_cast<u64>(mDeviceAddress) + offset;
}

void *VkVirtualBuffer::GetMappedData() { return mMappedData; }
} // namespace SnowEngine::Vulkan