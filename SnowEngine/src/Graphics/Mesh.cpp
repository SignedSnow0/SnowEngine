#include "Mesh.h"

#include "Core/Application.h"

namespace SnowEngine {
Mesh::Mesh(const Vertex *vertices, size_t vertexCount) {
    VkCore *vkCore = Application::Get()->GraphicsCore();

    mVertexBuffer = new VkVertexBuffer(vkCore, vertices, vertexCount);
}

Mesh::Mesh(const Vertex *vertices, size_t vertexCount, const uint32_t *indices,
           size_t indexCount) {
    VkCore *vkCore = Application::Get()->GraphicsCore();

    mVertexBuffer = new VkVertexBuffer(vkCore, vertices, vertexCount);
    mIndexBuffer = new VkIndexBuffer(vkCore, indices, indexCount);
}

Mesh::~Mesh() {
    delete mVertexBuffer;
    delete mIndexBuffer;
}

void Mesh::Draw(VkCommandBuffer *commandBuffer) const {
    if (mIndexBuffer) {
        commandBuffer->DrawIndexed(mVertexBuffer, mIndexBuffer);
    } else {
        commandBuffer->Draw(mVertexBuffer);
    }
}
} // namespace SnowEngine