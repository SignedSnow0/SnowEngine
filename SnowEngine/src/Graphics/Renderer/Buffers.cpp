#include "Buffers.hpp"

#include "Core/Application.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
VertexBuffer *VertexBuffer::Create(const Vertex *data, u32 count,
                                   const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkVertexBuffer(core, data, count, debugName);
}

IndexBuffer *IndexBuffer::Create(const uint32_t *data, u32 count,
                                 const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkIndexBuffer(core, data, count, debugName);
}

std::unique_ptr<UniformBufferImpl>
UniformBufferImpl::Create(const void *data, u64 size, MemoryPool *pool,
                          const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();
    if (data == nullptr) {
        return std::make_unique<Vulkan::VkUniformBuffer>(
            core, static_cast<uint32_t>(size), pool, debugName);
    }

    return std::make_unique<Vulkan::VkUniformBuffer>(
        core, data, static_cast<uint32_t>(size), pool, debugName);
}

std::unique_ptr<StorageBufferImpl>
StorageBufferImpl::Create(u32 size, MemoryPool *pool,
                          const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkStorageBuffer>(core, size, pool,
                                                     debugName);
}

std::unique_ptr<StorageBufferImpl>
StorageBufferImpl::Create(const void *data, u32 size, MemoryPool *pool,
                          const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkStorageBuffer>(
        core, data, static_cast<u32>(size), pool, debugName);
}

std::unique_ptr<IndirectBufferImpl>
IndirectBufferImpl::Create(u32 size, MemoryPool *pool,
                           const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkIndirectBuffer>(core, size, pool,
                                                      debugName);
}

std::unique_ptr<IndirectBufferImpl>
IndirectBufferImpl::Create(const void *data, u32 size, MemoryPool *pool,
                           const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkIndirectBuffer>(
        core, data, static_cast<u32>(size), pool, debugName);
}

} // namespace SnowEngine