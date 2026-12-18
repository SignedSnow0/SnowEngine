#include "Buffers.hpp"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
VertexBuffer *VertexBuffer::Create(const Vertex *data, u32 count,
                                   const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateVertexBuffer(
        data, count, debugName);
}

IndexBuffer *IndexBuffer::Create(const uint32_t *data, u32 count,
                                 const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateIndexBuffer(
        data, count, debugName);
}

std::unique_ptr<UniformBufferImpl>
UniformBufferImpl::Create(const void *data, u64 size, MemoryPool *pool,
                          const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateUniformBuffer(
        data, size, pool, debugName);
}

std::unique_ptr<StorageBufferImpl>
StorageBufferImpl::Create(u32 size, MemoryPool *pool,
                          const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateStorageBuffer(
        size, pool, debugName);
}

std::unique_ptr<StorageBufferImpl>
StorageBufferImpl::Create(const void *data, u32 size, MemoryPool *pool,
                          const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateStorageBuffer(
        data, size, pool, debugName);
}

std::unique_ptr<IndirectBufferImpl>
IndirectBufferImpl::Create(u32 size, MemoryPool *pool,
                           const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateIndirectBuffer(
        size, pool, debugName);
}

std::unique_ptr<IndirectBufferImpl>
IndirectBufferImpl::Create(const void *data, u32 size, MemoryPool *pool,
                           const std::string &debugName) {
    return Application::Get()->GetRenderDevice()->CreateIndirectBuffer(
        data, size, pool, debugName);
}
} // namespace SnowEngine
