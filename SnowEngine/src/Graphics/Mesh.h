#pragma once

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkVertex.hpp"

namespace SnowEngine {
class Mesh {
public:
    Mesh(const Vertex *vertices, uint32_t vertexCount);
    Mesh(const Vertex *vertices, uint32_t vertexCount, const uint32_t *indices,
         uint32_t indexCount);

    void Bind(VkCommandBuffer *commandBuffer) const;
    void Draw(VkCommandBuffer *commandBuffer) const;

private:
    std::shared_ptr<VkVertexBuffer> mVertexBuffer;
    std::shared_ptr<VkIndexBuffer> mIndexBuffer{nullptr};
};
} // namespace SnowEngine