#pragma once

#include "RHI/VkBuffers.h"
#include "RHI/VkCommandBuffer.h"

namespace SnowEngine {
class Mesh {
public:
    Mesh(const Vertex *vertices, size_t vertexCount);
    Mesh(const Vertex *vertices, size_t vertexCount, const uint32_t *indices,
         size_t indexCount);
    ~Mesh();

    void Draw(VkCommandBuffer *commandBuffer) const;

private:
    VkVertexBuffer *mVertexBuffer;
    VkIndexBuffer *mIndexBuffer{nullptr};
};
} // namespace SnowEngine