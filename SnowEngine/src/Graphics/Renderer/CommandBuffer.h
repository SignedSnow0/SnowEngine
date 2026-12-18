#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
struct RenderTargets;
class Image;

/**
 * @brief Describes an image layout transition (and/or memory dependency) to be
 * recorded by CommandBuffer::PipelineBarrier.
 *
 * The current layout is taken from the image's tracked state, so multiple
 * barriers can be recorded in a single pipeline barrier while keeping the
 * image state consistent.
 */
struct ImageBarrierInfo {
    SnowEngine::Image *Image{nullptr};
    ImageLayout NewLayout{ImageLayout::Undefined};
    u32 BaseMipLevel{0};
    // 0 means "all mip levels from BaseMipLevel to the end of the image".
    u32 MipLevelCount{0};
    u32 BaseArrayLayer{0};
    // 0 means "all array layers from BaseArrayLayer to the end of the image".
    u32 LayerCount{0};
    // When true the barrier is not an image transition but a memory aliasing
    // dependency: a full-pipeline memory barrier that makes every prior access
    // to the memory the image is aliased with visible before any subsequent
    // access (used by the render graph when a physical block changes its
    // occupying resource). Image is ignored in that case.
    b8 Aliasing{false};
};

class CommandBuffer {
public:
    static CommandBuffer *Create(u32 count = 1,
                                 const std::string &debugName = "");
    virtual ~CommandBuffer() = default;

    virtual u32 GetCurrentFrameIndex() const = 0;

    virtual void WaitForFrame(u32 frameIndex = 0) = 0;
    virtual b8 IsFrameComplete(u32 frameIndex = 0) const = 0;
    virtual void Begin(u32 index = 0) = 0;
    virtual void End() = 0;

    virtual void BeginDebugLabel(const std::string &labelName) = 0;
    virtual void EndDebugLabel() = 0;

    virtual void BeginRendering(const RenderTargets &targets, uvec2 extent,
                                ivec2 offset = {0, 0}) = 0;
    virtual void EndRendering() = 0;

    virtual void Draw(u32 vertexCount, u32 instanceCount = 1,
                      u32 firstVertex = 0, u32 firstInstance = 0) const = 0;
    virtual void DrawIndexed(u32 indexCount, u32 instanceCount = 1,
                             u32 firstIndex = 0, i32 vertexOffset = 0,
                             u32 firstInstance = 0) const = 0;
    virtual void DrawMeshTasks(u32 groupCountX, u32 groupCountY = 1,
                               u32 groupCountZ = 1) const = 0;

    template <typename T>
    void DrawIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                      u64 offset = 0) const {
        DrawIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }
    template <typename T>
    void DrawIndexedIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                             u64 offset = 0) const {
        DrawIndexedIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }

    template <typename T>
    void DrawIndirectCount(const IndirectBuffer<T> &buffer, u32 maxDrawCount,
                           const IndirectBuffer<u32> &countBuffer,
                           u64 offset = 0, u64 countOffset = 0) const {
        DrawIndirectCount(buffer.mImpl.get(), offset, countBuffer.mImpl.get(),
                          countOffset, maxDrawCount, sizeof(T));
    }

    template <typename T>
    void DrawIndexedIndirectCount(const IndirectBuffer<T> &buffer,
                                  u32 maxDrawCount,
                                  const IndirectBuffer<u32> &countBuffer,
                                  u64 offset = 0, u64 countOffset = 0) const {
        DrawIndexedIndirectCount(buffer.mImpl.get(), offset,
                                 countBuffer.mImpl.get(), countOffset,
                                 maxDrawCount, sizeof(T));
    }

    virtual void MemoryBarrierIndirect() const = 0;
    virtual void MemoryBarrier() const = 0;
    virtual void BufferMemoryBarrier(const StorageBufferImpl *buffer) const = 0;

    /**
     * @brief Records all supplied image and buffer barriers as a single
     * pipeline barrier.
     *
     * Image barriers transition from the layout the image is currently in to
     * ImageBarrierInfo::NewLayout, even when both layouts are equal (which
     * records a plain memory dependency and is what the render graph uses for
     * read-after-write hazards).
     */
    virtual void PipelineBarrier(
        const std::vector<ImageBarrierInfo> &imageBarriers,
        const std::vector<const StorageBufferImpl *> &bufferBarriers) = 0;

    virtual void FillBuffer(const StorageBufferImpl *buffer, u64 offset,
                            u64 size, u32 data) const = 0;

    template <typename T>
    void DrawMeshTasksIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                               u64 offset = 0) const {
        DrawMeshTasksIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }

    template <typename T>
    void DrawMeshTasksIndirectCount(const IndirectBuffer<T> &buffer,
                                    u32 maxDrawCount,
                                    const IndirectBuffer<u32> &countBuffer,
                                    u64 offset = 0, u64 countOffset = 0) const {
        DrawMeshTasksIndirectCount(buffer.mImpl.get(), offset,
                                   countBuffer.mImpl.get(), countOffset,
                                   maxDrawCount, sizeof(T));
    }

protected:
    CommandBuffer() = default;

    virtual void DrawIndirect(const IndirectBufferImpl *buffer, u64 offset,
                              u32 drawCount, u32 stride) const = 0;
    virtual void DrawIndexedIndirect(const IndirectBufferImpl *buffer,
                                     u64 offset, u32 drawCount,
                                     u32 stride) const = 0;
    virtual void DrawIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                                   const IndirectBufferImpl *countBuffer,
                                   u64 countOffset, u32 maxDrawCount,
                                   u32 stride) const = 0;
    virtual void DrawIndexedIndirectCount(const IndirectBufferImpl *buffer,
                                          u64 offset,
                                          const IndirectBufferImpl *countBuffer,
                                          u64 countOffset, u32 maxDrawCount,
                                          u32 stride) const = 0;
    virtual void DrawMeshTasksIndirect(const IndirectBufferImpl *buffer,
                                       u64 offset, u32 drawCount,
                                       u32 stride) const = 0;
    virtual void
    DrawMeshTasksIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                               const IndirectBufferImpl *countBuffer,
                               u64 countOffset, u32 maxDrawCount,
                               u32 stride) const = 0;
};
} // namespace SnowEngine