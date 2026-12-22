#pragma once

#include <array>
#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
struct Vertex;
class Pipeline;

/**
 * @brief GPU-facing meshlet descriptor: offsets and counts into the meshlet
 * vertex and triangle streams.
 */
struct Meshlet {
    u32 vertexOffset;   ///< Offset into the meshlet vertex stream.
    u32 triangleOffset; ///< Offset into the meshlet triangle stream.
    u32 vertexCount;    ///< Number of vertices in the meshlet.
    u32 triangleCount;  ///< Number of triangles in the meshlet.
};

/**
 * @brief Bounding volume and normal-cone data for a meshlet, used for GPU
 * frustum and backface culling.
 */
struct alignas(16) MeshletBound {
    vec3 center;    ///< Bounding sphere center.
    f32 radius;     ///< Bounding sphere radius.
    vec3 coneApex;  ///< Apex of the normal cone.
    f32 coneCutoff; ///< Normal cone cutoff value.
    vec3 coneAxis;  ///< Axis of the normal cone.
    f32 _pad0{0.0f};
};
static_assert(sizeof(MeshletBound) == 48);

/**
 * @brief Camera data consumed by the meshlet task shader.
 */
struct TaskCameraData {
    mat4 ViewProj;                     ///< Combined view-projection matrix.
    std::array<vec4, 6> FrustumPlanes; ///< Frustum planes for culling.
    vec4 CameraPos{
        0.0f, 0.0f, 0.0f,
        0.0f}; ///< Camera position; w > 0.5 enables backface cone culling.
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

/**
 * @brief Handle to a mesh's GPU geometry registered with the MeshManager.
 */
class Mesh {
public:
    /**
     * @brief Thread-safe pure-CPU mesh optimization.
     *
     * Performs vertex cache, overdraw, and fetch optimization, meshlet
     * clustering, normal-cone bounds, and enclosing sphere computation.
     *
     * @param vertices The input vertex data.
     * @param indices The input index data.
     * @return PreparedMeshData The optimized geometry and meshlet streams.
     */
    static PreparedMeshData BuildPreparedData(std::vector<Vertex> vertices,
                                              std::vector<u32> indices);

    /**
     * @brief Creates and registers a mesh from raw vertex and index data.
     *
     * @param vertices Pointer to the vertex array.
     * @param vertexCount Number of vertices.
     * @param indices Pointer to the index array.
     * @param indexCount Number of indices.
     * @param pipeline The pipeline used to render the mesh.
     */
    Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
         u32 indexCount, const Pipeline *pipeline);
    /**
     * @brief Creates and registers a mesh from precomputed meshlet data.
     *
     * @param prepared The prepared geometry and meshlet streams.
     * @param pipeline The pipeline used to render the mesh.
     */
    explicit Mesh(const PreparedMeshData &prepared,
                  const Pipeline *pipeline = nullptr);
    /** @brief Releases mesh GPU resources. */
    ~Mesh();

    /**
     * @brief Gets the number of meshlets in the mesh.
     *
     * @return u32 The meshlet count.
     */
    u32 GetMeshletCount() const;
    /**
     * @brief Gets the total meshlet vertex count.
     *
     * @return u32 Sum of vertexCount over every meshlet of the mesh.
     */
    u32 GetMeshletVertexCount() const;
    /**
     * @brief Gets the number of vertices in the mesh.
     *
     * @return u32 The vertex count.
     */
    u32 GetVertexCount() const;
    /**
     * @brief Gets the number of indices in the mesh.
     *
     * @return u32 The index count.
     */
    u32 GetIndexCount() const;
    /**
     * @brief Gets the MeshManager index of the mesh.
     *
     * @return u32 The registered mesh index.
     */
    u32 GetMeshIndex() const { return mMeshIndex; }

    /**
     * @brief Gets the enclosing bounding sphere in object space.
     *
     * @return vec4 Bounding sphere (xyz = center, w = radius), the union of
     * all meshlet bounds; used for entity-level GPU culling.
     */
    vec4 GetBounds() const { return mBounds; }

    /**
     * @brief Gets the device address of the mesh's vertex buffer slice.
     *
     * @return u64 The GPU device address of the vertex data.
     */
    u64 GetVertexDeviceAddress() const;
    /**
     * @brief Gets the device address of the mesh's index buffer slice.
     *
     * @return u64 The GPU device address of the index data.
     */
    u64 GetIndexDeviceAddress() const;

    /**
     * @brief Gets the CPU-side vertex positions kept for emissive triangle
     * sampling.
     *
     * @return const std::vector<vec3>& The object-space vertex positions.
     */
    const std::vector<vec3> &GetCpuPositions() const { return mCpuPositions; }
    /**
     * @brief Gets the CPU-side index list kept for emissive triangle sampling.
     *
     * @return const std::vector<u32>& The triangle index list.
     */
    const std::vector<u32> &GetCpuIndices() const { return mCpuIndices; }

private:
    u32 mMeshIndex{0};
    vec4 mBounds{0.0f, 0.0f, 0.0f, 0.0f};
    std::vector<vec3> mCpuPositions;
    std::vector<u32> mCpuIndices;
};
} // namespace SnowEngine