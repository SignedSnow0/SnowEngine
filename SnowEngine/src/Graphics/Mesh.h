#pragma once

#include <cstdint>
#include <memory>

namespace SnowEngine {
namespace Vulkan {
struct Vertex;
class VkVertexBuffer;
class VkIndexBuffer;
class VkCommandBuffer;
} // namespace Vulkan

class Mesh {
public:
    Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount);
    Mesh(const Vulkan::Vertex *vertices, uint32_t vertexCount,
         const uint32_t *indices, uint32_t indexCount);

    void Bind(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const;
    void Draw(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const;

private:
    std::shared_ptr<Vulkan::VkVertexBuffer> mVertexBuffer;
    std::shared_ptr<Vulkan::VkIndexBuffer> mIndexBuffer{nullptr};
};
} // namespace SnowEngine