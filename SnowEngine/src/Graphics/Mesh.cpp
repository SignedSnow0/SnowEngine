#include "Mesh.h"

#include <limits>
#include <meshoptimizer.h>

#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {

struct MeshletData {
    std::vector<Meshlet> meshlets;
    std::vector<MeshletBound> bounds;
    std::vector<u32> vertices;
    std::vector<u8> triangles;
};

MeshletData OptimizeMesh(Vertex *vertices, u32 vertexCount, u32 *indices,
                         u32 indexCount) {
    static constexpr u32 MAX_VERTICES = 64;
    static constexpr u32 MAX_TRIANGLES = 124;
    static constexpr f32 CONE_WEIGHT = 0.0f;

    u64 maxMeshlets =
        meshopt_buildMeshletsBound(indexCount, MAX_VERTICES, MAX_TRIANGLES);
    std::vector<meshopt_Meshlet> meshlets(maxMeshlets);
    std::vector<u32> meshletVertices(indexCount * MAX_VERTICES);
    std::vector<u8> meshletTriangles(indexCount * MAX_TRIANGLES * 3);

    u64 meshletCount = meshopt_buildMeshlets(
        meshlets.data(), meshletVertices.data(), meshletTriangles.data(),
        indices, indexCount, glm::value_ptr(vertices[0].Position), vertexCount,
        sizeof(Vertex), MAX_VERTICES, MAX_TRIANGLES, CONE_WEIGHT);

    MeshletData result;
    result.meshlets.resize(meshletCount);
    result.bounds.resize(meshletCount);
    for (u32 i = 0; i < meshletCount; i++) {
        result.meshlets[i] = Meshlet{
            .vertexOffset = meshlets[i].vertex_offset,
            .triangleOffset = meshlets[i].triangle_offset,
            .vertexCount = meshlets[i].vertex_count,
            .triangleCount = meshlets[i].triangle_count,
        };

        meshopt_Bounds bounds = meshopt_computeMeshletBounds(
            &meshletVertices[meshlets[i].vertex_offset],
            &meshletTriangles[meshlets[i].triangle_offset],
            meshlets[i].triangle_count, glm::value_ptr(vertices[0].Position),
            vertexCount, sizeof(Vertex));

        result.bounds[i] = MeshletBound{
            .center =
                vec3(bounds.center[0], bounds.center[1], bounds.center[2]),
            .radius = bounds.radius,
        };
    }

    if (meshletCount > 0) {
        const meshopt_Meshlet &last = meshlets[meshletCount - 1];

        u32 totalVertices = last.vertex_offset + last.vertex_count;
        result.vertices.assign(meshletVertices.begin(),
                               meshletVertices.begin() + totalVertices);

        u32 totalTriangleIndices =
            last.triangle_offset + last.triangle_count * 3;

        u32 alignedTriangleBytes = (totalTriangleIndices + 3) & ~3;

        result.triangles.assign(meshletTriangles.begin(),
                                meshletTriangles.begin() +
                                    alignedTriangleBytes);
    }

    return result;
}

Mesh::Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
           u32 indexCount, const Pipeline *pipeline) {
    (void)pipeline;

    MeshletData meshletData =
        OptimizeMesh(const_cast<Vertex *>(vertices), vertexCount,
                     const_cast<u32 *>(indices), indexCount);

    // Union of the meshlet bounding spheres: the enclosing sphere of their
    // axis-aligned extent, used for entity-level frustum culling.
    if (!meshletData.bounds.empty()) {
        vec3 bMin(std::numeric_limits<f32>::max());
        vec3 bMax(std::numeric_limits<f32>::lowest());
        for (const MeshletBound &bound : meshletData.bounds) {
            bMin = glm::min(bMin, bound.center - bound.radius);
            bMax = glm::max(bMax, bound.center + bound.radius);
        }
        mBounds = vec4((bMin + bMax) * 0.5f, glm::length(bMax - bMin) * 0.5f);
    }

    auto geometryPool = MeshManager::Get().GetGeometryPool();

    auto vertexBuffer =
        std::shared_ptr<StorageBuffer<Vertex>>(StorageBuffer<Vertex>::Create(
            vertices, vertexCount, geometryPool, "VertexBuffer"));

    auto indexBuffer =
        std::shared_ptr<StorageBuffer<u32>>(StorageBuffer<u32>::Create(
            indices, indexCount, geometryPool, "IndexBuffer"));

    auto meshletBuffer =
        std::shared_ptr<StorageBuffer<Meshlet>>(StorageBuffer<Meshlet>::Create(
            meshletData.meshlets.data(),
            static_cast<u32>(meshletData.meshlets.size()), geometryPool,
            "MeshletBuffer"));

    auto meshletVertexBuffer =
        std::shared_ptr<StorageBuffer<u32>>(StorageBuffer<u32>::Create(
            meshletData.vertices.data(),
            static_cast<u32>(meshletData.vertices.size()), geometryPool,
            "MeshletVertexBuffer"));

    auto meshletTriangleBuffer =
        std::shared_ptr<StorageBuffer<u8>>(StorageBuffer<u8>::Create(
            meshletData.triangles.data(),
            static_cast<u32>(meshletData.triangles.size()), geometryPool,
            "MeshletTriangleBuffer"));

    auto meshletBoundsBuffer = std::shared_ptr<StorageBuffer<MeshletBound>>(
        StorageBuffer<MeshletBound>::Create(
            meshletData.bounds.data(),
            static_cast<u32>(meshletData.bounds.size()), geometryPool,
            "MeshletBoundsBuffer"));

    mMeshIndex = MeshManager::Get().RegisterMesh(
        vertexBuffer, indexBuffer, meshletBuffer, meshletVertexBuffer,
        meshletTriangleBuffer, meshletBoundsBuffer);
}

u32 Mesh::GetMeshletCount() const {
    return MeshManager::Get().GetMeshletCount(mMeshIndex);
}

u32 Mesh::GetMeshletVertexCount() const {
    return MeshManager::Get().GetMeshletVertexCount(mMeshIndex);
}

u32 Mesh::GetVertexCount() const {
    return MeshManager::Get().GetVertexCount(mMeshIndex);
}

u32 Mesh::GetIndexCount() const {
    return MeshManager::Get().GetIndexCount(mMeshIndex);
}

std::shared_ptr<StorageBuffer<Vertex>> Mesh::GetVertexBuffer() const {
    const MeshBuffers *buffers = MeshManager::Get().GetMeshBuffers(mMeshIndex);
    return buffers ? buffers->VertexBuffer : nullptr;
}

std::shared_ptr<StorageBuffer<u32>> Mesh::GetIndexBuffer() const {
    const MeshBuffers *buffers = MeshManager::Get().GetMeshBuffers(mMeshIndex);
    return buffers ? buffers->IndexBuffer : nullptr;
}
} // namespace SnowEngine