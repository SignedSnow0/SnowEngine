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
    vec3 coneApex;
    f32 coneCutoff;
    vec3 coneAxis;
    f32 _pad{0.0f};
};
static_assert(sizeof(MeshletBound) == 48);

struct TaskCameraData {
    mat4 ViewProj;
    std::array<vec4, 6> FrustumPlanes;
    vec4 CameraPos{0.0f, 0.0f, 0.0f, 0.0f}; // w > 0.5 enables backface cone culling
};

/**
 * @brief CPU-side optimized geometry and meshlet streams produced off the main
 * thread (e.g. on JobSystem workers) before GPU mega-buffer registration.
 */
struct PreparedMeshData {
    std::vector<Vertex> Vertices;
    std::vector<u32> Indices;
    std::vector<Meshlet> Meshlets;
    std::vector<MeshletBound> MeshletBounds;
    std::vector<u32> MeshletVertices;
    std::vector<u8> MeshletTriangles;
    vec4 Bounds{0.0f, 0.0f, 0.0f, 0.0f};
};

class Mesh {
public:
    /** Thread-safe pure-CPU mesh optimization (vertex cache, overdraw, fetch,
     *  meshlet clustering, cone bounds, and enclosing sphere). */
    static PreparedMeshData BuildPreparedData(std::vector<Vertex> vertices,
                                              std::vector<u32> indices);

    Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
         u32 indexCount, const Pipeline *pipeline);
    explicit Mesh(const PreparedMeshData &prepared,
                  const Pipeline *pipeline = nullptr);
    ~Mesh();

    u32 GetMeshletCount() const;
    /** Sum of vertexCount over every meshlet of the mesh. */
    u32 GetMeshletVertexCount() const;
    u32 GetVertexCount() const;
    u32 GetIndexCount() const;
    u32 GetMeshIndex() const { return mMeshIndex; }

    /** Enclosing bounding sphere in object space (xyz = center, w = radius).
     *  Union of all meshlet bounds; used for entity-level GPU culling. */
    vec4 GetBounds() const { return mBounds; }

    u64 GetVertexDeviceAddress() const;
    u64 GetIndexDeviceAddress() const;

private:
    u32 mMeshIndex{0};
    vec4 mBounds{0.0f, 0.0f, 0.0f, 0.0f};
};
} // namespace SnowEngine