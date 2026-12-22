#include "Mesh.h"

#include <limits>
#include <meshoptimizer.h>
#include <utility>

#include "Graphics/MeshManager.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {

PreparedMeshData Mesh::BuildPreparedData(std::vector<Vertex> vertices,
                                         std::vector<u32> indices) {
    static constexpr u32 MAX_VERTICES = 64;
    static constexpr u32 MAX_TRIANGLES = 124;
    static constexpr f32 CONE_WEIGHT = 0.25f;

    PreparedMeshData prepared;
    prepared.Vertices = std::move(vertices);
    prepared.Indices = std::move(indices);

    const u32 vertexCount = static_cast<u32>(prepared.Vertices.size());
    const u32 indexCount = static_cast<u32>(prepared.Indices.size());
    if (vertexCount == 0 || indexCount == 0) {
        return prepared;
    }

    // Optimize vertex cache, overdraw, and vertex fetch locality before
    // building meshlets so both rasterization and RT BLAS traversal benefit.
    meshopt_optimizeVertexCache(prepared.Indices.data(),
                                prepared.Indices.data(), indexCount,
                                vertexCount);
    meshopt_optimizeOverdraw(prepared.Indices.data(), prepared.Indices.data(),
                             indexCount,
                             glm::value_ptr(prepared.Vertices[0].Position),
                             vertexCount, sizeof(Vertex), 1.05f);
    meshopt_optimizeVertexFetch(
        prepared.Vertices.data(), prepared.Indices.data(), indexCount,
        prepared.Vertices.data(), vertexCount, sizeof(Vertex));

    const u64 maxMeshlets =
        meshopt_buildMeshletsBound(indexCount, MAX_VERTICES, MAX_TRIANGLES);
    std::vector<meshopt_Meshlet> meshlets(maxMeshlets);
    std::vector<u32> meshletVertices(maxMeshlets * MAX_VERTICES);
    std::vector<u8> meshletTriangles(maxMeshlets * MAX_TRIANGLES * 3);

    const u64 meshletCount = meshopt_buildMeshlets(
        meshlets.data(), meshletVertices.data(), meshletTriangles.data(),
        prepared.Indices.data(), indexCount,
        glm::value_ptr(prepared.Vertices[0].Position), vertexCount,
        sizeof(Vertex), MAX_VERTICES, MAX_TRIANGLES, CONE_WEIGHT);

    prepared.Meshlets.resize(meshletCount);
    prepared.MeshletBounds.resize(meshletCount);
    for (u32 i = 0; i < meshletCount; i++) {
        meshopt_optimizeMeshlet(&meshletVertices[meshlets[i].vertex_offset],
                                &meshletTriangles[meshlets[i].triangle_offset],
                                meshlets[i].triangle_count,
                                meshlets[i].vertex_count);

        prepared.Meshlets[i] = Meshlet{
            .vertexOffset = meshlets[i].vertex_offset,
            .triangleOffset = meshlets[i].triangle_offset,
            .vertexCount = meshlets[i].vertex_count,
            .triangleCount = meshlets[i].triangle_count,
        };

        const meshopt_Bounds bounds = meshopt_computeMeshletBounds(
            &meshletVertices[meshlets[i].vertex_offset],
            &meshletTriangles[meshlets[i].triangle_offset],
            meshlets[i].triangle_count,
            glm::value_ptr(prepared.Vertices[0].Position), vertexCount,
            sizeof(Vertex));

        prepared.MeshletBounds[i] = MeshletBound{
            .center =
                vec3(bounds.center[0], bounds.center[1], bounds.center[2]),
            .radius = bounds.radius,
            .coneApex = vec3(bounds.cone_apex[0], bounds.cone_apex[1],
                             bounds.cone_apex[2]),
            .coneCutoff = bounds.cone_cutoff,
            .coneAxis = vec3(bounds.cone_axis[0], bounds.cone_axis[1],
                             bounds.cone_axis[2]),
        };
    }

    if (meshletCount > 0) {
        const meshopt_Meshlet &last = meshlets[meshletCount - 1];

        const u32 totalVertices = last.vertex_offset + last.vertex_count;
        prepared.MeshletVertices.assign(
            meshletVertices.begin(), meshletVertices.begin() + totalVertices);

        const u32 totalTriangleIndices =
            last.triangle_offset + last.triangle_count * 3;
        const u32 alignedTriangleBytes = (totalTriangleIndices + 3) & ~3;

        prepared.MeshletTriangles.assign(meshletTriangles.begin(),
                                         meshletTriangles.begin() +
                                             alignedTriangleBytes);
    }

    // Union of the meshlet bounding spheres: the enclosing sphere of their
    // axis-aligned extent, used for entity-level frustum culling.
    if (!prepared.MeshletBounds.empty()) {
        vec3 bMin(std::numeric_limits<f32>::max());
        vec3 bMax(std::numeric_limits<f32>::lowest());
        for (const MeshletBound &bound : prepared.MeshletBounds) {
            bMin = glm::min(bMin, bound.center - bound.radius);
            bMax = glm::max(bMax, bound.center + bound.radius);
        }
        prepared.Bounds =
            vec4((bMin + bMax) * 0.5f, glm::length(bMax - bMin) * 0.5f);
    }

    return prepared;
}

Mesh::Mesh(const PreparedMeshData &prepared, const Pipeline *pipeline)
    : mBounds(prepared.Bounds) {
    (void)pipeline;

    mCpuPositions.reserve(prepared.Vertices.size());
    for (const Vertex &vertex : prepared.Vertices) {
        mCpuPositions.push_back(vertex.Position);
    }
    mCpuIndices = prepared.Indices;

    MeshGeometryInput geometryInput{
        .Vertices =
            prepared.Vertices.empty() ? nullptr : prepared.Vertices.data(),
        .VertexCount = static_cast<u32>(prepared.Vertices.size()),
        .Indices = prepared.Indices.empty() ? nullptr : prepared.Indices.data(),
        .IndexCount = static_cast<u32>(prepared.Indices.size()),
        .Meshlets =
            prepared.Meshlets.empty() ? nullptr : prepared.Meshlets.data(),
        .MeshletCount = static_cast<u32>(prepared.Meshlets.size()),
        .MeshletVertices = prepared.MeshletVertices.empty()
                               ? nullptr
                               : prepared.MeshletVertices.data(),
        .MeshletVertexCount = static_cast<u32>(prepared.MeshletVertices.size()),
        .MeshletTriangles = prepared.MeshletTriangles.empty()
                                ? nullptr
                                : prepared.MeshletTriangles.data(),
        .MeshletTriangleByteCount =
            static_cast<u32>(prepared.MeshletTriangles.size()),
        .MeshletBounds = prepared.MeshletBounds.empty()
                             ? nullptr
                             : prepared.MeshletBounds.data(),
        .MeshletBoundCount = static_cast<u32>(prepared.MeshletBounds.size()),
    };

    mMeshIndex = MeshManager::Get().RegisterMesh(geometryInput);
}

Mesh::Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
           u32 indexCount, const Pipeline *pipeline) {
    std::vector<Vertex> optVertices;
    std::vector<u32> optIndices;
    if (vertices && vertexCount > 0 && indices && indexCount > 0) {
        optVertices.assign(vertices, vertices + vertexCount);
        optIndices.assign(indices, indices + indexCount);
    }

    const PreparedMeshData prepared =
        BuildPreparedData(std::move(optVertices), std::move(optIndices));
    mBounds = prepared.Bounds;

    mCpuPositions.reserve(prepared.Vertices.size());
    for (const Vertex &vertex : prepared.Vertices) {
        mCpuPositions.push_back(vertex.Position);
    }
    mCpuIndices = prepared.Indices;

    (void)pipeline;
    MeshGeometryInput geometryInput{
        .Vertices =
            prepared.Vertices.empty() ? nullptr : prepared.Vertices.data(),
        .VertexCount = static_cast<u32>(prepared.Vertices.size()),
        .Indices = prepared.Indices.empty() ? nullptr : prepared.Indices.data(),
        .IndexCount = static_cast<u32>(prepared.Indices.size()),
        .Meshlets =
            prepared.Meshlets.empty() ? nullptr : prepared.Meshlets.data(),
        .MeshletCount = static_cast<u32>(prepared.Meshlets.size()),
        .MeshletVertices = prepared.MeshletVertices.empty()
                               ? nullptr
                               : prepared.MeshletVertices.data(),
        .MeshletVertexCount = static_cast<u32>(prepared.MeshletVertices.size()),
        .MeshletTriangles = prepared.MeshletTriangles.empty()
                                ? nullptr
                                : prepared.MeshletTriangles.data(),
        .MeshletTriangleByteCount =
            static_cast<u32>(prepared.MeshletTriangles.size()),
        .MeshletBounds = prepared.MeshletBounds.empty()
                             ? nullptr
                             : prepared.MeshletBounds.data(),
        .MeshletBoundCount = static_cast<u32>(prepared.MeshletBounds.size()),
    };

    mMeshIndex = MeshManager::Get().RegisterMesh(geometryInput);
}

Mesh::~Mesh() {
    if (MeshManager::IsAlive()) {
        MeshManager::Get().UnregisterMesh(mMeshIndex);
    }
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

u64 Mesh::GetVertexDeviceAddress() const {
    return MeshManager::Get().GetVertexDeviceAddress(mMeshIndex);
}

u64 Mesh::GetIndexDeviceAddress() const {
    return MeshManager::Get().GetIndexDeviceAddress(mMeshIndex);
}
} // namespace SnowEngine