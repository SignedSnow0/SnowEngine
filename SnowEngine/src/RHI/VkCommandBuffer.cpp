#include "VkCommandBuffer.h"

#include "Core/Logger.h"
#include "Graphics/Renderer/Types.h"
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

void VkCommandBuffer::ClearColorImage(Image *image, vec4 color) {
    const auto *vkImage = reinterpret_cast<VkImage *>(image);
    if (!vkImage) {
        return;
    }

    VkImageLayout layout = vkImage->GetLayout();
    if (layout != VK_IMAGE_LAYOUT_GENERAL &&
        layout != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        LOG_ERROR("ClearColorImage: image is not in a clearable layout.");
        return;
    }

    VkClearColorValue clearValue{{color.r, color.g, color.b, color.a}};
    VkImageSubresourceRange range{
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel = 0,
        .levelCount = vkImage->GetMipLevels(),
        .baseArrayLayer = 0,
        .layerCount = vkImage->GetArrayLayers(),
    };

    vkCmdClearColorImage(mCommandBuffers[mCurrentCommandBufferIndex],
                         vkImage->GetImage(), layout, &clearValue, 1, &range);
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