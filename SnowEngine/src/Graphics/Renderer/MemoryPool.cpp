#include "MemoryPool.h"

#include "Core/Application.h"
#include "Core/Logger.h"
#include "RHI/VkImage.h"
#include "RHI/VkMemoryPool.h"

namespace SnowEngine {
std::shared_ptr<MemoryPool> MemoryPool::CreateDynamic(u64 blockSize) {
    auto core = Application::Get()->GetGraphicsCore();

    return Vulkan::VkMemoryPool::CreateDynamic(
        core, static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<MemoryPool> MemoryPool::CreateStatic(u64 blockSize) {
    auto core = Application::Get()->GetGraphicsCore();

    return Vulkan::VkMemoryPool::CreateStatic(
        core, static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<MemoryPool> MemoryPool::CreateStaticImage(u64 blockSize) {
    auto core = Application::Get()->GetGraphicsCore();

    return Vulkan::VkMemoryPool::CreateStaticImage(
        core, static_cast<VkDeviceSize>(blockSize));
}

std::shared_ptr<VirtualBuffer>
VirtualBuffer::Create(const std::shared_ptr<MemoryPool> &pool, u64 capacity,
                      const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();
    auto vkPool = std::dynamic_pointer_cast<Vulkan::VkMemoryPool>(pool);
    if (!vkPool) {
        LOG_ERROR("PoolBuffer::Create requires a valid memory pool.");
        return nullptr;
    }

    // Mirror the default usage of the matching pool flavor so that the buffer
    // stays compatible with the memory type the pool was probed for.
    VkBufferUsageFlags usageFlags =
        vkPool->IsDynamic() ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                  VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
                            : VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

    return std::make_shared<Vulkan::VkVirtualBuffer>(
        core, std::move(vkPool), static_cast<VkDeviceSize>(capacity),
        usageFlags, debugName);
}

std::shared_ptr<ImageHeap>
ImageHeap::Create(u64 size, const std::shared_ptr<MemoryPool> &pool,
                  u32 memoryTypeBits) {
    auto core = Application::Get()->GetGraphicsCore();
    auto vkPool = std::dynamic_pointer_cast<Vulkan::VkMemoryPool>(pool);

    return Vulkan::VkImageHeap::Create(core, static_cast<VkDeviceSize>(size),
                                       std::move(vkPool), memoryTypeBits);
}
} // namespace SnowEngine
