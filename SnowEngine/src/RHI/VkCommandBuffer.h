#pragma once

#include "VkBuffers.h"
#include "VkCore.h"
#include "VkGraphicsPipeline.h"
#include "VkRenderPass.h"
#include "VkSurface.h"

namespace SnowEngine {
class VkCommandBuffer {
public:
    VkCommandBuffer(VkCore *core, uint32_t queueFamilyIndex,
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
                         const VkSurface *surface,
                         const std::vector<VkClearValue> &clearValues) const;

    void BeginRenderPass(const VkRenderPass *renderPass,
                         const VkFramebuffer *framebuffer,
                         const std::vector<VkClearValue> &clearValues) const;
    void EndRenderPass() const;
    void BindPipeline(const VkGraphicsPipeline *pipeline, VkExtent2D extent,
                      VkExtent2D offset) const;
    void Draw(VkVertexBuffer *vertexBuffer, uint32_t instanceCount = 1,
              uint32_t firstVertex = 0, uint32_t firstInstance = 0) const;
    void DrawIndexed(VkVertexBuffer *vertexBuffer, VkIndexBuffer *indexBuffer,
                     uint32_t instanceCount = 1, uint32_t firstIndex = 0,
                     int32_t vertexOffset = 0,
                     uint32_t firstInstance = 0) const;

    void BindDescriptorSet(const VkGraphicsPipeline *pipeline,
                           const VkDescriptorSet *descriptorSet,
                           uint32_t setIndex = 0) const;

private:
    void CreateCommandPool(VkDevice device, uint32_t queueFamilyIndex);
    void CreateCommandBuffers(VkDevice device, uint32_t commandBufferCount);

    VkCore *mCore;

    uint32_t mCurrentCommandBufferIndex{0};
    VkCommandPool mCommandPool;
    std::vector<::VkCommandBuffer> mCommandBuffers;
};
} // namespace SnowEngine