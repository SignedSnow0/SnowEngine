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
    u32 VertexCount{0};
    VertexAttributeType VertexFormat{VertexAttributeType::Float3};
    u32 VertexStride{0};

    const SnowEngine::IndexBuffer *IndexBuffer{nullptr};
    const StorageBufferImpl *IndexStorageBuffer{nullptr};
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

    virtual ~BottomLevelAccelerationStructure() = default;

protected:
    BottomLevelAccelerationStructure() = default;
};

class TopLevelAccelerationStructure {
public:
    static TopLevelAccelerationStructure *Create(u32 instanceCount);
    virtual ~TopLevelAccelerationStructure() = default;

    virtual void UpdateInstances(const AccelerationStructureInstance *instances,
                                 u32 count) = 0;

protected:
    TopLevelAccelerationStructure() = default;
};
} // namespace SnowEngine