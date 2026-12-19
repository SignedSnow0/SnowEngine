#pragma once

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class VertexBuffer;
class IndexBuffer;
class StorageBufferImpl;
class BottomLevelAccelerationStructure;

/**
 * @brief Geometry description used to build a bottom-level acceleration
 * structure.
 */
struct BLASInput {
    const SnowEngine::VertexBuffer *VertexBuffer{
        nullptr}; ///< Vertex buffer object.
    const StorageBufferImpl *VertexStorageBuffer{
        nullptr};               ///< Storage buffer holding vertices.
    u64 VertexDeviceAddress{0}; ///< Device address of vertex data.
    u32 VertexCount{0};         ///< Number of vertices.
    VertexAttributeType VertexFormat{
        VertexAttributeType::Float3}; ///< Vertex attribute format.
    u32 VertexStride{0};              ///< Bytes between consecutive vertices.

    const SnowEngine::IndexBuffer *IndexBuffer{
        nullptr}; ///< Index buffer object.
    const StorageBufferImpl *IndexStorageBuffer{
        nullptr};              ///< Storage buffer holding indices.
    u64 IndexDeviceAddress{0}; ///< Device address of index data.
    u32 IndexCount{0};         ///< Number of indices.
};

/**
 * @brief One instance placed in a top-level acceleration structure.
 */
struct AccelerationStructureInstance {
    mat4 Transform{1.0f}; ///< World transform of the instance.
    const BottomLevelAccelerationStructure *Blas{
        nullptr};               ///< Geometry acceleration structure.
    u32 InstanceCustomIndex{0}; ///< Custom index passed to shaders.
    u32 Mask{0xFF};             ///< Instance visibility mask.
    u32 InstanceShaderBindingTableRecordOffset{
        0};       ///< SBT record offset for this instance.
    u32 Flags{0}; ///< Instance flags.
};

/**
 * @brief Backend-agnostic bottom-level acceleration structure for triangle
 * geometry.
 */
class BottomLevelAccelerationStructure {
public:
    /**
     * @brief Creates a BLAS from the given input description.
     *
     * @param input The geometry input.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
    static BottomLevelAccelerationStructure *Create(const BLASInput &input);

    /**
     * @brief Creates a BLAS from a vertex storage buffer.
     *
     * @tparam TVertex The vertex element type.
     * @param vertexBuffer The vertex buffer.
     * @param vertexStride The bytes between vertices.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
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

    /**
     * @brief Creates a BLAS from vertex and index storage buffers.
     *
     * @tparam TVertex The vertex element type.
     * @tparam TIndex The index element type.
     * @param vertexBuffer The vertex buffer.
     * @param indexBuffer The index buffer.
     * @param vertexStride The bytes between vertices.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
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

    /**
     * @brief Creates a BLAS directly from GPU device addresses.
     *
     * @param vertexDeviceAddress The device address of the vertex data.
     * @param vertexCount The number of vertices.
     * @param vertexStride The bytes between vertices.
     * @param indexDeviceAddress The device address of the index data, or 0.
     * @param indexCount The number of indices, or 0.
     * @return BottomLevelAccelerationStructure* The created BLAS.
     */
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

    /** @brief Releases the bottom-level acceleration structure. */
    virtual ~BottomLevelAccelerationStructure() = default;

protected:
    /**
     * @brief Constructor for derived acceleration structure implementations.
     */
    BottomLevelAccelerationStructure() = default;
};

class CommandBuffer;

/**
 * @brief Backend-agnostic top-level acceleration structure holding scene
 * instances.
 */
class TopLevelAccelerationStructure {
public:
    /**
     * @brief Creates a TLAS with room for the given number of instances.
     *
     * @param instanceCount The maximum number of instances.
     * @return TopLevelAccelerationStructure* The created TLAS.
     */
    static TopLevelAccelerationStructure *Create(u32 instanceCount);
    /** @brief Releases the top-level acceleration structure. */
    virtual ~TopLevelAccelerationStructure() = default;

    /**
     * @brief Updates the instances of the structure immediately.
     *
     * @param instances The instance array.
     * @param count The number of instances.
     */
    virtual void UpdateInstances(const AccelerationStructureInstance *instances,
                                 u32 count) = 0;

    /** Records an inline TLAS build/refit into the active frame's command
     *  buffer using a per-frame instance staging buffer (zero WaitGpuIdle). */
    virtual void
    RecordUpdateInstances(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          const AccelerationStructureInstance *instances,
                          u32 count, u32 frameIndex) = 0;

protected:
    /**
     * @brief Constructor for derived acceleration structure implementations.
     */
    TopLevelAccelerationStructure() = default;
};
} // namespace SnowEngine
