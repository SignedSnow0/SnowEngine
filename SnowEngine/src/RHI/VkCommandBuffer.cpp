#include "VkCommandBuffer.h"

#include <algorithm>

#include "Core/Logger.h"
#include "Graphics/Renderer/Types.h"
#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"
#include "RHI/VkImage.h"
#include "RHI/VkUtils.h"

namespace SnowEngine::Vulkan {
VkCommandBuffer::VkCommandBuffer(std::shared_ptr<VkCore> core,
                                 u32 queueFamilyIndex, u32 commandBufferCount,
                                 const std::string &debugName)
    : mCore(core) {
    CreateCommandPool(mCore->GetDevice(), queueFamilyIndex);
    CreateCommandBuffers(mCore->GetDevice(), commandBufferCount);
    mInFlightFences.resize(mCommandBuffers.size(), VK_NULL_HANDLE);
    VkFenceCreateInfo fenceInfo{
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };
    for (u32 i = 0; i < mCommandBuffers.size(); i++) {
        SetDebugName(mCore, VK_OBJECT_TYPE_COMMAND_BUFFER,
                     (u64)mCommandBuffers[i],
                     debugName + "_" + std::to_string(i));
        VK_CHECK(vkCreateFence(mCore->GetDevice(), &fenceInfo, nullptr,
                               &mInFlightFences[i]));
    }
}

VkCommandBuffer::~VkCommandBuffer() {
    for (VkFence fence : mInFlightFences) {
        if (fence != VK_NULL_HANDLE) {
            vkDestroyFence(mCore->GetDevice(), fence, nullptr);
        }
    }
    mInFlightFences.clear();

    vkFreeCommandBuffers(mCore->GetDevice(), mCommandPool,
                         static_cast<u32>(mCommandBuffers.size()),
                         mCommandBuffers.data());

    vkDestroyCommandPool(mCore->GetDevice(), mCommandPool, nullptr);
}

void VkCommandBuffer::WaitForFrame(u32 frameIndex) {
    if (frameIndex >= mInFlightFences.size() ||
        mInFlightFences[frameIndex] == VK_NULL_HANDLE) {
        return;
    }

    VK_CHECK(vkWaitForFences(mCore->GetDevice(), 1,
                             &mInFlightFences[frameIndex], VK_TRUE,
                             UINT64_MAX));
    // Fence reset is deferred to VkCore::Submit() right before vkQueueSubmit so
    // an early return or exception during recording can never leave a fence
    // permanently unsignaled and deadlock the next WaitForFrame().
    mCore->FlushDeletions(frameIndex);
}

b8 VkCommandBuffer::IsFrameComplete(u32 frameIndex) const {
    if (!mCore || frameIndex >= mInFlightFences.size()) {
        return true;
    }
    return vkGetFenceStatus(mCore->GetDevice(), mInFlightFences[frameIndex]) ==
           VK_SUCCESS;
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

void VkCommandBuffer::BeginDebugLabel(const std::string &labelName) {
    if (vkCmdBeginDebugUtilsLabelEXT == nullptr) {
        return;
    }

    VkDebugUtilsLabelEXT labelInfo{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
        .pLabelName = labelName.c_str(),
    };
    vkCmdBeginDebugUtilsLabelEXT(mCommandBuffers[mCurrentCommandBufferIndex],
                                 &labelInfo);
}

void VkCommandBuffer::EndDebugLabel() {
    if (vkCmdEndDebugUtilsLabelEXT == nullptr) {
        return;
    }

    vkCmdEndDebugUtilsLabelEXT(mCommandBuffers[mCurrentCommandBufferIndex]);
}

namespace {
VkAttachmentLoadOp ConvertLoadOp(AttachmentLoadOp loadOp) {
    switch (loadOp) {
    case AttachmentLoadOp::Load:
        return VK_ATTACHMENT_LOAD_OP_LOAD;
    case AttachmentLoadOp::Clear:
        return VK_ATTACHMENT_LOAD_OP_CLEAR;
    case AttachmentLoadOp::DontCare:
        return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    default:
        return VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    }
}

VkAttachmentStoreOp ConvertStoreOp(AttachmentStoreOp storeOp) {
    switch (storeOp) {
    case AttachmentStoreOp::Store:
        return VK_ATTACHMENT_STORE_OP_STORE;
    case AttachmentStoreOp::DontCare:
        return VK_ATTACHMENT_STORE_OP_DONT_CARE;
    default:
        return VK_ATTACHMENT_STORE_OP_STORE;
    }
}

VkRenderingAttachmentInfo MakeAttachment(const RenderImage &target) {
    const auto *vkImage = reinterpret_cast<VkImage *>(target.Image);

    VkImageView imageView = vkImage->GetImageView();
    VkImageLayout imageLayout = vkImage->GetLayout();
    if (target.MipLevel > 0) {
        imageView = vkImage->GetMipImageView(target.MipLevel);
        imageLayout = vkImage->GetLayout(target.MipLevel);
    } else if (target.ArrayLayer > 0) {
        imageView = vkImage->GetArrayImageView(target.ArrayLayer);
    }

    VkImageView resolveImageView = VK_NULL_HANDLE;
    VkImageLayout resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkResolveModeFlagBits resolveMode = VK_RESOLVE_MODE_NONE;
    if (target.ResolveImage) {
        const auto *resolveImage =
            reinterpret_cast<VkImage *>(target.ResolveImage);
        resolveImageView = resolveImage->GetImageView();
        resolveImageLayout = resolveImage->GetLayout();
        resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
    }

    return VkRenderingAttachmentInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = imageView,
        .imageLayout = imageLayout,
        .resolveMode = resolveMode,
        .resolveImageView = resolveImageView,
        .resolveImageLayout = resolveImageLayout,
        .loadOp = ConvertLoadOp(target.LoadOp),
        .storeOp = ConvertStoreOp(target.StoreOp),
        .clearValue =
            *reinterpret_cast<const VkClearValue *>(&target.ClearValue),
    };
}
} // namespace

void VkCommandBuffer::BeginRendering(const RenderTargets &targets, uvec2 extent,
                                     ivec2 offset) {
    std::vector<VkRenderingAttachmentInfo> colorAttachments{};
    colorAttachments.reserve(targets.ColorTargets.size());
    for (const RenderImage &colorTarget : targets.ColorTargets) {
        if (colorTarget.Image) {
            colorAttachments.push_back(MakeAttachment(colorTarget));
        }
    }

    VkRenderingAttachmentInfo depthAttachment{};
    if (targets.DepthTarget.Image) {
        depthAttachment = MakeAttachment(targets.DepthTarget);
    }

    VkRenderingAttachmentInfo stencilAttachment{};
    if (targets.StencilTarget.Image) {
        stencilAttachment = MakeAttachment(targets.StencilTarget);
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
    // Covers GPU-generated draw data: compute/transfer writes become visible
    // to the indirect command fetch and to the task/mesh shaders that read
    // compacted instance buffers through descriptors.
    VkMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask =
            VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT |
                        VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT |
                        VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT,
        .dstAccessMask = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT |
                         VK_ACCESS_2_SHADER_READ_BIT |
                         VK_ACCESS_2_SHADER_WRITE_BIT,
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
    const auto *vkBuffer = static_cast<const VkStorageBuffer *>(buffer);

    VkBufferMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask =
            VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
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

void VkCommandBuffer::PipelineBarrier(
    const std::vector<ImageBarrierInfo> &imageBarriers,
    const std::vector<const StorageBufferImpl *> &bufferBarriers) {
    std::vector<VkImageMemoryBarrier2> vkImageBarriers;
    std::vector<VkBufferMemoryBarrier2> vkBufferBarriers;
    std::vector<VkMemoryBarrier2> vkMemoryBarriers;
    vkImageBarriers.reserve(imageBarriers.size());
    vkBufferBarriers.reserve(bufferBarriers.size());

    for (const ImageBarrierInfo &info : imageBarriers) {
        if (info.Aliasing) {
            // Aliasing barrier: full pipeline stall plus a memory dependency
            // in both directions, so all accesses to the previously occupying
            // resource complete and become visible before the new occupant
            // starts using the same memory. Per Vulkan aliasing rules, the
            // incoming occupant's layout/contents are now UNDEFINED so the
            // subsequent image barrier must transition from UNDEFINED.
            vkMemoryBarriers.push_back(VkMemoryBarrier2{
                .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                .srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT |
                                 VK_ACCESS_2_MEMORY_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT |
                                 VK_ACCESS_2_MEMORY_WRITE_BIT,
            });
            if (info.Image) {
                auto *aliasedImage = static_cast<VkImage *>(info.Image);
                aliasedImage->TrackLayout(VK_IMAGE_LAYOUT_UNDEFINED, 0,
                                          aliasedImage->GetMipLevels(), 0,
                                          aliasedImage->GetArrayLayers());
            }
            continue;
        }

        if (!info.Image) {
            continue;
        }

        auto *image = static_cast<VkImage *>(info.Image);
        const VkImageLayout newLayout = ConvertImageLayout(info.NewLayout);
        const auto [dstStage, dstAccess] = GetBarrierFlagsForLayout(newLayout);
        const u32 imageMipLevels = std::max(1u, image->GetMipLevels());
        const u32 baseMipLevel =
            std::min(info.BaseMipLevel, imageMipLevels - 1);
        const u32 requestedMips =
            info.MipLevelCount == 0
                ? imageMipLevels - baseMipLevel
                : std::min(info.MipLevelCount, imageMipLevels - baseMipLevel);

        const u32 imageArrayLayers = std::max(1u, image->GetArrayLayers());
        const u32 baseArrayLayer =
            std::min(info.BaseArrayLayer, imageArrayLayers - 1);
        const u32 requestedLayers =
            info.LayerCount == 0
                ? imageArrayLayers - baseArrayLayer
                : std::min(info.LayerCount, imageArrayLayers - baseArrayLayer);
        if (requestedMips == 0 || requestedLayers == 0) {
            continue;
        }

        auto appendRun = [&](u32 runBaseMipLevel, u32 runMipLevels,
                             u32 runBaseLayer, u32 runLayers,
                             VkImageLayout oldLayout) {
            const auto [srcStage, srcAccess] =
                GetBarrierFlagsForLayout(oldLayout);

            vkImageBarriers.push_back(VkImageMemoryBarrier2{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = srcStage,
                .srcAccessMask = srcAccess,
                .dstStageMask = dstStage,
                .dstAccessMask = dstAccess,
                .oldLayout = oldLayout,
                .newLayout = newLayout,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = image->GetImage(),
                .subresourceRange =
                    {
                        .aspectMask = GetImageAspectFlags(image->GetFormat()),
                        .baseMipLevel = runBaseMipLevel,
                        .levelCount = runMipLevels,
                        .baseArrayLayer = runBaseLayer,
                        .layerCount = runLayers,
                    },
            });
        };

        for (u32 mip = baseMipLevel; mip < baseMipLevel + requestedMips;
             ++mip) {
            u32 runStart = baseArrayLayer;
            VkImageLayout runLayout = image->GetLayout(mip, baseArrayLayer);

            for (u32 layer = baseArrayLayer + 1;
                 layer < baseArrayLayer + requestedLayers; ++layer) {
                const VkImageLayout sliceLayout = image->GetLayout(mip, layer);
                if (sliceLayout != runLayout) {
                    appendRun(mip, 1, runStart, layer - runStart, runLayout);
                    runStart = layer;
                    runLayout = sliceLayout;
                }
            }
            appendRun(mip, 1, runStart,
                      baseArrayLayer + requestedLayers - runStart, runLayout);
        }

        image->TrackLayout(newLayout, baseMipLevel, requestedMips,
                           baseArrayLayer, requestedLayers);
    }

    for (const StorageBufferImpl *buffer : bufferBarriers) {
        if (!buffer) {
            continue;
        }

        const auto *vkBuffer =
            static_cast<const VkStorageBuffer *>(buffer);

        vkBufferBarriers.push_back(VkBufferMemoryBarrier2{
            .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                            VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT |
                            VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR |
                            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                             VK_ACCESS_2_SHADER_WRITE_BIT |
                             VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                            VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT |
                            VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR |
                            VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT |
                            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT |
                             VK_ACCESS_2_SHADER_WRITE_BIT |
                             VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT |
                             VK_ACCESS_2_TRANSFER_READ_BIT |
                             VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .buffer = vkBuffer->GetBuffer(),
            .offset = 0,
            .size = VK_WHOLE_SIZE,
        });
    }

    if (vkImageBarriers.empty() && vkBufferBarriers.empty() &&
        vkMemoryBarriers.empty()) {
        return;
    }

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .dependencyFlags = 0,
        .memoryBarrierCount = static_cast<u32>(vkMemoryBarriers.size()),
        .pMemoryBarriers =
            vkMemoryBarriers.empty() ? nullptr : vkMemoryBarriers.data(),
        .bufferMemoryBarrierCount = static_cast<u32>(vkBufferBarriers.size()),
        .pBufferMemoryBarriers =
            vkBufferBarriers.empty() ? nullptr : vkBufferBarriers.data(),
        .imageMemoryBarrierCount = static_cast<u32>(vkImageBarriers.size()),
        .pImageMemoryBarriers =
            vkImageBarriers.empty() ? nullptr : vkImageBarriers.data(),
    };

    vkCmdPipelineBarrier2(mCommandBuffers[mCurrentCommandBufferIndex],
                          &dependencyInfo);
}

void VkCommandBuffer::FillBuffer(const StorageBufferImpl *buffer, u64 offset,
                                 u64 size, u32 data) const {
    const auto *vkBuffer = static_cast<const VkStorageBuffer *>(buffer);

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