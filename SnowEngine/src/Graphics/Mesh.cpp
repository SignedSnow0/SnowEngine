#include "Mesh.h"

#include "Core/Application.h"

namespace SnowEngine {
Mesh::Mesh(const Vertex *vertices, uint32_t vertexCount) {
    std::shared_ptr<VkCore> vkCore = Application::Get()->GraphicsCore();

    mVertexBuffer =
        std::make_shared<VkVertexBuffer>(vkCore, vertices, vertexCount);
}

Mesh::Mesh(const Vertex *vertices, uint32_t vertexCount,
           const uint32_t *indices, uint32_t indexCount) {
    std::shared_ptr<VkCore> vkCore = Application::Get()->GraphicsCore();

    mVertexBuffer =
        std::make_shared<VkVertexBuffer>(vkCore, vertices, vertexCount);
    mIndexBuffer = std::make_shared<VkIndexBuffer>(vkCore, indices, indexCount);
}

void Mesh::Bind(VkCommandBuffer *commandBuffer) const {
    commandBuffer->BindVertexBuffer(mVertexBuffer.get());
    if (mIndexBuffer) {
        commandBuffer->BindIndexBuffer(mIndexBuffer.get());
    }
}

void Mesh::Draw(VkCommandBuffer *commandBuffer) const {
    if (mIndexBuffer) {
        commandBuffer->DrawIndexed(mVertexBuffer.get(), mIndexBuffer.get());
    } else {
        commandBuffer->Draw(mVertexBuffer.get());
    }
}
} // namespace SnowEngine