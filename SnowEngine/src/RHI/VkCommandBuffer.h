#pragma once

#include "VkBuffers.h"
#include "VkCore.h"
#include "VkDescriptorSet.h"
#include "VkGraphicsPipeline.h"
#include "VkRenderPass.h"
#include "VkSurface.h"

namespace SnowEngine {
class VkCommandBuffer {
public:
    VkCommandBuffer(std::shared_ptr<VkCore> core, uint32_t queueFamilyIndex,
                    uint32_t commandBufferCount = 1);
    ~VkCommandBuffer();

    ::VkCommandBuffer CommandBuffer() const {
        return mCommandBuffers[mCurrentCommandBufferIndex];
    }
    ::VkCommandBuffer CommandBuffer(uint32_t index) const {
        return mCommandBuffers[index];
    }
    uint32_t CurrentCommandBufferIndex() const {
        return mCurrentCommandBufferIndex;
    }

    void BeginCommandBuffer(uint32_t index = 0);
    void EndCommandBuffer();
    void BeginRenderPass(const VkRenderPass *renderPass,
                         const VkFramebuffer *framebuffer,
                         const std::vector<VkClearValue> &clearValues) const;
    void EndRenderPass() const;
    void BindPipeline(const VkGraphicsPipeline *pipeline, VkExtent2D extent,
                      VkExtent2D offset) const;

    void BindVertexBuffer(const VkVertexBuffer *vertexBuffer) const;
    void BindIndexBuffer(const VkIndexBuffer *indexBuffer) const;
    void Draw(uint32_t vertexCount, uint32_t instanceCount = 1,
              uint32_t firstVertex = 0, uint32_t firstInstance = 0) const;
    void Draw(const VkVertexBuffer *vertexBuffer, uint32_t instanceCount = 1,
              uint32_t firstVertex = 0, uint32_t firstInstance = 0) const;
    void DrawIndexed(const VkVertexBuffer *vertexBuffer,
                     const VkIndexBuffer *indexBuffer,
                     uint32_t instanceCount = 1, uint32_t firstIndex = 0,
                     int32_t vertexOffset = 0,
                     uint32_t firstInstance = 0) const;

    void BindDescriptorSet(const VkGraphicsPipeline *pipeline,
                           const VkDescriptorSet *descriptorSet) const;

    template <typename T>
    void PushConstant(const VkGraphicsPipeline *pipeline,
                      const std::string &name, const T &data) const {
        std::map<std::string,
                 std::pair<VkShaderStageFlags, VkPushConstantRange>>
            pushConstantRanges = pipeline->PushConstantRanges();

        auto it = pushConstantRanges.find(name);
        if (it == pushConstantRanges.end()) {
            LOG_WARNING("Push constant not found: {}", name);
            return;
        }
        auto &[stageFlags, range] = it->second;

        if (sizeof(T) != range.size) {
            LOG_WARNING(
                "Push constant size does not match defined range for: {}. "
                "Defined size: {}, Pushed size: {}",
                name, range.size, sizeof(T));
        }

        vkCmdPushConstants(mCommandBuffers[mCurrentCommandBufferIndex],
                           pipeline->Layout(), stageFlags, range.offset,
                           sizeof(T), &data);
    }

private:
    void CreateCommandPool(VkDevice device, uint32_t queueFamilyIndex);
    void CreateCommandBuffers(VkDevice device, uint32_t commandBufferCount);

    std::shared_ptr<VkCore> mCore;

    uint32_t mCurrentCommandBufferIndex{0};
    VkCommandPool mCommandPool;
    std::vector<::VkCommandBuffer> mCommandBuffers;
};
} // namespace SnowEngine