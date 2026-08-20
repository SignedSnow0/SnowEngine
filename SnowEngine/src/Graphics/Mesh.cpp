#include "Mesh.h"

#include "Core/Application.h"

#include "RHI/VkBuffers.hpp"
#include "RHI/VkCore.h"

namespace SnowEngine {
Mesh::Mesh(const Vulkan::Vertex *vertices, u32 vertexCount) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    mVertexBuffer =
        std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices, vertexCount);
}

Mesh::Mesh(const Vulkan::Vertex *vertices, u32 vertexCount, const u32 *indices,
           u32 indexCount) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    mVertexBuffer =
        std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices, vertexCount);
    mIndexBuffer =
        std::make_shared<Vulkan::VkIndexBuffer>(vkCore, indices, indexCount);
}

void Mesh::Bind(std::shared_ptr<CommandBuffer> commandBuffer) const {
    mVertexBuffer->Bind(commandBuffer);
    if (mIndexBuffer) {
        mIndexBuffer->Bind(commandBuffer);
    }
}

void Mesh::Draw(std::shared_ptr<CommandBuffer> commandBuffer) const {
    if (mIndexBuffer) {
        mIndexBuffer->DrawIndexed(commandBuffer);
    } else {
        mVertexBuffer->Draw(commandBuffer);
    }
}
} // namespace SnowEngine