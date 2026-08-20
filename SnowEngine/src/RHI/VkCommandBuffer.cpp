#include "VkCommandBuffer.h"

namespace SnowEngine::Vulkan {
VkCommandBuffer::VkCommandBuffer(std::shared_ptr<VkCore> core,
                                 u32 queueFamilyIndex, u32 commandBufferCount)
    : mCore(core) {
    CreateCommandPool(mCore->GetDevice(), queueFamilyIndex);
    CreateCommandBuffers(mCore->GetDevice(), commandBufferCount);
}

VkCommandBuffer::~VkCommandBuffer() {
    vkFreeCommandBuffers(mCore->GetDevice(), mCommandPool,
                         static_cast<u32>(mCommandBuffers.size()),
                         mCommandBuffers.data());

    vkDestroyCommandPool(mCore->GetDevice(), mCommandPool, nullptr);
}

void VkCommandBuffer::Begin(u32 index) {
    VK_CHECK(vkResetCommandBuffer(mCommandBuffers[index], 0));

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    VK_CHECK(vkBeginCommandBuffer(mCommandBuffers[index], &beginInfo));

    mCurrentCommandBufferIndex = index;
}

void VkCommandBuffer::End() {
    VK_CHECK(vkEndCommandBuffer(mCommandBuffers[mCurrentCommandBufferIndex]));
}

void VkCommandBuffer::Draw(u32 vertexCount, u32 instanceCount, u32 firstVertex,
                           u32 firstInstance) const {
    vkCmdDraw(mCommandBuffers[mCurrentCommandBufferIndex], vertexCount,
              instanceCount, firstVertex, firstInstance);
}

void VkCommandBuffer::CreateCommandPool(VkDevice device, u32 queueFamilyIndex) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, &mCommandPool));
}

void VkCommandBuffer::CreateCommandBuffers(VkDevice device,
                                           u32 commandBufferCount) {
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