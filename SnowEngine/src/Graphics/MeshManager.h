#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
struct Vertex;
struct Meshlet;
struct MeshletBound;

struct MeshDrawInstance {
    mat4 Model;
    mat4 TransposeInverseModel;
    mat4 PrevModel;
    u32 MeshletCount{0};
    u32 MaterialIndex{0};
    u32 MeshIndex{0};
    u32 _padding{0};
};

struct MeshBufferAddresses {
    u64 Vertex{0};
    u64 Meshlets{0};
    u64 MeshletVertices{0};
    u64 MeshletTriangles{0};
    u64 MeshletBounds{0};
};

struct MeshBuffers {
    std::shared_ptr<StorageBuffer<Vertex>> VertexBuffer;
    std::shared_ptr<StorageBuffer<u32>> IndexBuffer;
    std::shared_ptr<StorageBuffer<Meshlet>> MeshletBuffer;
    std::shared_ptr<StorageBuffer<u32>> MeshletVertexBuffer;
    std::shared_ptr<StorageBuffer<u8>> MeshletTriangleBuffer;
    std::shared_ptr<StorageBuffer<MeshletBound>> MeshletBoundsBuffer;
};

class MeshManager {
public:
    static constexpr u32 InitialMeshCapacity = 256;

    static MeshManager &Get();

    u32 RegisterMesh(MeshBuffers buffers);
    u32 RegisterMesh(
        std::shared_ptr<StorageBuffer<Vertex>> vertexBuffer,
        std::shared_ptr<StorageBuffer<u32>> indexBuffer,
        std::shared_ptr<StorageBuffer<Meshlet>> meshletBuffer,
        std::shared_ptr<StorageBuffer<u32>> meshletVertexBuffer,
        std::shared_ptr<StorageBuffer<u8>> meshletTriangleBuffer,
        std::shared_ptr<StorageBuffer<MeshletBound>> meshletBoundsBuffer);

    StorageBuffer<MeshBufferAddresses> *GetAddressBuffer();
    u32 GetRegisteredMeshCount() const;

    const MeshBuffers *GetMeshBuffers(u32 meshIndex) const;
    u32 GetMeshletCount(u32 meshIndex) const;
    u32 GetVertexCount(u32 meshIndex) const;
    u32 GetIndexCount(u32 meshIndex) const;

    void EnsureIndirectCapacity(u32 frameIndex, u32 imageCount, u32 drawCount);
    StorageBuffer<MeshDrawInstance> *GetInstanceBuffer(u32 frameIndex) const;
    IndirectBuffer<MeshTasksIndirectCommand> *
    GetIndirectBuffer(u32 frameIndex) const;

private:
    MeshManager() = default;

    std::unique_ptr<StorageBuffer<MeshBufferAddresses>> mAddressBuffer;
    std::vector<MeshBuffers> mMeshes;

    std::vector<std::shared_ptr<StorageBuffer<MeshDrawInstance>>>
        mInstanceBuffers;
    std::vector<std::unique_ptr<IndirectBuffer<MeshTasksIndirectCommand>>>
        mIndirectBuffers;

    static MeshManager *sInstance;
};
} // namespace SnowEngine
