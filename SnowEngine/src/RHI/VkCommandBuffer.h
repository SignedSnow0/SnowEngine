#pragma once

#include <memory>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"

namespace SnowEngine::Vulkan {
class VkCore;

class VkCommandBuffer : public CommandBuffer {
public:
    VkCommandBuffer(std::shared_ptr<VkCore> core, u32 queueFamilyIndex,
                    u32 commandBufferCount = 1,
                    const std::string &debugName = "");
    ~VkCommandBuffer();

    u32 GetCurrentFrameIndex() const override {
        return mCurrentCommandBufferIndex;
    }
    inline ::VkCommandBuffer GetCommandBuffer() const {
        return mCommandBuffers[mCurrentCommandBufferIndex];
    }
    inline ::VkCommandBuffer GetCommandBuffer(u32 index) const {
        return mCommandBuffers[index];
    }
    inline u32 GetCurrentCommandBufferIndex() const {
        return mCurrentCommandBufferIndex;
    }

    void WaitForFrame(u32 frameIndex = 0) override;
    b8 IsFrameComplete(u32 frameIndex = 0) const override;
    inline VkFence GetFence(u32 frameIndex) const {
        return mInFlightFences[frameIndex];
    }

    void Begin(u32 frameIndex = 0) override;
    void End() override;

    void BeginDebugLabel(const std::string &labelName) override;
    void EndDebugLabel() override;

    void BeginRendering(const RenderTargets &targets, uvec2 extent,
                        ivec2 offset = {0, 0}) override;
    void EndRendering() override;

    void Draw(u32 vertexCount, u32 instanceCount = 1, u32 firstVertex = 0,
              u32 firstInstance = 0) const override;

    void DrawIndexed(u32 indexCount, u32 instanceCount = 1, u32 firstIndex = 0,
                     i32 vertexOffset = 0,
                     u32 firstInstance = 0) const override;

    void DrawMeshTasks(u32 groupCountX, u32 groupCountY = 1,
                       u32 groupCountZ = 1) const override;

    void MemoryBarrierIndirect() const override;
    void MemoryBarrier() const override;
    void BufferMemoryBarrier(const StorageBufferImpl *buffer) const override;

    void PipelineBarrier(
        const std::vector<ImageBarrierInfo> &imageBarriers,
        const std::vector<const StorageBufferImpl *> &bufferBarriers) override;

    void FillBuffer(const StorageBufferImpl *buffer, u64 offset, u64 size,
                    u32 data) const override;

protected:
    void DrawIndirect(const IndirectBufferImpl *buffer, u64 offset,
                      u32 drawCount, u32 stride) const override;
    void DrawIndexedIndirect(const IndirectBufferImpl *buffer, u64 offset,
                             u32 drawCount, u32 stride) const override;
    void DrawIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                           const IndirectBufferImpl *countBuffer,
                           u64 countOffset, u32 maxDrawCount,
                           u32 stride) const override;
    void DrawIndexedIndirectCount(const IndirectBufferImpl *buffer, u64 offset,
                                  const IndirectBufferImpl *countBuffer,
                                  u64 countOffset, u32 maxDrawCount,
                                  u32 stride) const override;
    void DrawMeshTasksIndirect(const IndirectBufferImpl *buffer, u64 offset,
                               u32 drawCount, u32 stride) const override;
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