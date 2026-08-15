#include "VkCommandBuffer.h"

namespace SnowEngine::Vulkan {
VkCommandBuffer::VkCommandBuffer(std::shared_ptr<VkCore> core,
                                 uint32_t queueFamilyIndex,
                                 uint32_t commandBufferCount)
    : mCore(core) {
    CreateCommandPool(mCore->GetDevice(), queueFamilyIndex);
    CreateCommandBuffers(mCore->GetDevice(), commandBufferCount);
}

VkCommandBuffer::~VkCommandBuffer() {
    vkFreeCommandBuffers(mCore->GetDevice(), mCommandPool,
                         static_cast<uint32_t>(mCommandBuffers.size()),
                         mCommandBuffers.data());

    vkDestroyCommandPool(mCore->GetDevice(), mCommandPool, nullptr);
}

void VkCommandBuffer::Begin(uint32_t index) {
    VK_CHECK(vkResetCommandBuffer(mCommandBuffers[index], 0));

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    VK_CHECK(vkBeginCommandBuffer(mCommandBuffers[index], &beginInfo));

    mCurrentCommandBufferIndex = index;
}

void VkCommandBuffer::End() {
    VK_CHECK(vkEndCommandBuffer(mCommandBuffers[mCurrentCommandBufferIndex]));
}

void VkCommandBuffer::Draw(uint32_t vertexCount, uint32_t instanceCount,
                           uint32_t firstVertex, uint32_t firstInstance) const {
    vkCmdDraw(mCommandBuffers[mCurrentCommandBufferIndex], vertexCount,
              instanceCount, firstVertex, firstInstance);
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
} // namespace SnowEngine::Vulkan