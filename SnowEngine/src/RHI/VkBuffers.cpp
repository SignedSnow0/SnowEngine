#include "VkBuffers.hpp"

#include "Core/Application.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkBuffer::VkBuffer(std::shared_ptr<VkCore> core, VkDeviceSize size,
                   VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
    : mCore(core), mSize(size) {
    CreateBuffer(usage, properties);
}

VkBuffer::~VkBuffer() {
    vkDestroyBuffer(mCore->GetDevice(), mBuffer, nullptr);
    vkFreeMemory(mCore->GetDevice(), mBufferMemory, nullptr);
}

void VkBuffer::CreateBuffer(VkBufferUsageFlags usage,
                            VkMemoryPropertyFlags properties) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = mSize;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VK_CHECK(
        vkCreateBuffer(mCore->GetDevice(), &bufferInfo, nullptr, &mBuffer));

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(mCore->GetDevice(), mBuffer,
                                  &memRequirements);

    mBufferMemory =
        AllocateMemory(mCore->GetPhysicalDevice(), mCore->GetDevice(),
                       properties, memRequirements);

    VK_CHECK(vkBindBufferMemory(mCore->GetDevice(), mBuffer, mBufferMemory, 0));
}

VkVertexBuffer::VkVertexBuffer(std::shared_ptr<VkCore> core, const Vertex *data,
                               u32 count)
    : VkBuffer(core, sizeof(Vertex) * count,
               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(Vertex) * count;

    VkBuffer stagingBuffer(core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(core->GetDevice(), stagingBuffer.GetMemory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->GetDevice(), stagingBuffer.GetMemory());

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkVertexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    ::VkBuffer vertexBuffers[] = {mBuffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(vkCommandBuffer->GetCommandBuffer(), 0, 1,
                           vertexBuffers, offsets);
}

void VkVertexBuffer::Draw(const std::shared_ptr<CommandBuffer> &commandBuffer,
                          uint32_t instanceCount, uint32_t firstVertex,
                          uint32_t firstInstance) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdDraw(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
              firstVertex, firstInstance);
}

VkIndexBuffer::VkIndexBuffer(std::shared_ptr<VkCore> core, const u32 *data,
                             u32 count)
    : VkBuffer(core, sizeof(u32) * count,
               VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
      mCount(count) {
    VkDeviceSize bufferSize = sizeof(u32) * count;

    VkBuffer stagingBuffer(core, bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    void *mappedData;
    vkMapMemory(core->GetDevice(), stagingBuffer.GetMemory(), 0, bufferSize, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(bufferSize));
    vkUnmapMemory(core->GetDevice(), stagingBuffer.GetMemory());

    CopyBuffer(core, stagingBuffer.GetBuffer(), mBuffer, bufferSize);
}

void VkIndexBuffer::Bind(
    const std::shared_ptr<CommandBuffer> &commandBuffer) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdBindIndexBuffer(vkCommandBuffer->GetCommandBuffer(), mBuffer, 0,
                         VK_INDEX_TYPE_UINT32);
}

void VkIndexBuffer::DrawIndexed(
    const std::shared_ptr<CommandBuffer> &commandBuffer, u32 instanceCount,
    u32 firstIndex, u32 vertexOffset, u32 firstInstance) const {
    std::shared_ptr<VkCommandBuffer> vkCommandBuffer =
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer);
    vkCmdDrawIndexed(vkCommandBuffer->GetCommandBuffer(), mCount, instanceCount,
                     firstIndex, vertexOffset, firstInstance);
}

VkUniformBuffer::VkUniformBuffer(std::shared_ptr<VkCore> core, u32 size)
    : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {}

VkUniformBuffer::VkUniformBuffer(std::shared_ptr<VkCore> core, const void *data,
                                 u32 size)
    : VkBuffer(core, size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
    Update(data, size);
}

void VkUniformBuffer::Update(const void *data, u32 size) {
    void *mappedData;
    vkMapMemory(mCore->GetDevice(), mBufferMemory, 0, mSize, 0, &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(size));
    vkUnmapMemory(mCore->GetDevice(), mBufferMemory);
}

VkStorageBuffer::VkStorageBuffer(std::shared_ptr<VkCore> core, u32 size)
    : VkBuffer(core, size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {}

VkStorageBuffer::VkStorageBuffer(std::shared_ptr<VkCore> core, const void *data,
                                 u32 size)
    : VkBuffer(core, size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
    Update(data, 0, size);
}

void VkStorageBuffer::Update(const void *data, u32 offset, u32 size) {
    void *mappedData;
    vkMapMemory(mCore->GetDevice(), mBufferMemory, offset, size, 0,
                &mappedData);
    memcpy(mappedData, data, static_cast<size_t>(size));
    vkUnmapMemory(mCore->GetDevice(), mBufferMemory);
}

void VkStorageBuffer::CopyTo(const StorageBufferImpl *dst, u32 srcOffset,
                             u32 dstOffset, u32 size) const {
    auto *vkDst = reinterpret_cast<const VkStorageBuffer *>(dst);

    CopyBuffer(mCore, mBuffer, vkDst->GetBuffer(), size, srcOffset, dstOffset);
}
} // namespace SnowEngine::Vulkan