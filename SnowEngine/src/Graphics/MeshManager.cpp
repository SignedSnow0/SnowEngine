#include "Graphics/MeshManager.h"

#include <algorithm>

namespace SnowEngine {
MeshManager *MeshManager::sInstance{nullptr};

MeshManager &MeshManager::Get() {
    if (!sInstance) {
        sInstance = new MeshManager();
    }

    return *sInstance;
}

u32 MeshManager::RegisterMesh(MeshBuffers buffers) {
    return RegisterMesh(buffers.VertexBuffer, buffers.IndexBuffer,
                        buffers.MeshletBuffer, buffers.MeshletVertexBuffer,
                        buffers.MeshletTriangleBuffer,
                        buffers.MeshletBoundsBuffer);
}

u32 MeshManager::RegisterMesh(
    std::shared_ptr<StorageBuffer<Vertex>> vertexBuffer,
    std::shared_ptr<StorageBuffer<u32>> indexBuffer,
    std::shared_ptr<StorageBuffer<Meshlet>> meshletBuffer,
    std::shared_ptr<StorageBuffer<u32>> meshletVertexBuffer,
    std::shared_ptr<StorageBuffer<u8>> meshletTriangleBuffer,
    std::shared_ptr<StorageBuffer<MeshletBound>> meshletBoundsBuffer) {
    if (!mAddressBuffer) {
        mAddressBuffer = std::unique_ptr<StorageBuffer<MeshBufferAddresses>>(
            StorageBuffer<MeshBufferAddresses>::Create(InitialMeshCapacity));
    }

    MeshBufferAddresses addresses{
        .Vertex = vertexBuffer->GetDeviceAddress(),
        .Meshlets = meshletBuffer->GetDeviceAddress(),
        .MeshletVertices = meshletVertexBuffer->GetDeviceAddress(),
        .MeshletTriangles = meshletTriangleBuffer->GetDeviceAddress(),
        .MeshletBounds = meshletBoundsBuffer->GetDeviceAddress(),
    };
    mAddressBuffer->PushBack(&addresses);

    MeshBuffers entry{
        .VertexBuffer = std::move(vertexBuffer),
        .IndexBuffer = std::move(indexBuffer),
        .MeshletBuffer = std::move(meshletBuffer),
        .MeshletVertexBuffer = std::move(meshletVertexBuffer),
        .MeshletTriangleBuffer = std::move(meshletTriangleBuffer),
        .MeshletBoundsBuffer = std::move(meshletBoundsBuffer),
    };
    mMeshes.push_back(std::move(entry));

    return static_cast<u32>(mMeshes.size()) - 1;
}

StorageBuffer<MeshBufferAddresses> *MeshManager::GetAddressBuffer() {
    return mAddressBuffer.get();
}

u32 MeshManager::GetRegisteredMeshCount() const {
    return static_cast<u32>(mMeshes.size());
}

const MeshBuffers *MeshManager::GetMeshBuffers(u32 meshIndex) const {
    if (meshIndex >= mMeshes.size()) {
        return nullptr;
    }
    return &mMeshes[meshIndex];
}

u32 MeshManager::GetMeshletCount(u32 meshIndex) const {
    const MeshBuffers *buffers = GetMeshBuffers(meshIndex);
    return buffers && buffers->MeshletBuffer
               ? buffers->MeshletBuffer->GetCount()
               : 0;
}

u32 MeshManager::GetVertexCount(u32 meshIndex) const {
    const MeshBuffers *buffers = GetMeshBuffers(meshIndex);
    return buffers && buffers->VertexBuffer ? buffers->VertexBuffer->GetCount()
                                            : 0;
}

u32 MeshManager::GetIndexCount(u32 meshIndex) const {
    const MeshBuffers *buffers = GetMeshBuffers(meshIndex);
    return buffers && buffers->IndexBuffer ? buffers->IndexBuffer->GetCount()
                                           : 0;
}

void MeshManager::EnsureIndirectCapacity(u32 frameIndex, u32 imageCount,
                                         u32 drawCount) {
    if (mInstanceBuffers.size() < imageCount) {
        mInstanceBuffers.resize(imageCount);
        mIndirectBuffers.resize(imageCount);
    }
    if (frameIndex >= imageCount) {
        return;
    }
    if (!mInstanceBuffers[frameIndex]) {
        static constexpr u32 kInitial = 256;
        u32 cap = std::max(drawCount, kInitial);
        mInstanceBuffers[frameIndex] =
            std::shared_ptr<StorageBuffer<MeshDrawInstance>>(
                StorageBuffer<MeshDrawInstance>::Create(cap));
        mIndirectBuffers[frameIndex] =
            std::unique_ptr<IndirectBuffer<MeshTasksIndirectCommand>>(
                IndirectBuffer<MeshTasksIndirectCommand>::Create(cap));
    } else {
        if (mInstanceBuffers[frameIndex]->GetCapacity() < drawCount) {
            u32 cap = std::max(drawCount,
                               mInstanceBuffers[frameIndex]->GetCapacity() * 2);
            mInstanceBuffers[frameIndex]->Resize(cap);
        }
        if (mIndirectBuffers[frameIndex]->GetCapacity() < drawCount) {
            u32 cap = std::max(drawCount,
                               mIndirectBuffers[frameIndex]->GetCapacity() * 2);
            mIndirectBuffers[frameIndex]->Resize(cap);
        }
    }
}

StorageBuffer<MeshDrawInstance> *
MeshManager::GetInstanceBuffer(u32 frameIndex) const {
    if (frameIndex >= mInstanceBuffers.size()) {
        return nullptr;
    }
    return mInstanceBuffers[frameIndex].get();
}

IndirectBuffer<MeshTasksIndirectCommand> *
MeshManager::GetIndirectBuffer(u32 frameIndex) const {
    if (frameIndex >= mIndirectBuffers.size()) {
        return nullptr;
    }
    return mIndirectBuffers[frameIndex].get();
}
} // namespace SnowEngine
