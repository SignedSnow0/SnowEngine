#pragma once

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
    SnowEngine::Image *Image{
        nullptr}; ///< Image to transition (ignored for aliasing barriers).
    ImageLayout NewLayout{
        ImageLayout::Undefined}; ///< Layout after the barrier.
    u32 BaseMipLevel{0};         ///< First mip level transitioned.
    // 0 means "all mip levels from BaseMipLevel to the end of the image".
    u32 MipLevelCount{0};  ///< Number of mip levels; 0 means all remaining.
    u32 BaseArrayLayer{0}; ///< First array layer transitioned.
    // 0 means "all array layers from BaseArrayLayer to the end of the image".
    u32 LayerCount{0}; ///< Number of layers; 0 means all remaining.
    // When true the barrier is not an image transition but a memory aliasing
    // dependency: a full-pipeline memory barrier that makes every prior access
    // to the memory the image is aliased with visible before any subsequent
    // access (used by the render graph when a physical block changes its
    // occupying resource). Image is ignored in that case.
    b8 Aliasing{false};
};

/**
 * @brief Backend-agnostic interface for recording GPU commands.
 *
 * Each command buffer manages @p count frames in flight; commands are
 * recorded between Begin() and End() and submitted through the render device.
 */
class CommandBuffer {
public:
    /**
     * @brief Creates a command buffer instance for the active backend.
     *
     * @param count The number of frames in flight the buffer records.
     * @param debugName An optional debug name.
     * @return CommandBuffer* The created command buffer.
     */
    static CommandBuffer *Create(u32 count = 1,
                                 const std::string &debugName = "");
    /** @brief Releases the command buffer. */
    virtual ~CommandBuffer() = default;

    /**
     * @brief Gets the frame-in-flight index currently being recorded.
     *
     * @return u32 The current frame index.
     */
    virtual u32 GetCurrentFrameIndex() const = 0;

    /**
     * @brief Blocks until the GPU has finished the given frame.
     *
     * @param frameIndex The frame-in-flight index to wait for.
     */
    virtual void WaitForFrame(u32 frameIndex = 0) = 0;
    /**
     * @brief Checks whether the given frame has completed on the GPU.
     *
     * @param frameIndex The frame-in-flight index to check.
     * @return b8 True if the frame is complete.
     */
    virtual b8 IsFrameComplete(u32 frameIndex = 0) const = 0;
    /**
     * @brief Begins recording commands for a frame.
     *
     * @param index The frame-in-flight index to record.
     */
    virtual void Begin(u32 index = 0) = 0;
    /**
     * @brief Ends recording commands for the current frame.
     */
    virtual void End() = 0;

    /**
     * @brief Opens a debug label region.
     *
     * @param labelName The label name shown in GPU debuggers.
     */
    virtual void BeginDebugLabel(const std::string &labelName) = 0;
    /**
     * @brief Closes the current debug label region.
     */
    virtual void EndDebugLabel() = 0;

    /**
     * @brief Begins a dynamic rendering scope with the given targets.
     *
     * @param targets The color, depth, and stencil render targets.
     * @param extent The render area extent.
     * @param offset The render area offset.
     */
    virtual void BeginRendering(const RenderTargets &targets, uvec2 extent,
                                ivec2 offset = {0, 0}) = 0;
    /**
     * @brief Ends the current dynamic rendering scope.
     */
    virtual void EndRendering() = 0;

    /**
     * @brief Records a non-indexed draw call.
     *
     * @param vertexCount The number of vertices to draw.
     * @param instanceCount The number of instances to draw.
     * @param firstVertex The index of the first vertex.
     * @param firstInstance The index of the first instance.
     */
    virtual void Draw(u32 vertexCount, u32 instanceCount = 1,
                      u32 firstVertex = 0, u32 firstInstance = 0) const = 0;
    /**
     * @brief Records an indexed draw call.
     *
     * @param indexCount The number of indices to draw.
     * @param instanceCount The number of instances to draw.
     * @param firstIndex The index of the first index.
     * @param vertexOffset The offset added to each index.
     * @param firstInstance The index of the first instance.
     */
    virtual void DrawIndexed(u32 indexCount, u32 instanceCount = 1,
                             u32 firstIndex = 0, i32 vertexOffset = 0,
                             u32 firstInstance = 0) const = 0;
    /**
     * @brief Records a direct mesh task dispatch.
     *
     * @param groupCountX Number of task groups along X.
     * @param groupCountY Number of task groups along Y.
     * @param groupCountZ Number of task groups along Z.
     */
    virtual void DrawMeshTasks(u32 groupCountX, u32 groupCountY = 1,
                               u32 groupCountZ = 1) const = 0;

    /**
     * @brief Records an indirect draw from an indirect buffer.
     *
     * @param buffer The buffer holding the draw command.
     * @param drawCount The number of draws to issue.
     * @param offset The byte offset into the buffer.
     */
    template <typename T>
    void DrawIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                      u64 offset = 0) const {
        DrawIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }
    /**
     * @brief Records an indexed indirect draw from an indirect buffer.
     *
     * @param buffer The buffer holding the draw command.
     * @param drawCount The number of draws to issue.
     * @param offset The byte offset into the buffer.
     */
    template <typename T>
    void DrawIndexedIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                             u64 offset = 0) const {
        DrawIndexedIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }

    /**
     * @brief Records a counted indirect draw.
     *
     * @param buffer The buffer holding the draw commands.
     * @param maxDrawCount The maximum number of draws.
     * @param countBuffer The buffer holding the draw count.
     * @param offset The byte offset into @p buffer.
     * @param countOffset The byte offset into @p countBuffer.
     */
    template <typename T>
    void DrawIndirectCount(const IndirectBuffer<T> &buffer, u32 maxDrawCount,
                           const IndirectBuffer<u32> &countBuffer,
                           u64 offset = 0, u64 countOffset = 0) const {
        DrawIndirectCount(buffer.mImpl.get(), offset, countBuffer.mImpl.get(),
                          countOffset, maxDrawCount, sizeof(T));
    }

    /**
     * @brief Records a counted indexed indirect draw.
     *
     * @param buffer The buffer holding the draw commands.
     * @param maxDrawCount The maximum number of draws.
     * @param countBuffer The buffer holding the draw count.
     * @param offset The byte offset into @p buffer.
     * @param countOffset The byte offset into @p countBuffer.
     */
    template <typename T>
    void DrawIndexedIndirectCount(const IndirectBuffer<T> &buffer,
                                  u32 maxDrawCount,
                                  const IndirectBuffer<u32> &countBuffer,
                                  u64 offset = 0, u64 countOffset = 0) const {
        DrawIndexedIndirectCount(buffer.mImpl.get(), offset,
                                 countBuffer.mImpl.get(), countOffset,
                                 maxDrawCount, sizeof(T));
    }

    /**
     * @brief Records a memory barrier making indirect draw writes visible.
     */
    virtual void MemoryBarrierIndirect() const = 0;
    /**
     * @brief Records a full global memory barrier.
     */
    virtual void MemoryBarrier() const = 0;
    /**
     * @brief Records a memory barrier for a storage buffer.
     *
     * @param buffer The storage buffer to synchronize.
     */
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

    /**
     * @brief Fills a buffer with a 32-bit value.
     *
     * @param buffer The buffer to fill.
     * @param offset The byte offset of the range to fill.
     * @param size The size of the range in bytes.
     * @param data The 32-bit value to write.
     */
    virtual void FillBuffer(const StorageBufferImpl *buffer, u64 offset,
                            u64 size, u32 data) const = 0;

    /**
     * @brief Records an indirect mesh task dispatch.
     *
     * @param buffer The buffer holding the dispatch commands.
     * @param drawCount The number of dispatches to issue.
     * @param offset The byte offset into the buffer.
     */
    template <typename T>
    void DrawMeshTasksIndirect(const IndirectBuffer<T> &buffer, u32 drawCount,
                               u64 offset = 0) const {
        DrawMeshTasksIndirect(buffer.mImpl.get(), offset, drawCount, sizeof(T));
    }

    /**
     * @brief Records a counted indirect mesh task dispatch.
     *
     * @param buffer The buffer holding the dispatch commands.
     * @param maxDrawCount The maximum number of dispatches.
     * @param countBuffer The buffer holding the dispatch count.
     * @param offset The byte offset into @p buffer.
     * @param countOffset The byte offset into @p countBuffer.
     */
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
    /** @brief Constructor for derived command buffer implementations. */
    CommandBuffer() = default;

    /**
     * @brief Records an indirect draw call.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of draws to issue.
     * @param stride The byte stride between draw arguments.
     */
    virtual void DrawIndirect(const IndirectBufferImpl *buffer, u64 offset,
                              u32 drawCount, u32 stride) const = 0;
    /**
     * @brief Records an indexed indirect draw call.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of draws to issue.
     * @param stride The byte stride between draw arguments.
     */
    virtual void DrawIndexedIndirect(const IndirectBufferImpl *buffer,
                                     u64 offset, u32 drawCount,
                                     u32 stride) const = 0;
    /**
     * @brief Records an indirect draw call with a GPU-provided draw count.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the draw count.
     * @param countOffset The byte offset of the draw count in @p countBuffer.
     * @param maxDrawCount The maximum number of draws to issue.
     * @param stride The byte stride between draw arguments.
     */
    virtual void DrawIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                                   const IndirectBufferImpl *countBuffer,
                                   u64 countOffset, u32 maxDrawCount,
                                   u32 stride) const = 0;
    /**
     * @brief Records an indexed indirect draw call with a GPU-provided draw
     * count.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the draw count.
     * @param countOffset The byte offset of the draw count in @p countBuffer.
     * @param maxDrawCount The maximum number of draws to issue.
     * @param stride The byte stride between draw arguments.
     */
    virtual void DrawIndexedIndirectCount(const IndirectBufferImpl *buffer,
                                          u64 offset,
                                          const IndirectBufferImpl *countBuffer,
                                          u64 countOffset, u32 maxDrawCount,
                                          u32 stride) const = 0;
    /**
     * @brief Records an indirect mesh task dispatch.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of dispatches to issue.
     * @param stride The byte stride between dispatch arguments.
     */
    virtual void DrawMeshTasksIndirect(const IndirectBufferImpl *buffer,
                                       u64 offset, u32 drawCount,
                                       u32 stride) const = 0;
    /**
     * @brief Records a mesh task dispatch with a GPU-provided group count.
     *
     * @param buffer The indirect argument buffer.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the group count.
     * @param countOffset The byte offset of the group count in @p countBuffer.
     * @param maxDrawCount The maximum number of dispatches to issue.
     * @param stride The byte stride between dispatch arguments.
     */
    virtual void
    DrawMeshTasksIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                               const IndirectBufferImpl *countBuffer,
                               u64 countOffset, u32 maxDrawCount,
                               u32 stride) const = 0;
};
} // namespace SnowEngine