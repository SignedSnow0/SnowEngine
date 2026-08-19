#include "Buffers.hpp"

#include "Core/Application.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkCore.h"

namespace SnowEngine {
VertexBuffer *VertexBuffer::Create(const Vulkan::Vertex *data, uint32_t count) {
    std::shared_ptr<Vulkan::VkCore> core =
        Application::Get()->GetGraphicsCore();
    return new Vulkan::VkVertexBuffer(core, data, count);
}

IndexBuffer *IndexBuffer::Create(const uint32_t *data, uint32_t count) {
    std::shared_ptr<Vulkan::VkCore> core =
        Application::Get()->GetGraphicsCore();
    return new Vulkan::VkIndexBuffer(core, data, count);
}

std::unique_ptr<UniformBufferImpl> UniformBufferImpl::Create(const void *data,
                                                             u64 size) {
    std::shared_ptr<Vulkan::VkCore> core =
        Application::Get()->GetGraphicsCore();
    if (data == nullptr) {
        return std::make_unique<Vulkan::VkUniformBuffer>(
            core, static_cast<uint32_t>(size));
    }
    return std::make_unique<Vulkan::VkUniformBuffer>(
        core, data, static_cast<uint32_t>(size));
}
} // namespace SnowEngine