#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/DrawBufferSet.hpp"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/MemoryPool.h"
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

struct MeshGeometryInput {
    const Vertex *Vertices{nullptr};
    u32 VertexCount{0};
    const u32 *Indices{nullptr};
    u32 IndexCount{0};
    const Meshlet *Meshlets{nullptr};
    u32 MeshletCount{0};
    const u32 *MeshletVertices{nullptr};
    u32 MeshletVertexCount{0};
    const u8 *MeshletTriangles{nullptr};
    u32 MeshletTriangleByteCount{0};
    const MeshletBound *MeshletBounds{nullptr};
    u32 MeshletBoundCount{0};
};

struct MeshAllocation {
    std::shared_ptr<VirtualBuffer> Buffer;
    VirtualBuffer::Slice Vertices{};
    VirtualBuffer::Slice Indices{};
    VirtualBuffer::Slice Meshlets{};
    VirtualBuffer::Slice MeshletVertices{};
    VirtualBuffer::Slice MeshletTriangles{};
    VirtualBuffer::Slice MeshletBounds{};

    u32 VertexCount{0};
    u32 IndexCount{0};
    u32 MeshletCount{0};
    u32 MeshletVertexCount{0};
    b8 Alive{false};
};

class MeshManager {
public:
    static constexpr u32 InitialMeshCapacity = 256;

    /** Device-local pool mesh geometry mega-buffers are carved out of. */
    static constexpr u64 GeometryPoolBlockSize = 256ull * 1024 * 1024;
    /** Default capacity of each VirtualBuffer geometry mega-buffer block. */
    static constexpr u64 GeometryMegaBufferSize = 64ull * 1024 * 1024;
    /** Host-visible pool for per-frame data: address buffers, draw instances,
     *  and indirect commands. */
    static constexpr u64 FramePoolBlockSize = 64ull * 1024 * 1024;

    static MeshManager &Get();
    static b8 IsAlive() { return sInstance != nullptr; }
    static void Shutdown();

    /** Pool mesh geometry mega-buffers are allocated from. */
    MemoryPool *GetGeometryPool();
    /** Pool per-frame mesh draw data is allocated from. */
    MemoryPool *GetFramePool();

    /** Sub-allocates all 6 geometry streams inside a VirtualBuffer mega-buffer
     *  and uploads them in a single batched transfer. */
    u32 RegisterMesh(const MeshGeometryInput &input);
    void UnregisterMesh(u32 meshIndex);

    /** Syncs pending MeshBufferAddresses updates into `frameIndex`'s GPU
     *  address buffer without stalling in-flight frames. */
    void SyncFrame(u32 frameIndex);

    StorageBuffer<MeshBufferAddresses> *GetAddressBuffer(u32 frameIndex);
    /** Creates minimal per-frame address buffers if none exist. */
    void EnsureAddressBuffer();
    u32 GetRegisteredMeshCount() const;

    const MeshAllocation *GetMeshAllocation(u32 meshIndex) const;
    u64 GetVertexDeviceAddress(u32 meshIndex) const;
    u64 GetIndexDeviceAddress(u32 meshIndex) const;
    u32 GetMeshletCount(u32 meshIndex) const;
    /** Sum of vertexCount over every meshlet of the mesh. */
    u32 GetMeshletVertexCount(u32 meshIndex) const;
    u32 GetVertexCount(u32 meshIndex) const;
    u32 GetIndexCount(u32 meshIndex) const;

    void EnsureIndirectCapacity(u32 frameIndex, u32 imageCount, u32 drawCount);
    StorageBuffer<MeshDrawInstance> *GetInstanceBuffer(u32 frameIndex) const;
    IndirectBuffer<MeshTasksIndirectCommand> *
    GetIndirectBuffer(u32 frameIndex) const;

private:
    MeshManager() = default;

    void EnsureAddressBuffers(u32 frameCount);
    void MarkAllAddressFramesDirty();
    void RecycleMeshIndex(u32 meshIndex);
    b8 TryAllocateInMegaBuffer(const std::shared_ptr<VirtualBuffer> &buffer,
                               const u64 sizes[6],
                               VirtualBuffer::Slice outSlices[6]);

    std::shared_ptr<MemoryPool> mGeometryPool;
    std::shared_ptr<MemoryPool> mFramePool;
    std::vector<std::shared_ptr<VirtualBuffer>> mGeometryBuffers;

    // CPU mirror + per-frame GPU address buffers (frame-safe, no WaitIdle on
    // growth).
    std::vector<MeshBufferAddresses> mAddresses;
    std::vector<std::unique_ptr<StorageBuffer<MeshBufferAddresses>>>
        mAddressBuffers;
    std::vector<u8> mAddressFrameDirty;

    std::vector<MeshAllocation> mMeshes;
    std::vector<u32> mFreeIndices;

    DrawBufferSet<MeshDrawInstance, MeshTasksIndirectCommand> mDrawBuffers;

    static MeshManager *sInstance;
};
} // namespace SnowEngine
