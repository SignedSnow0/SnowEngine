#include "Graphics/MeshManager.h"

#include <algorithm>

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/RenderDevice.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
MeshManager *MeshManager::sInstance{nullptr};

namespace {
constexpr u64 kGeometrySliceAlignment = 16;

void FreeNonEmptySlice(const std::shared_ptr<VirtualBuffer> &buffer,
                       const VirtualBuffer::Slice &slice) {
    if (buffer && slice.Size > 0) {
        buffer->Free(slice);
    }
}
} // namespace

MeshManager &MeshManager::Get() {
    if (!sInstance) {
        sInstance = new MeshManager();
        sInstance->mGeometryPool =
            MemoryPool::CreateStatic(GeometryPoolBlockSize);
        sInstance->mFramePool = MemoryPool::CreateDynamic(FramePoolBlockSize);
    }

    return *sInstance;
}

void MeshManager::Shutdown() {
    delete sInstance;
    sInstance = nullptr;
}

MemoryPool *MeshManager::GetGeometryPool() {
    if (!mGeometryPool) {
        mGeometryPool = MemoryPool::CreateStatic(GeometryPoolBlockSize);
    }

    return mGeometryPool.get();
}

MemoryPool *MeshManager::GetFramePool() {
    if (!mFramePool) {
        mFramePool = MemoryPool::CreateDynamic(FramePoolBlockSize);
    }

    return mFramePool.get();
}

void MeshManager::EnsureAddressBuffers(u32 frameCount) {
    if (frameCount == 0) {
        frameCount = 1;
    }

    if (mAddressBuffers.size() < frameCount) {
        const u32 oldSize = static_cast<u32>(mAddressBuffers.size());
        mAddressBuffers.resize(frameCount);
        mAddressFrameDirty.resize(frameCount, 1);

        u32 capacity = InitialMeshCapacity;
        while (capacity < mAddresses.size()) {
            capacity *= 2;
        }

        for (u32 i = oldSize; i < frameCount; ++i) {
            mAddressBuffers[i] =
                std::unique_ptr<StorageBuffer<MeshBufferAddresses>>(
                    StorageBuffer<MeshBufferAddresses>::Create(
                        capacity, GetFramePool(),
                        "MeshAddressBuffer_" + std::to_string(i)));
            mAddressFrameDirty[i] = 1;
        }
    }
}

void MeshManager::MarkAllAddressFramesDirty() {
    for (u8 &dirty : mAddressFrameDirty) {
        dirty = 1;
    }
}

void MeshManager::RecycleMeshIndex(u32 meshIndex) {
    if (meshIndex >= mMeshes.size()) {
        return;
    }
    if (std::find(mFreeIndices.begin(), mFreeIndices.end(), meshIndex) ==
        mFreeIndices.end()) {
        mFreeIndices.push_back(meshIndex);
    }
}

b8 MeshManager::TryAllocateInMegaBuffer(
    const std::shared_ptr<VirtualBuffer> &buffer, const u64 sizes[6],
    VirtualBuffer::Slice outSlices[6]) {
    for (u32 i = 0; i < 6; ++i) {
        outSlices[i] = {};
    }

    for (u32 i = 0; i < 6; ++i) {
        if (sizes[i] == 0) {
            continue;
        }
        auto allocated = buffer->Allocate(sizes[i], kGeometrySliceAlignment);
        if (!allocated.has_value()) {
            for (u32 j = 0; j < i; ++j) {
                FreeNonEmptySlice(buffer, outSlices[j]);
                outSlices[j] = {};
            }
            return false;
        }
        outSlices[i] = *allocated;
    }

    return true;
}

u32 MeshManager::RegisterMesh(const MeshGeometryInput &input) {
    EnsureAddressBuffer();

    const u64 streamSizes[6] = {
        static_cast<u64>(input.VertexCount) * sizeof(Vertex),
        static_cast<u64>(input.IndexCount) * sizeof(u32),
        static_cast<u64>(input.MeshletCount) * sizeof(Meshlet),
        static_cast<u64>(input.MeshletVertexCount) * sizeof(u32),
        static_cast<u64>(input.MeshletTriangleByteCount),
        static_cast<u64>(input.MeshletBoundCount) * sizeof(MeshletBound),
    };
    const void *streamData[6] = {
        input.Vertices,        input.Indices,          input.Meshlets,
        input.MeshletVertices, input.MeshletTriangles, input.MeshletBounds,
    };

    u64 totalAlignedBytes = 0;
    for (u64 sz : streamSizes) {
        if (sz > 0) {
            totalAlignedBytes += (sz + kGeometrySliceAlignment - 1) &
                                 ~(kGeometrySliceAlignment - 1);
        }
    }

    std::shared_ptr<VirtualBuffer> targetBuffer;
    VirtualBuffer::Slice slices[6]{};

    if (totalAlignedBytes > 0) {
        if (!mGeometryPool) {
            mGeometryPool = MemoryPool::CreateStatic(GeometryPoolBlockSize);
        }

        for (const auto &buf : mGeometryBuffers) {
            if (TryAllocateInMegaBuffer(buf, streamSizes, slices)) {
                targetBuffer = buf;
                break;
            }
        }

        if (!targetBuffer) {
            const u64 blockCapacity =
                std::max(GeometryMegaBufferSize, totalAlignedBytes + 4096ull);
            auto newBuffer = VirtualBuffer::Create(
                mGeometryPool, blockCapacity,
                "GeometryMegaBuffer_" +
                    std::to_string(mGeometryBuffers.size()));
            mGeometryBuffers.push_back(newBuffer);
            if (!TryAllocateInMegaBuffer(newBuffer, streamSizes, slices)) {
                LOG_ERROR("MeshManager: failed to allocate {} bytes in fresh "
                          "geometry mega-buffer.",
                          totalAlignedBytes);
            } else {
                targetBuffer = newBuffer;
            }
        }

        if (targetBuffer) {
            std::vector<VirtualBuffer::UploadRegion> regions;
            regions.reserve(6);
            for (u32 i = 0; i < 6; ++i) {
                if (slices[i].Size > 0 && streamData[i] != nullptr) {
                    regions.push_back(VirtualBuffer::UploadRegion{
                        .Target = slices[i],
                        .Data = streamData[i],
                        .Size = slices[i].Size,
                        .DstOffset = 0,
                    });
                }
            }
            if (!regions.empty()) {
                targetBuffer->UploadBatch(regions.data(),
                                          static_cast<u32>(regions.size()));
            }
        }
    }

    auto addrOf = [&](const VirtualBuffer::Slice &slice) -> u64 {
        return (targetBuffer && slice.Size > 0)
                   ? targetBuffer->GetDeviceAddress(slice.Offset)
                   : 0;
    };

    MeshBufferAddresses addresses{
        .Vertex = addrOf(slices[0]),
        .Indices = addrOf(slices[1]),
        .Meshlets = addrOf(slices[2]),
        .MeshletVertices = addrOf(slices[3]),
        .MeshletTriangles = addrOf(slices[4]),
        .MeshletBounds = addrOf(slices[5]),
    };

    MeshAllocation entry{
        .Buffer = std::move(targetBuffer),
        .Vertices = slices[0],
        .Indices = slices[1],
        .Meshlets = slices[2],
        .MeshletVertices = slices[3],
        .MeshletTriangles = slices[4],
        .MeshletBounds = slices[5],
        .VertexCount = input.VertexCount,
        .IndexCount = input.IndexCount,
        .MeshletCount = input.MeshletCount,
        .MeshletVertexCount = input.MeshletVertexCount,
        .Alive = true,
    };

    if (!mFreeIndices.empty()) {
        const u32 index = mFreeIndices.back();
        mFreeIndices.pop_back();
        mAddresses[index] = addresses;
        mMeshes[index] = std::move(entry);
        MarkAllAddressFramesDirty();
        return index;
    }

    const u32 index = static_cast<u32>(mMeshes.size());
    mAddresses.push_back(addresses);
    mMeshes.push_back(std::move(entry));
    MarkAllAddressFramesDirty();
    return index;
}

void MeshManager::UnregisterMesh(u32 meshIndex) {
    if (meshIndex >= mMeshes.size() || !mMeshes[meshIndex].Alive) {
        return;
    }

    MeshAllocation old = std::move(mMeshes[meshIndex]);
    mMeshes[meshIndex] = MeshAllocation{};
    mAddresses[meshIndex] = MeshBufferAddresses{};
    MarkAllAddressFramesDirty();

    auto releaseFn = [old = std::move(old), meshIndex]() mutable {
        if (old.Buffer) {
            FreeNonEmptySlice(old.Buffer, old.Vertices);
            FreeNonEmptySlice(old.Buffer, old.Indices);
            FreeNonEmptySlice(old.Buffer, old.Meshlets);
            FreeNonEmptySlice(old.Buffer, old.MeshletVertices);
            FreeNonEmptySlice(old.Buffer, old.MeshletTriangles);
            FreeNonEmptySlice(old.Buffer, old.MeshletBounds);
            old.Buffer.reset();
        }
        if (MeshManager::IsAlive()) {
            MeshManager::Get().RecycleMeshIndex(meshIndex);
        }
    };

    // Defer freeing the mega-buffer slices and recycling meshIndex until
    // in-flight frames finish reading them.
    if (const auto &app = Application::Get();
        app && app->GetRenderDevice() && app->GetCommandBuffer()) {
        const u32 frameIndex = app->GetCommandBuffer()->GetCurrentFrameIndex();
        app->GetRenderDevice()->EnqueueDeletion(frameIndex,
                                                std::move(releaseFn));
    } else {
        releaseFn();
    }
}

void MeshManager::SyncFrame(u32 frameIndex) {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureAddressBuffers(imageCount);
    if (frameIndex >= mAddressBuffers.size()) {
        return;
    }

    auto &buffer = mAddressBuffers[frameIndex];
    const u32 count = static_cast<u32>(mAddresses.size());
    if (count > buffer->GetCapacity()) {
        u32 newCapacity = std::max(buffer->GetCapacity(), InitialMeshCapacity);
        while (newCapacity < count) {
            newCapacity *= 2;
        }
        // Only replacing frameIndex's buffer after WaitForFrame(frameIndex)
        // guarantees it is idle on GPU — no WaitIdle() needed.
        buffer = std::unique_ptr<StorageBuffer<MeshBufferAddresses>>(
            StorageBuffer<MeshBufferAddresses>::Create(
                newCapacity, GetFramePool(),
                "MeshAddressBuffer_" + std::to_string(frameIndex)));
        mAddressFrameDirty[frameIndex] = 1;
    }

    if (mAddressFrameDirty[frameIndex]) {
        if (count > 0) {
            buffer->Update(mAddresses.data(), 0, count);
        }
        mAddressFrameDirty[frameIndex] = 0;
    }
}

StorageBuffer<MeshBufferAddresses> *
MeshManager::GetAddressBuffer(u32 frameIndex) {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureAddressBuffers(imageCount);
    return mAddressBuffers[frameIndex % mAddressBuffers.size()].get();
}

void MeshManager::EnsureAddressBuffer() {
    u32 imageCount =
        Application::Get() ? Application::Get()->GetFrameCount() : 1;
    EnsureAddressBuffers(imageCount);
}

u32 MeshManager::GetRegisteredMeshCount() const {
    return static_cast<u32>(mMeshes.size());
}

const MeshAllocation *MeshManager::GetMeshAllocation(u32 meshIndex) const {
    if (meshIndex >= mMeshes.size() || !mMeshes[meshIndex].Alive) {
        return nullptr;
    }
    return &mMeshes[meshIndex];
}

u64 MeshManager::GetVertexDeviceAddress(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    if (!alloc || !alloc->Buffer || alloc->Vertices.Size == 0) {
        return 0;
    }
    return alloc->Buffer->GetDeviceAddress(alloc->Vertices.Offset);
}

u64 MeshManager::GetIndexDeviceAddress(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    if (!alloc || !alloc->Buffer || alloc->Indices.Size == 0) {
        return 0;
    }
    return alloc->Buffer->GetDeviceAddress(alloc->Indices.Offset);
}

u32 MeshManager::GetMeshletCount(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    return alloc ? alloc->MeshletCount : 0;
}

u32 MeshManager::GetMeshletVertexCount(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    return alloc ? alloc->MeshletVertexCount : 0;
}

u32 MeshManager::GetVertexCount(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    return alloc ? alloc->VertexCount : 0;
}

u32 MeshManager::GetIndexCount(u32 meshIndex) const {
    const MeshAllocation *alloc = GetMeshAllocation(meshIndex);
    return alloc ? alloc->IndexCount : 0;
}

void MeshManager::EnsureIndirectCapacity(u32 frameIndex, u32 imageCount,
                                         u32 drawCount) {
    mDrawBuffers.EnsureCapacity(frameIndex, imageCount, drawCount,
                                GetFramePool());
}

StorageBuffer<MeshDrawInstance> *
MeshManager::GetInstanceBuffer(u32 frameIndex) const {
    return mDrawBuffers.GetInstance(frameIndex);
}

IndirectBuffer<MeshTasksIndirectCommand> *
MeshManager::GetIndirectBuffer(u32 frameIndex) const {
    return mDrawBuffers.GetIndirect(frameIndex);
}
} // namespace SnowEngine
