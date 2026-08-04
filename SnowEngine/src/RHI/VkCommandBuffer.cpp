#include "VkCommandBuffer.h"

namespace SnowEngine {
VkCommandBuffer::VkCommandBuffer(VkCore *core, uint32_t queueFamilyIndex,
                                 uint32_t commandBufferCount)
    : mCore(core) {
    CreateCommandPool(mCore->Device(), queueFamilyIndex);
    CreateCommandBuffers(mCore->Device(), commandBufferCount);
}

VkCommandBuffer::~VkCommandBuffer() {
    vkFreeCommandBuffers(mCore->Device(), mCommandPool,
                         static_cast<uint32_t>(mCommandBuffers.size()),
                         mCommandBuffers.data());

    vkDestroyCommandPool(mCore->Device(), mCommandPool, nullptr);
}

void VkCommandBuffer::BeginCommandBuffer(uint32_t index) {
    VK_CHECK(vkResetCommandBuffer(mCommandBuffers[index], 0));

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    VK_CHECK(vkBeginCommandBuffer(mCommandBuffers[index], &beginInfo));

    mCurrentCommandBufferIndex = index;
}

void VkCommandBuffer::EndCommandBuffer() {
    VK_CHECK(vkEndCommandBuffer(mCommandBuffers[mCurrentCommandBufferIndex]));
}

void VkCommandBuffer::BeginRenderPass(
    const VkRenderPass *renderPass, const VkSurface *surface,
    const std::vector<VkClearValue> &clearValues) const {
    ::VkFramebuffer framebuffer =
        surface->Framebuffer(mCurrentCommandBufferIndex)->Framebuffer();

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass->RenderPass();
    renderPassInfo.framebuffer = framebuffer;
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = surface->Extent();
    renderPassInfo.clearValueCount = clearValues.size();
    renderPassInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(mCommandBuffers[mCurrentCommandBufferIndex],
                         &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
}

void VkCommandBuffer::BeginRenderPass(
    const VkRenderPass *renderPass, const VkFramebuffer *framebuffer,
    const std::vector<VkClearValue> &clearValues) const {
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass->RenderPass();
    renderPassInfo.framebuffer = framebuffer->Framebuffer();
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = framebuffer->Extent();
    renderPassInfo.clearValueCount = clearValues.size();
    renderPassInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(mCommandBuffers[mCurrentCommandBufferIndex],
                         &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
}

void VkCommandBuffer::EndRenderPass() const {
    vkCmdEndRenderPass(mCommandBuffers[mCurrentCommandBufferIndex]);
}

void VkCommandBuffer::BindPipeline(const VkGraphicsPipeline *pipeline,
                                   VkExtent2D extent, VkExtent2D offset) const {
    vkCmdBindPipeline(mCommandBuffers[mCurrentCommandBufferIndex],
                      VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->Pipeline());

    VkViewport viewport{};
    viewport.x = static_cast<float>(offset.width);
    viewport.y = static_cast<float>(offset.height);
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(mCommandBuffers[mCurrentCommandBufferIndex], 0, 1,
                     &viewport);

    VkRect2D scissor{};
    scissor.offset = {static_cast<int32_t>(offset.width),
                      static_cast<int32_t>(offset.height)};
    scissor.extent = extent;
    vkCmdSetScissor(mCommandBuffers[mCurrentCommandBufferIndex], 0, 1,
                    &scissor);
}

void VkCommandBuffer::Draw(VkVertexBuffer *vertexBuffer, uint32_t instanceCount,
                           uint32_t firstVertex, uint32_t firstInstance) const {
    ::VkBuffer vertexBuffers[] = {vertexBuffer->Buffer()};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(mCommandBuffers[mCurrentCommandBufferIndex], 0, 1,
                           vertexBuffers, offsets);

    vkCmdDraw(mCommandBuffers[mCurrentCommandBufferIndex],
              vertexBuffer->Count(), instanceCount, firstVertex, firstInstance);
}

void VkCommandBuffer::DrawIndexed(VkVertexBuffer *vertexBuffer,
                                  VkIndexBuffer *indexBuffer,
                                  uint32_t instanceCount, uint32_t firstIndex,
                                  int32_t vertexOffset,
                                  uint32_t firstInstance) const {
    ::VkBuffer vertexBuffers[] = {vertexBuffer->Buffer()};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(mCommandBuffers[mCurrentCommandBufferIndex], 0, 1,
                           vertexBuffers, offsets);

    vkCmdBindIndexBuffer(mCommandBuffers[mCurrentCommandBufferIndex],
                         indexBuffer->Buffer(), 0, VK_INDEX_TYPE_UINT32);

    vkCmdDrawIndexed(mCommandBuffers[mCurrentCommandBufferIndex],
                     indexBuffer->Count(), instanceCount, firstIndex,
                     vertexOffset, firstInstance);
}

void VkCommandBuffer::CreateCommandPool(VkDevice device,
                                        uint32_t queueFamilyIndex) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, &mCommandPool));
}

void VkCommandBuffer::CreateCommandBuffers(VkDevice device,
                                           uint32_t commandBufferCount) {
    mCommandBuffers.resize(commandBufferCount);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = mCommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = commandBufferCount;

    VK_CHECK(
        vkAllocateCommandBuffers(device, &allocInfo, mCommandBuffers.data()));
}

void VkCommandBuffer::BindDescriptorSet(const VkGraphicsPipeline *pipeline,
                                        const VkDescriptorSet *descriptorSet,
                                        uint32_t setIndex) const {
    ::VkDescriptorSet descriptorSetHandle =
        descriptorSet->DescriptorSet(mCurrentCommandBufferIndex);

    vkCmdBindDescriptorSets(mCommandBuffers[mCurrentCommandBufferIndex],
                            VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->Layout(),
                            setIndex, 1, &descriptorSetHandle, 0, nullptr);
}
} // namespace SnowEngine