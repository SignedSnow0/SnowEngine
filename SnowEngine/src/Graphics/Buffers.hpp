#pragma once

#include <memory>

#include "Core/Types.h"
#include "Graphics/CommandBuffer.h"

#include "RHI/VkVertex.hpp"

namespace SnowEngine {
class VertexBuffer {
public:
    static VertexBuffer *Create(const Vulkan::Vertex *data, u32 count);
    virtual ~VertexBuffer() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      u32 instanceCount = 1, u32 firstVertex = 0,
                      u32 firstInstance = 0) const = 0;

protected:
    VertexBuffer() = default;
};

class IndexBuffer {
public:
    static IndexBuffer *Create(const uint32_t *data, u32 count);
    virtual ~IndexBuffer() = default;

    virtual void
    Bind(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;
    virtual void
    DrawIndexed(const std::shared_ptr<CommandBuffer> &commandBuffer,
                u32 instanceCount = 1, u32 firstIndex = 0, u32 vertexOffset = 0,
                u32 firstInstance = 0) const = 0;

protected:
    IndexBuffer() = default;
};

class UniformBufferImpl {
public:
    static std::unique_ptr<UniformBufferImpl> Create(const void *data,
                                                     u64 size);
    virtual ~UniformBufferImpl() = default;

    virtual void Update(const void *data, u64 size) = 0;

protected:
    UniformBufferImpl() = default;
};

template <typename T> class UniformBuffer {
public:
    static UniformBuffer<T> *Create(const T *data = nullptr) {
        auto impl = UniformBufferImpl::Create(data, sizeof(T));
        return new UniformBuffer<T>(std::move(impl));
    }

    virtual ~UniformBuffer() = default;

    virtual void Update(const T *data) { mImpl->Update(data, sizeof(T)); }

private:
    explicit UniformBuffer(std::unique_ptr<UniformBufferImpl> impl)
        : mImpl(std::move(impl)) {}

    std::unique_ptr<UniformBufferImpl> mImpl;

    friend class DescriptorSet;
};
} // namespace SnowEngine