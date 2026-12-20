#pragma once

#include <memory>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"

namespace SnowEngine::Vulkan {
class VkCore;

/**
 * @brief Vulkan implementation of CommandBuffer managing one command buffer
 * and fence per frame in flight.
 */
class VkCommandBuffer : public CommandBuffer {
public:
    /**
     * @brief Creates the command pool, command buffers, and in-flight fences.
     *
     * @param core The Vulkan core.
     * @param queueFamilyIndex The queue family the command pool belongs to.
     * @param commandBufferCount The number of frames in flight.
     * @param debugName An optional debug name.
     */
    VkCommandBuffer(std::shared_ptr<VkCore> core, u32 queueFamilyIndex,
                    u32 commandBufferCount = 1,
                    const std::string &debugName = "");
    /** @brief Releases the command buffer. */
    ~VkCommandBuffer();

    /**
     * @brief Gets the frame-in-flight index currently being recorded.
     *
     * @return u32 The current command buffer index.
     */
    u32 GetCurrentFrameIndex() const override {
        return mCurrentCommandBufferIndex;
    }
    /**
     * @brief Gets the Vulkan command buffer currently being recorded.
     *
     * @return ::VkCommandBuffer The current command buffer.
     */
    inline ::VkCommandBuffer GetCommandBuffer() const {
        return mCommandBuffers[mCurrentCommandBufferIndex];
    }
    /**
     * @brief Gets the Vulkan command buffer for a frame index.
     *
     * @param index The command buffer index.
     * @return ::VkCommandBuffer The command buffer at @p index.
     */
    inline ::VkCommandBuffer GetCommandBuffer(u32 index) const {
        return mCommandBuffers[index];
    }
    /**
     * @brief Gets the frame-in-flight index currently being recorded.
     *
     * @return u32 The current command buffer index.
     */
    inline u32 GetCurrentCommandBufferIndex() const {
        return mCurrentCommandBufferIndex;
    }

    /**
     * @brief Blocks until the fence of a frame in flight signals.
     *
     * @param frameIndex The frame-in-flight index.
     */
    void WaitForFrame(u32 frameIndex = 0) override;
    /**
     * @brief Checks whether the fence of a frame in flight has signaled.
     *
     * @param frameIndex The frame-in-flight index.
     * @return b8 True if the frame is complete.
     */
    b8 IsFrameComplete(u32 frameIndex = 0) const override;
    /**
     * @brief Gets the fence associated with a frame in flight.
     *
     * @param frameIndex The frame-in-flight index.
     * @return VkFence The in-flight fence.
     */
    inline VkFence GetFence(u32 frameIndex) const {
        return mInFlightFences[frameIndex];
    }

    /**
     * @brief Begins recording the command buffer for a frame.
     *
     * @param frameIndex The frame-in-flight index to record.
     */
    void Begin(u32 frameIndex = 0) override;
    /**
     * @brief Ends recording the current command buffer.
     */
    void End() override;

    /**
     * @brief Opens a Vulkan debug utils label region.
     *
     * @param labelName The label name.
     */
    void BeginDebugLabel(const std::string &labelName) override;
    /**
     * @brief Closes the current debug utils label region.
     */
    void EndDebugLabel() override;

    /**
     * @brief Begins dynamic rendering with the given render targets.
     *
     * @param targets The color, depth, and stencil render targets.
     * @param extent The render area extent.
     * @param offset The render area offset.
     */
    void BeginRendering(const RenderTargets &targets, uvec2 extent,
                        ivec2 offset = {0, 0}) override;
    /**
     * @brief Ends the active dynamic rendering scope.
     */
    void EndRendering() override;

    /**
     * @brief Records a non-indexed draw call.
     *
     * @param vertexCount The number of vertices to draw.
     * @param instanceCount The number of instances to draw.
     * @param firstVertex The index of the first vertex.
     * @param firstInstance The index of the first instance.
     */
    void Draw(u32 vertexCount, u32 instanceCount = 1, u32 firstVertex = 0,
              u32 firstInstance = 0) const override;

    /**
     * @brief Records an indexed draw call.
     *
     * @param indexCount The number of indices to draw.
     * @param instanceCount The number of instances to draw.
     * @param firstIndex The index of the first index.
     * @param vertexOffset The offset added to each index.
     * @param firstInstance The index of the first instance.
     */
    void DrawIndexed(u32 indexCount, u32 instanceCount = 1, u32 firstIndex = 0,
                     i32 vertexOffset = 0,
                     u32 firstInstance = 0) const override;

    /**
     * @brief Records a direct mesh task dispatch.
     *
     * @param groupCountX Number of task groups along X.
     * @param groupCountY Number of task groups along Y.
     * @param groupCountZ Number of task groups along Z.
     */
    void DrawMeshTasks(u32 groupCountX, u32 groupCountY = 1,
                       u32 groupCountZ = 1) const override;

    /**
     * @brief Records a memory barrier making indirect draw writes visible.
     */
    void MemoryBarrierIndirect() const override;
    /**
     * @brief Records a global memory barrier.
     */
    void MemoryBarrier() const override;
    /**
     * @brief Records a memory barrier for a storage buffer.
     *
     * @param buffer The storage buffer to synchronize.
     */
    void BufferMemoryBarrier(const StorageBufferImpl *buffer) const override;

    /**
     * @brief Records image layout transitions and buffer memory barriers.
     *
     * @param imageBarriers The image barriers to record.
     * @param bufferBarriers The storage buffers to synchronize.
     */
    void PipelineBarrier(
        const std::vector<ImageBarrierInfo> &imageBarriers,
        const std::vector<const StorageBufferImpl *> &bufferBarriers) override;

    /**
     * @brief Records a buffer fill with a 32-bit value.
     *
     * @param buffer The buffer to fill.
     * @param offset The byte offset of the range to fill.
     * @param size The size of the range in bytes.
     * @param data The 32-bit value to write.
     */
    void FillBuffer(const StorageBufferImpl *buffer, u64 offset, u64 size,
                    u32 data) const override;

protected:
    /**
     * @brief Records an indirect draw call.
     *
     * @param buffer The indirect buffer holding the draw commands.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of draws to issue.
     * @param stride The size of one draw command in bytes.
     */
    void DrawIndirect(const IndirectBufferImpl *buffer, u64 offset,
                      u32 drawCount, u32 stride) const override;
    /**
     * @brief Records an indexed indirect draw call.
     *
     * @param buffer The indirect buffer holding the draw commands.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of draws to issue.
     * @param stride The size of one draw command in bytes.
     */
    void DrawIndexedIndirect(const IndirectBufferImpl *buffer, u64 offset,
                             u32 drawCount, u32 stride) const override;
    /**
     * @brief Records a counted indirect draw call.
     *
     * @param buffer The indirect buffer holding the draw commands.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the draw count.
     * @param countOffset The byte offset into @p countBuffer.
     * @param maxDrawCount The maximum number of draws.
     * @param stride The size of one draw command in bytes.
     */
    void DrawIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                           const IndirectBufferImpl *countBuffer,
                           u64 countOffset, u32 maxDrawCount,
                           u32 stride) const override;
    /**
     * @brief Records a counted indexed indirect draw call.
     *
     * @param buffer The indirect buffer holding the draw commands.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the draw count.
     * @param countOffset The byte offset into @p countBuffer.
     * @param maxDrawCount The maximum number of draws.
     * @param stride The size of one draw command in bytes.
     */
    void DrawIndexedIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                                  const IndirectBufferImpl *countBuffer,
                                  u64 countOffset, u32 maxDrawCount,
                                  u32 stride) const override;
    /**
     * @brief Records an indirect mesh task dispatch.
     *
     * @param buffer The indirect buffer holding the dispatch commands.
     * @param offset The byte offset into @p buffer.
     * @param drawCount The number of dispatches to issue.
     * @param stride The size of one dispatch command in bytes.
     */
    void DrawMeshTasksIndirect(const IndirectBufferImpl *buffer, u64 offset,
                               u32 drawCount, u32 stride) const override;
    /**
     * @brief Records a counted indirect mesh task dispatch.
     *
     * @param buffer The indirect buffer holding the dispatch commands.
     * @param offset The byte offset into @p buffer.
     * @param countBuffer The buffer holding the dispatch count.
     * @param countOffset The byte offset into @p countBuffer.
     * @param maxDrawCount The maximum number of dispatches.
     * @param stride The size of one dispatch command in bytes.
     */
    void DrawMeshTasksIndirectCount(const IndirectBufferImpl *buffer,
                                    u64 offset,
                                    const IndirectBufferImpl *countBuffer,
                                    u64 countOffset, u32 maxDrawCount,
                                    u32 stride) const override;

private:
    void CreateCommandPool(VkDevice device, u32 queueFamilyIndex);
    void CreateCommandBuffers(VkDevice device, u32 commandBufferCount);

    std::shared_ptr<VkCore> mCore;

    u32 mCurrentCommandBufferIndex{0};
    VkCommandPool mCommandPool;
    std::vector<::VkCommandBuffer> mCommandBuffers;
    std::vector<VkFence> mInFlightFences;
};
} // namespace SnowEngine::Vulkan
