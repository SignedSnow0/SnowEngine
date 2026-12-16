#pragma once

#include <array>
#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
struct Vertex;
class Pipeline;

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

struct TaskCameraData {
    mat4 ViewProj;
    std::array<vec4, 6> FrustumPlanes;
};

class Mesh {
public:
    Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
         u32 indexCount, const Pipeline *pipeline);

    u32 GetMeshletCount() const;
    /** Sum of vertexCount over every meshlet of the mesh. */
    u32 GetMeshletVertexCount() const;
    u32 GetVertexCount() const;
    u32 GetIndexCount() const;
    u32 GetMeshIndex() const { return mMeshIndex; }

    /** Enclosing bounding sphere in object space (xyz = center, w = radius).
     *  Union of all meshlet bounds; used for entity-level GPU culling. */
    vec4 GetBounds() const { return mBounds; }

    std::shared_ptr<StorageBuffer<Vertex>> GetVertexBuffer() const;
    std::shared_ptr<StorageBuffer<u32>> GetIndexBuffer() const;

private:
    u32 mMeshIndex{0};
    vec4 mBounds{0.0f, 0.0f, 0.0f, 0.0f};
};
} // namespace SnowEngine