#pragma once

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class VertexBuffer;
class IndexBuffer;
class StorageBufferImpl;
class BottomLevelAccelerationStructure;

struct BLASInput {
    const SnowEngine::VertexBuffer *VertexBuffer{nullptr};
    const StorageBufferImpl *VertexStorageBuffer{nullptr};
    u64 VertexDeviceAddress{0};
    u32 VertexCount{0};
    VertexAttributeType VertexFormat{VertexAttributeType::Float3};
    u32 VertexStride{0};

    const SnowEngine::IndexBuffer *IndexBuffer{nullptr};
    const StorageBufferImpl *IndexStorageBuffer{nullptr};
    u64 IndexDeviceAddress{0};
    u32 IndexCount{0};
};

struct AccelerationStructureInstance {
    mat4 Transform{1.0f};
    const BottomLevelAccelerationStructure *Blas{nullptr};
    u32 InstanceCustomIndex{0};
    u32 Mask{0xFF};
    u32 InstanceShaderBindingTableRecordOffset{0};
    u32 Flags{0};
};

class BottomLevelAccelerationStructure {
public:
    static BottomLevelAccelerationStructure *Create(const BLASInput &input);

    template <typename TVertex>
    static BottomLevelAccelerationStructure *
    Create(const StorageBuffer<TVertex> *vertexBuffer,
           u32 vertexStride = sizeof(TVertex)) {
        BLASInput input{
            .VertexStorageBuffer = vertexBuffer->mImpl.get(),
            .VertexCount = vertexBuffer->GetCount(),
            .VertexStride = vertexStride,
        };

        return Create(input);
    }

    template <typename TVertex, typename TIndex>
    static BottomLevelAccelerationStructure *
    Create(const StorageBuffer<TVertex> *vertexBuffer,
           const StorageBuffer<TIndex> *indexBuffer,
           u32 vertexStride = sizeof(TVertex)) {
        BLASInput input{
            .VertexStorageBuffer = vertexBuffer->mImpl.get(),
            .VertexCount = vertexBuffer->GetCount(),
            .VertexStride = vertexStride,
            .IndexStorageBuffer = indexBuffer->mImpl.get(),
            .IndexCount = indexBuffer->GetCount(),
        };

        return Create(input);
    }

    static BottomLevelAccelerationStructure *
    CreateFromAddresses(u64 vertexDeviceAddress, u32 vertexCount,
                        u32 vertexStride, u64 indexDeviceAddress = 0,
                        u32 indexCount = 0) {
        BLASInput input{
            .VertexDeviceAddress = vertexDeviceAddress,
            .VertexCount = vertexCount,
            .VertexStride = vertexStride,
            .IndexDeviceAddress = indexDeviceAddress,
            .IndexCount = indexCount,
        };
        return Create(input);
    }

    virtual ~BottomLevelAccelerationStructure() = default;

protected:
    BottomLevelAccelerationStructure() = default;
};

class CommandBuffer;

class TopLevelAccelerationStructure {
public:
    static TopLevelAccelerationStructure *Create(u32 instanceCount);
    virtual ~TopLevelAccelerationStructure() = default;

    virtual void UpdateInstances(const AccelerationStructureInstance *instances,
                                 u32 count) = 0;

    /** Records an inline TLAS build/refit into the active frame's command
     *  buffer using a per-frame instance staging buffer (zero WaitGpuIdle). */
    virtual void
    RecordUpdateInstances(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          const AccelerationStructureInstance *instances,
                          u32 count, u32 frameIndex) = 0;

protected:
    TopLevelAccelerationStructure() = default;
};
} // namespace SnowEngine