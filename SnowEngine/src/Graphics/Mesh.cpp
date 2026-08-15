#include "Mesh.h"

#include "Core/Application.h"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkCore.h"

namespace SnowEngine {
Mesh::Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    mVertexBuffer =
        std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices, vertexCount);
}

Mesh::Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount,
           const uint32_t *indices, uint32_t indexCount) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    mVertexBuffer =
        std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices, vertexCount);
    mIndexBuffer =
        std::make_shared<Vulkan::VkIndexBuffer>(vkCore, indices, indexCount);
}

void Mesh::Bind(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const {
    mVertexBuffer->Bind(commandBuffer);
    if (mIndexBuffer) {
        mIndexBuffer->Bind(commandBuffer);
    }
}

void Mesh::Draw(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const {
    if (mIndexBuffer) {
        mIndexBuffer->DrawIndexed(commandBuffer);
    } else {
        mVertexBuffer->Draw(commandBuffer);
    }
}
} // namespace SnowEngine