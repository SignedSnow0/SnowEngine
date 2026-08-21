#include "VkUtils.h"

#include <vulkan/vk_enum_string_helper.h>

namespace SnowEngine::Vulkan {
VkPipelineStageFlags ConvertRenderStage(RenderStage stage) {
    switch (stage) {
    case RenderStage::Graphics:
        return VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    case RenderStage::Compute:
        return VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    case RenderStage::Present:
        return VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    default:
        LOG_ERROR("Unhandled render stage: {}", static_cast<int>(stage));
        return VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    }
}

VkFormat ConvertImageFormat(ImageFormat format) {
    switch (format) {
    case ImageFormat::Undefined:
        return VK_FORMAT_UNDEFINED;
    case ImageFormat::R8G8B8A8_UNORM:
        return VK_FORMAT_R8G8B8A8_UNORM;
    case ImageFormat::R8G8B8A8_SRGB:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case ImageFormat::B8G8R8A8_UNORM:
        return VK_FORMAT_B8G8R8A8_UNORM;
    case ImageFormat::B8G8R8A8_SRGB:
        return VK_FORMAT_B8G8R8A8_SRGB;
    case ImageFormat::D32_SFLOAT:
        return VK_FORMAT_D32_SFLOAT;
    case ImageFormat::D24_UNORM_S8_UINT:
        return VK_FORMAT_D24_UNORM_S8_UINT;
    default:
        LOG_ERROR("Unhandled image format: {}", static_cast<int>(format));
        return VK_FORMAT_UNDEFINED;
    }
}

VkImageLayout ConvertImageLayout(ImageLayout layout) {
    switch (layout) {
    case ImageLayout::Undefined:
        return VK_IMAGE_LAYOUT_UNDEFINED;
    case ImageLayout::General:
        return VK_IMAGE_LAYOUT_GENERAL;
    case ImageLayout::ShaderReadOnly:
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    case ImageLayout::ColorAttachment:
        return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    case ImageLayout::DepthStencilAttachment:
        return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    default:
        LOG_ERROR("Unhandled image layout: {}", static_cast<int>(layout));
        return VK_IMAGE_LAYOUT_UNDEFINED;
    }
}

std::pair<VkPipelineStageFlags, VkAccessFlags>
GetBarrierFlagsForLayout(VkImageLayout layout) {
    switch (layout) {
    case VK_IMAGE_LAYOUT_UNDEFINED:
        return {VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0};
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT};
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
        return {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_ACCESS_SHADER_READ_BIT};
    case VK_IMAGE_LAYOUT_GENERAL:
        return {VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
        return {VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return {VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
        return {VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0};
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                    VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
    default:
        LOG_ERROR("Unhandled image layout: {}", string_VkImageLayout(layout));
        return {VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    }
}

VkImageAspectFlags GetImageAspectFlags(VkFormat format) {
    switch (format) {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_D32_SFLOAT:
        return VK_IMAGE_ASPECT_DEPTH_BIT;
    case VK_FORMAT_D16_UNORM_S8_UINT:
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT:
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    case VK_FORMAT_S8_UINT:
        return VK_IMAGE_ASPECT_STENCIL_BIT;
    default:
        return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size, VkDeviceSize srcOffset,
                VkDeviceSize dstOffset) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkBufferCopy copyRegion{};
        copyRegion.srcOffset = srcOffset;
        copyRegion.dstOffset = dstOffset;
        copyRegion.size = size;
        vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);
    });
}

void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, u32 width, u32 height) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkBufferImageCopy region{};
        region.bufferOffset = 0;
        region.bufferRowLength = 0;
        region.bufferImageHeight = 0;
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.mipLevel = 0;
        region.imageSubresource.baseArrayLayer = 0;
        region.imageSubresource.layerCount = 1;
        region.imageOffset = {0, 0, 0};
        region.imageExtent = {width, height, 1};

        vkCmdCopyBufferToImage(commandBuffer, srcBuffer, dstImage,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                               &region);
    });
}

u32 FindMemoryType(VkPhysicalDevice physicalDevice, u32 typeFilter,
                   VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    for (u32 i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) &&
            (memProperties.memoryTypes[i].propertyFlags & properties) ==
                properties) {
            return i;
        }
    }

    LOG_ERROR("Failed to find suitable memory type!");
    return 0;
}

VkDeviceMemory AllocateMemory(VkPhysicalDevice physicalDevice, VkDevice device,
                              VkMemoryPropertyFlags properties,
                              VkMemoryRequirements memRequirements) {
    u32 memoryTypeIndex = FindMemoryType(
        physicalDevice, memRequirements.memoryTypeBits, properties);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = memoryTypeIndex;

    VkDeviceMemory deviceMemory;
    VK_CHECK(vkAllocateMemory(device, &allocInfo, nullptr, &deviceMemory));
    return deviceMemory;
}

void TransitionImageLayout(std::shared_ptr<VkCore> core, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        std::pair<VkPipelineStageFlags, VkAccessFlags> srcFlags =
            GetBarrierFlagsForLayout(oldLayout);
        std::pair<VkPipelineStageFlags, VkAccessFlags> dstFlags =
            GetBarrierFlagsForLayout(newLayout);

        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image;
        barrier.subresourceRange.baseMipLevel = 0;
        barrier.subresourceRange.levelCount = 1;
        barrier.subresourceRange.baseArrayLayer = 0;
        barrier.subresourceRange.layerCount = 1;
        barrier.srcAccessMask = srcFlags.second;
        barrier.dstAccessMask = dstFlags.second;
        barrier.subresourceRange.aspectMask = GetImageAspectFlags(format);

        vkCmdPipelineBarrier(commandBuffer, srcFlags.first, dstFlags.first, 0,
                             0, nullptr, 0, nullptr, 1, &barrier);
    });
}

void TransitionImageStage(::VkCommandBuffer cmd, ::VkImage image,
                          VkFormat format, VkImageLayout oldLayout,
                          VkImageLayout newLayout) {
    std::pair<VkPipelineStageFlags, VkAccessFlags> srcFlags =
        GetBarrierFlagsForLayout(oldLayout);
    std::pair<VkPipelineStageFlags, VkAccessFlags> dstFlags =
        GetBarrierFlagsForLayout(newLayout);

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = GetImageAspectFlags(format);
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;

    barrier.srcAccessMask = srcFlags.second;
    barrier.dstAccessMask = dstFlags.second;

    vkCmdPipelineBarrier(cmd, srcFlags.first, dstFlags.first, 0, 0, nullptr, 0,
                         nullptr, 1, &barrier);
}
} // namespace SnowEngine::Vulkan