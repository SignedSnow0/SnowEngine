#pragma once

#include <array>
#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
struct Vertex;
class ICamera;
class CommandBuffer;
class Pipeline;
class DescriptorSet;

struct Meshlet {
    u32 vertexOffset;
    u32 triangleOffset;
    u32 vertexCount;
    u32 triangleCount;
};

struct MeshletBound {
    vec3 center;
    f32 radius;
};

class Mesh {
public:
    Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
         u32 indexCount, const Pipeline *pipeline);

    u32 GetMeshletCount() const { return mMeshletBuffer->GetCount(); }
    u32 GetVertexCount() const { return mVertexBuffer->GetCount(); }
    u32 GetIndexCount() const { return mIndexBuffer->GetCount(); }

    std::shared_ptr<StorageBuffer<Vertex>> GetVertexBuffer() const {
        return mVertexBuffer;
    }
    std::shared_ptr<StorageBuffer<u32>> GetIndexBuffer() const {
        return mIndexBuffer;
    }

    void Bind(std::shared_ptr<CommandBuffer> commandBuffer,
              const Pipeline *pipeline,
              const std::shared_ptr<ICamera> &camera) const;
    void Bind(std::shared_ptr<CommandBuffer> commandBuffer,
              const Pipeline *pipeline, const mat4 &view,
              const mat4 &projection) const;
    void Bind(std::shared_ptr<CommandBuffer> commandBuffer,
              const Pipeline *pipeline, const mat4 &viewProj) const;
    void Draw(std::shared_ptr<CommandBuffer> commandBuffer,
              const Pipeline *pipeline) const;

private:
    struct TaskCameraData {
        mat4 viewProj;
        std::array<vec4, 6> frustumPlanes;
    };

    std::shared_ptr<StorageBuffer<Vertex>> mVertexBuffer;
    std::shared_ptr<StorageBuffer<u32>> mIndexBuffer;
    std::shared_ptr<StorageBuffer<Meshlet>> mMeshletBuffer;
    std::shared_ptr<StorageBuffer<u32>> mMeshletVertexBuffer;
    std::shared_ptr<StorageBuffer<u8>> mMeshletTriangleBuffer;
    std::shared_ptr<StorageBuffer<MeshletBound>> mMeshletBoundsBuffer;

    std::shared_ptr<DescriptorSet> mMeshDescriptorSet;

    std::vector<std::shared_ptr<UniformBuffer<TaskCameraData>>>
        mTaskCameraUniforms;
};
} // namespace SnowEngine