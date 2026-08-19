#pragma once

#include <cstdint>
#include <memory>

#include "Graphics/Buffers.hpp"
#include "RHI/VkVertex.hpp"

namespace SnowEngine {
class Mesh {
public:
    Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount);
    Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount,
         const uint32_t *indices, uint32_t indexCount);

    void Bind(std::shared_ptr<CommandBuffer> commandBuffer) const;
    void Draw(std::shared_ptr<CommandBuffer> commandBuffer) const;

private:
    std::shared_ptr<VertexBuffer> mVertexBuffer;
    std::shared_ptr<IndexBuffer> mIndexBuffer{nullptr};
};
} // namespace SnowEngine