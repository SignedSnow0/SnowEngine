#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <vulkan/vulkan.h>

#include "Graphics/CommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkCommandBuffer : public CommandBuffer {
public:
    VkCommandBuffer(std::shared_ptr<VkCore> core, uint32_t queueFamilyIndex,
                    uint32_t commandBufferCount = 1);
    ~VkCommandBuffer();

    uint32_t GetCurrentFrameIndex() const override {
        return mCurrentCommandBufferIndex;
    }
    inline ::VkCommandBuffer GetCommandBuffer() const {
        return mCommandBuffers[mCurrentCommandBufferIndex];
    }
    inline ::VkCommandBuffer GetCommandBuffer(uint32_t index) const {
        return mCommandBuffers[index];
    }
    inline uint32_t GetCurrentCommandBufferIndex() const {
        return mCurrentCommandBufferIndex;
    }

    void Begin(uint32_t index = 0) override;
    void End() override;

    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1,
              uint32_t firstVertex = 0,
              uint32_t firstInstance = 0) const override;

private:
    void CreateCommandPool(VkDevice device, uint32_t queueFamilyIndex);
    void CreateCommandBuffers(VkDevice device, uint32_t commandBufferCount);

    std::shared_ptr<VkCore> mCore;

    uint32_t mCurrentCommandBufferIndex{0};
    VkCommandPool mCommandPool;
    std::vector<::VkCommandBuffer> mCommandBuffers;
};
} // namespace SnowEngine::Vulkan