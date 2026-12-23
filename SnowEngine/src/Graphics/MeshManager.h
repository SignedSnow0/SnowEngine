#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/DrawBufferSet.hpp"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/MemoryPool.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
struct Vertex;
struct Meshlet;
struct MeshletBound;

/**
 * @brief Per-draw instance data uploaded to the GPU for indirect meshlet
 * rendering.
 */
struct alignas(16) MeshDrawInstance {
    mat4 Model;                 ///< World transform of the instance.
    mat4 TransposeInverseModel; ///< Inverse-transpose of the world transform.
    mat4 PrevModel;       ///< Previous-frame world transform (motion vectors).
    u32 MeshletCount{0};  ///< Number of meshlets to dispatch.
    u32 MaterialIndex{0}; ///< Material slot used by the instance.
    u32 MeshIndex{0};     ///< Registered mesh index.
    u32 _pad0{0};
};
static_assert(sizeof(MeshDrawInstance) == 208);

/**
 * @brief GPU device addresses of every geometry stream of a mesh.
 */
struct MeshBufferAddresses {
    u64 Vertex{0};           ///< Vertex buffer address.
    u64 Indices{0};          ///< Index buffer address.
    u64 Meshlets{0};         ///< Meshlet descriptor buffer address.
    u64 MeshletVertices{0};  ///< Meshlet vertex stream address.
    u64 MeshletTriangles{0}; ///< Meshlet triangle stream address.
    u64 MeshletBounds{0};    ///< Meshlet bounds buffer address.
};

/**
 * @brief Raw CPU-side geometry and meshlet streams used to register a mesh.
 */
struct MeshGeometryInput {
    const Vertex *Vertices{nullptr};     ///< Vertex array.
    u32 VertexCount{0};                  ///< Number of vertices.
    const u32 *Indices{nullptr};         ///< Index array.
    u32 IndexCount{0};                   ///< Number of indices.
    const Meshlet *Meshlets{nullptr};    ///< Meshlet descriptors.
    u32 MeshletCount{0};                 ///< Number of meshlets.
    const u32 *MeshletVertices{nullptr}; ///< Meshlet vertex stream.
    u32 MeshletVertexCount{0};           ///< Number of meshlet vertices.
    const u8 *MeshletTriangles{nullptr}; ///< Packed meshlet triangle stream.
    u32 MeshletTriangleByteCount{0}; ///< Size of the triangle stream in bytes.
    const MeshletBound *MeshletBounds{nullptr}; ///< Meshlet bounds.
    u32 MeshletBoundCount{0};                   ///< Number of meshlet bounds.
};

/**
 * @brief Sub-allocations of all geometry streams for a registered mesh.
 */
struct MeshAllocation {
    std::shared_ptr<VirtualBuffer> Buffer; ///< Mega-buffer holding the streams.
    VirtualBuffer::Slice Vertices{};       ///< Vertex stream slice.
    VirtualBuffer::Slice Indices{};        ///< Index stream slice.
    VirtualBuffer::Slice Meshlets{};       ///< Meshlet descriptor slice.
    VirtualBuffer::Slice MeshletVertices{};  ///< Meshlet vertex slice.
    VirtualBuffer::Slice MeshletTriangles{}; ///< Meshlet triangle slice.
    VirtualBuffer::Slice MeshletBounds{};    ///< Meshlet bounds slice.

    u32 VertexCount{0};        ///< Number of vertices.
    u32 IndexCount{0};         ///< Number of indices.
    u32 MeshletCount{0};       ///< Number of meshlets.
    u32 MeshletVertexCount{0}; ///< Number of meshlet vertices.
    b8 Alive{false};           ///< Whether the allocation is in use.
};

/**
 * @brief Singleton manager that sub-allocates mesh geometry in device-local
 * mega-buffers and maintains per-frame draw/indirect buffers.
 */
class MeshManager {
public:
    /// Initial number of mesh slots.
    static constexpr u32 InitialMeshCapacity = 256;

    /** Device-local pool mesh geometry mega-buffers are carved out of. */
    static constexpr u64 GeometryPoolBlockSize = 256ull * 1024 * 1024;
    /** Default capacity of each VirtualBuffer geometry mega-buffer block. */
    static constexpr u64 GeometryMegaBufferSize = 64ull * 1024 * 1024;
    /** Host-visible pool for per-frame data: address buffers, draw instances,
     *  and indirect commands. */
    static constexpr u64 FramePoolBlockSize = 64ull * 1024 * 1024;

    /**
     * @brief Gets the singleton MeshManager instance, creating it on first
     * use.
     *
     * @return MeshManager& The singleton instance.
     */
    static MeshManager &Get();
    /**
     * @brief Checks whether the singleton has been created.
     *
     * @return b8 True if the manager exists.
     */
    static b8 IsAlive() { return sInstance != nullptr; }
    /**
     * @brief Destroys the singleton MeshManager instance.
     */
    static void Shutdown();

    /** Pool mesh geometry mega-buffers are allocated from. */
    MemoryPool *GetGeometryPool();
    /** Pool per-frame mesh draw data is allocated from. */
    MemoryPool *GetFramePool();

    /** Sub-allocates all 6 geometry streams inside a VirtualBuffer mega-buffer
     *  and uploads them in a single batched transfer. */
    u32 RegisterMesh(const MeshGeometryInput &input);
    /**
     * @brief Releases a registered mesh and recycles its slot.
     *
     * @param meshIndex The registered mesh index to release.
     */
    void UnregisterMesh(u32 meshIndex);

    /** Syncs pending MeshBufferAddresses updates into `frameIndex`'s GPU
     *  address buffer without stalling in-flight frames. */
    void SyncFrame(u32 frameIndex);

    /**
     * @brief Gets the per-frame mesh address buffer.
     *
     * @param frameIndex The frame-in-flight index.
     * @return StorageBuffer<MeshBufferAddresses>* The address buffer, or
     * nullptr if it does not exist.
     */
    StorageBuffer<MeshBufferAddresses> *GetAddressBuffer(u32 frameIndex);
    /** Creates minimal per-frame address buffers if none exist. */
    void EnsureAddressBuffer();
    /**
     * @brief Gets the number of registered meshes.
     *
     * @return u32 The registered mesh count.
     */
    u32 GetRegisteredMeshCount() const;

    /**
     * @brief Gets the allocation of a registered mesh.
     *
     * @param meshIndex The registered mesh index.
     * @return const MeshAllocation* The allocation, or nullptr if invalid.
     */
    const MeshAllocation *GetMeshAllocation(u32 meshIndex) const;
    /**
     * @brief Gets the device address of a mesh's vertex data.
     *
     * @param meshIndex The registered mesh index.
     * @return u64 The GPU device address.
     */
    u64 GetVertexDeviceAddress(u32 meshIndex) const;
    /**
     * @brief Gets the device address of a mesh's index data.
     *
     * @param meshIndex The registered mesh index.
     * @return u64 The GPU device address.
     */
    u64 GetIndexDeviceAddress(u32 meshIndex) const;
    /**
     * @brief Gets the meshlet count of a registered mesh.
     *
     * @param meshIndex The registered mesh index.
     * @return u32 The meshlet count.
     */
    u32 GetMeshletCount(u32 meshIndex) const;
    /** Sum of vertexCount over every meshlet of the mesh. */
    u32 GetMeshletVertexCount(u32 meshIndex) const;
    /**
     * @brief Gets the vertex count of a registered mesh.
     *
     * @param meshIndex The registered mesh index.
     * @return u32 The vertex count.
     */
    u32 GetVertexCount(u32 meshIndex) const;
    /**
     * @brief Gets the index count of a registered mesh.
     *
     * @param meshIndex The registered mesh index.
     * @return u32 The index count.
     */
    u32 GetIndexCount(u32 meshIndex) const;

    /**
     * @brief Ensures a frame's indirect draw buffers can hold the requested
     * draw count.
     *
     * @param frameIndex The frame-in-flight index.
     * @param imageCount The number of images in flight.
     * @param drawCount The required number of draw commands.
     */
    void EnsureIndirectCapacity(u32 frameIndex, u32 imageCount, u32 drawCount);
    /**
     * @brief Gets a frame's mesh draw instance buffer.
     *
     * @param frameIndex The frame-in-flight index.
     * @return StorageBuffer<MeshDrawInstance>* The instance buffer.
     */
    StorageBuffer<MeshDrawInstance> *GetInstanceBuffer(u32 frameIndex) const;
    /**
     * @brief Gets a frame's mesh tasks indirect command buffer.
     *
     * @param frameIndex The frame-in-flight index.
     * @return IndirectBuffer<MeshTasksIndirectCommand>* The indirect buffer.
     */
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
