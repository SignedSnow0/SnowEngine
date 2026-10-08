#include "Buffers.hpp"

#include "Core/Application.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
VertexBuffer *VertexBuffer::Create(const Vertex *data, u32 count) {
    auto core = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkVertexBuffer(core, data, count);
}

IndexBuffer *IndexBuffer::Create(const uint32_t *data, u32 count) {
    auto core = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkIndexBuffer(core, data, count);
}

std::unique_ptr<UniformBufferImpl> UniformBufferImpl::Create(const void *data,
                                                             u64 size) {
    auto core = Application::Get()->GetGraphicsCore();
    if (data == nullptr) {
        return std::make_unique<Vulkan::VkUniformBuffer>(
            core, static_cast<uint32_t>(size));
    }

    return std::make_unique<Vulkan::VkUniformBuffer>(
        core, data, static_cast<uint32_t>(size));
}

std::unique_ptr<StorageBufferImpl> StorageBufferImpl::Create(u32 size) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkStorageBuffer>(core, size);
}

std::unique_ptr<StorageBufferImpl> StorageBufferImpl::Create(const void *data,
                                                             u32 size) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkStorageBuffer>(
        core, data, static_cast<uint32_t>(size));
}

std::unique_ptr<IndirectBufferImpl> IndirectBufferImpl::Create(u32 size) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkIndirectBuffer>(core, size);
}

std::unique_ptr<IndirectBufferImpl> IndirectBufferImpl::Create(const void *data,
                                                               u32 size) {
    auto core = Application::Get()->GetGraphicsCore();

    return std::make_unique<Vulkan::VkIndirectBuffer>(
        core, data, static_cast<uint32_t>(size));
}

} // namespace SnowEngine