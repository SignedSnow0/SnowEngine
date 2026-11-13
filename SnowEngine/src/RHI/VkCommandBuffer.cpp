#include "VkCommandBuffer.h"

#include "Core/Logger.h"
#include "Graphics/Renderer/Types.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"
#include "RHI/VkImage.h"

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

void VkCommandBuffer::Begin(u32 frameIndex) {
    VK_CHECK(vkResetCommandBuffer(mCommandBuffers[frameIndex], 0));

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    VK_CHECK(vkBeginCommandBuffer(mCommandBuffers[frameIndex], &beginInfo));

    mCurrentCommandBufferIndex = frameIndex;
}

void VkCommandBuffer::End() {
    VK_CHECK(vkEndCommandBuffer(mCommandBuffers[mCurrentCommandBufferIndex]));
}

void VkCommandBuffer::BeginRendering(const RenderingTargets &targets,
                                     uvec2 extent, ivec2 offset) {
    std::vector<VkRenderingAttachmentInfo> colorAttachments{};
    colorAttachments.reserve(targets.ColorTargets.size());
    for (const RenderImage &colorTarget : targets.ColorTargets) {
        const auto *vkImage = reinterpret_cast<VkImage *>(colorTarget.Image);
        const auto *vkClearValues =
            reinterpret_cast<const VkClearValue *>(&colorTarget.ClearValue);

        VkImageView imageView = vkImage->GetImageView();
        VkImageLayout imageLayout = vkImage->GetLayout();
        if (colorTarget.MipLevel > 0) {
            imageView = vkImage->GetMipImageView(colorTarget.MipLevel);
            imageLayout = vkImage->GetLayout(colorTarget.MipLevel);
        } else if (colorTarget.ArrayLayer > 0) {
            imageView = vkImage->GetArrayImageView(colorTarget.ArrayLayer);
        }

        VkRenderingAttachmentInfo colorAttachment{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = imageView,
            .imageLayout = imageLayout,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = *vkClearValues,
        };
        colorAttachments.push_back(colorAttachment);
    }

    VkRenderingAttachmentInfo depthAttachment{};
    if (targets.DepthTarget.Image) {
        const auto *vkImage =
            reinterpret_cast<VkImage *>(targets.DepthTarget.Image);
        const auto *vkClearValues = reinterpret_cast<const VkClearValue *>(
            &targets.DepthTarget.ClearValue);

        VkImageView imageView = vkImage->GetImageView();
        VkImageLayout imageLayout = vkImage->GetLayout();
        if (targets.DepthTarget.MipLevel > 0) {
            imageView = vkImage->GetMipImageView(targets.DepthTarget.MipLevel);
            imageLayout = vkImage->GetLayout(targets.DepthTarget.MipLevel);
        } else if (targets.DepthTarget.ArrayLayer > 0) {
            imageView =
                vkImage->GetArrayImageView(targets.DepthTarget.ArrayLayer);
        }

        depthAttachment = VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = imageView,
            .imageLayout = imageLayout,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = *vkClearValues,
        };
    }

    VkRenderingAttachmentInfo stencilAttachment{};
    if (targets.StencilTarget.Image) {
        const auto *vkImage =
            reinterpret_cast<VkImage *>(targets.StencilTarget.Image);
        const auto *vkClearValues = reinterpret_cast<const VkClearValue *>(
            &targets.StencilTarget.ClearValue);

        VkImageView imageView = vkImage->GetImageView();
        VkImageLayout imageLayout = vkImage->GetLayout();
        if (targets.StencilTarget.MipLevel > 0) {
            imageView =
                vkImage->GetMipImageView(targets.StencilTarget.MipLevel);
            imageLayout = vkImage->GetLayout(targets.StencilTarget.MipLevel);
        } else if (targets.StencilTarget.ArrayLayer > 0) {
            imageView =
                vkImage->GetArrayImageView(targets.StencilTarget.ArrayLayer);
        }

        stencilAttachment = VkRenderingAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = imageView,
            .imageLayout = imageLayout,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = *vkClearValues,
        };
    }

    VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea{
            .offset = {offset.x, offset.y},
            .extent = {extent.x, extent.y},
        },
        .layerCount = 1,
        .colorAttachmentCount = static_cast<u32>(colorAttachments.size()),
        .pColorAttachments = colorAttachments.data(),
        .pDepthAttachment =
            targets.DepthTarget.Image ? &depthAttachment : nullptr,
        .pStencilAttachment =
            targets.StencilTarget.Image ? &stencilAttachment : nullptr,
    };

    vkCmdBeginRendering(mCommandBuffers[mCurrentCommandBufferIndex],
                        &renderingInfo);
}

void VkCommandBuffer::EndRendering() {
    vkCmdEndRendering(mCommandBuffers[mCurrentCommandBufferIndex]);
}

void VkCommandBuffer::Draw(u32 vertexCount, u32 instanceCount, u32 firstVertex,
                           u32 firstInstance) const {
    vkCmdDraw(mCommandBuffers[mCurrentCommandBufferIndex], vertexCount,
              instanceCount, firstVertex, firstInstance);
}

void VkCommandBuffer::DrawIndexed(u32 indexCount, u32 instanceCount,
                                  u32 firstIndex, i32 vertexOffset,
                                  u32 firstInstance) const {
    vkCmdDrawIndexed(mCommandBuffers[mCurrentCommandBufferIndex], indexCount,
                     instanceCount, firstIndex, vertexOffset, firstInstance);
}

void VkCommandBuffer::DrawMeshTasks(u32 groupCountX, u32 groupCountY,
                                    u32 groupCountZ) const {
    vkCmdDrawMeshTasksEXT(mCommandBuffers[mCurrentCommandBufferIndex],
                          groupCountX, groupCountY, groupCountZ);
}

void VkCommandBuffer::DrawIndirect(const IndirectBufferImpl *buffer, u64 offset,
                                   u32 drawCount, u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer)->GetBuffer();

    vkCmdDrawIndirect(mCommandBuffers[mCurrentCommandBufferIndex], vkBuffer,
                      offset, drawCount, stride);
}

void VkCommandBuffer::DrawIndexedIndirect(const IndirectBufferImpl *buffer,
                                          u64 offset, u32 drawCount,
                                          u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer)->GetBuffer();

    vkCmdDrawIndexedIndirect(mCommandBuffers[mCurrentCommandBufferIndex],
                             vkBuffer, offset, drawCount, stride);
}

void VkCommandBuffer::DrawIndirectCount(const IndirectBufferImpl *buffer,
                                        u64 offset,
                                        const IndirectBufferImpl *countBuffer,
                                        u64 countOffset, u32 maxDrawCount,
                                        u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer);
    auto vkCountBuffer = static_cast<const VkIndirectBuffer *>(countBuffer);

    vkCmdDrawIndirectCount(
        mCommandBuffers[mCurrentCommandBufferIndex], vkBuffer->GetBuffer(),
        offset, vkCountBuffer->GetBuffer(), countOffset, maxDrawCount, stride);
}

void VkCommandBuffer::DrawIndexedIndirectCount(
    const IndirectBufferImpl *buffer, u64 offset,
    const IndirectBufferImpl *countBuffer, u64 countOffset, u32 maxDrawCount,
    u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer);
    auto vkCountBuffer = static_cast<const VkIndirectBuffer *>(countBuffer);

    vkCmdDrawIndexedIndirectCount(
        mCommandBuffers[mCurrentCommandBufferIndex], vkBuffer->GetBuffer(),
        offset, vkCountBuffer->GetBuffer(), countOffset, maxDrawCount, stride);
}

void VkCommandBuffer::DrawMeshTasksIndirect(const IndirectBufferImpl *buffer,
                                            u64 offset, u32 drawCount,
                                            u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer);

    vkCmdDrawMeshTasksIndirectEXT(mCommandBuffers[mCurrentCommandBufferIndex],
                                  vkBuffer->GetBuffer(), offset, drawCount,
                                  stride);
}

void VkCommandBuffer::DrawMeshTasksIndirectCount(
    const IndirectBufferImpl *buffer, u64 offset,
    const IndirectBufferImpl *countBuffer, u64 countOffset, u32 maxDrawCount,
    u32 stride) const {
    auto vkBuffer = static_cast<const VkIndirectBuffer *>(buffer);
    auto vkCountBuffer = static_cast<const VkIndirectBuffer *>(countBuffer);

    vkCmdDrawMeshTasksIndirectCountEXT(
        mCommandBuffers[mCurrentCommandBufferIndex], vkBuffer->GetBuffer(),
        offset, vkCountBuffer->GetBuffer(), countOffset, maxDrawCount, stride);
}

void VkCommandBuffer::MemoryBarrierIndirect() const {
    VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask =
            VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
        .dstAccessMask = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
    };

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &barrier,
    };

    vkCmdPipelineBarrier2(mCommandBuffers[mCurrentCommandBufferIndex],
                          &dependencyInfo);
}

void VkCommandBuffer::MemoryBarrier() const {
    VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask =
            VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    };

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &barrier,
    };

    vkCmdPipelineBarrier2(mCommandBuffers[mCurrentCommandBufferIndex],
                          &dependencyInfo);
}

void VkCommandBuffer::BufferMemoryBarrier(
    const StorageBufferImpl *buffer) const {
    const auto *vkBuffer = reinterpret_cast<const VkStorageBuffer *>(buffer);

    VkBufferMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT |
                         VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
        .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                         VK_ACCESS_2_SHADER_WRITE_BIT |
                         VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = vkBuffer->GetBuffer(),
        .offset = 0,
        .size = VK_WHOLE_SIZE,
    };

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &barrier,
        .imageMemoryBarrierCount = 0,
        .pImageMemoryBarriers = nullptr,
    };

    vkCmdPipelineBarrier2(mCommandBuffers[mCurrentCommandBufferIndex],
                          &dependencyInfo);
}

void VkCommandBuffer::FillBuffer(const StorageBufferImpl *buffer, u64 offset,
                                 u64 size, u32 data) const {
    const auto *vkBuffer = reinterpret_cast<const VkStorageBuffer *>(buffer);

    vkCmdFillBuffer(mCommandBuffers[mCurrentCommandBufferIndex],
                    vkBuffer->GetBuffer(), offset, size, data);
}

void VkCommandBuffer::CreateCommandPool(VkDevice device, u32 queueFamilyIndex) {
    VkCommandPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queueFamilyIndex,
    };

    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, &mCommandPool));
}

void VkCommandBuffer::CreateCommandBuffers(VkDevice device,
                                           u32 commandBufferCount) {
    mCommandBuffers.resize(commandBufferCount);

    VkCommandBufferAllocateInfo allocInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = mCommandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = commandBufferCount,
    };

    VK_CHECK(
        vkAllocateCommandBuffers(device, &allocInfo, mCommandBuffers.data()));
}
} // namespace SnowEngine::Vulkan