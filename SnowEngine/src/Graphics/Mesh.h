#pragma once

#include <cstdint>
#include <memory>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "RHI/VkVertex.hpp"

namespace SnowEngine {
class Mesh {
public:
    Mesh(const Vulkan::Vertex *vertices, u32 vertexCount);
    Mesh(const Vulkan::Vertex *vertices, u32 vertexCount, const u32 *indices,
         u32 indexCount);

    void Bind(std::shared_ptr<CommandBuffer> commandBuffer) const;
    void Draw(std::shared_ptr<CommandBuffer> commandBuffer) const;

private:
    std::shared_ptr<VertexBuffer> mVertexBuffer;
    std::shared_ptr<IndexBuffer> mIndexBuffer{nullptr};
};
} // namespace SnowEngine