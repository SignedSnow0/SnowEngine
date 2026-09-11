#include "VkUtils.h"

#include <vulkan/vk_enum_string_helper.h>

namespace SnowEngine::Vulkan {
VkFormat ConvertVertexAttributeTypeToVkFormat(VertexAttributeType type) {
    switch (type) {
    case VertexAttributeType::Float:
        return VK_FORMAT_R32_SFLOAT;
    case VertexAttributeType::Float2:
        return VK_FORMAT_R32G32_SFLOAT;
    case VertexAttributeType::Float3:
        return VK_FORMAT_R32G32B32_SFLOAT;
    case VertexAttributeType::Float4:
        return VK_FORMAT_R32G32B32A32_SFLOAT;
    case VertexAttributeType::Int:
        return VK_FORMAT_R32_SINT;
    case VertexAttributeType::Int2:
        return VK_FORMAT_R32G32_SINT;
    case VertexAttributeType::Int3:
        return VK_FORMAT_R32G32B32_SINT;
    case VertexAttributeType::Int4:
        return VK_FORMAT_R32G32B32A32_SINT;
    default:
        LOG_ERROR("Unknown vertex attribute type");
        return VK_FORMAT_UNDEFINED;
    }
}

std::vector<VkVertexInputBindingDescription>
GetBindingDescriptions(const VertexDescription &vertexDescription) {
    std::vector<VkVertexInputBindingDescription> bindingDescriptions;

    VkVertexInputBindingDescription bindingDescription{
        .binding = 0,
        .stride = vertexDescription.Stride,
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
    bindingDescriptions.push_back(bindingDescription);

    return bindingDescriptions;
}

std::vector<VkVertexInputAttributeDescription>
GetAttributeDescriptions(const VertexDescription &vertexDescription) {
    std::vector<VkVertexInputAttributeDescription> attributeDescriptions;
    u32 offset = 0;

    for (const auto &attr : vertexDescription.Attributes) {
        VkVertexInputAttributeDescription attributeDescription{
            .location = static_cast<u32>(attributeDescriptions.size()),
            .binding = 0,
            .format = ConvertVertexAttributeTypeToVkFormat(attr),
            .offset = offset,
        };

        attributeDescriptions.push_back(attributeDescription);
        offset += GetVertexAttributeTypeSize(attr);
    }

    return attributeDescriptions;
}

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
    case ImageFormat::R16G16B16A16_UNORM:
        return VK_FORMAT_R16G16B16A16_UNORM;
    case ImageFormat::R16G16B16A16_SFLOAT:
        return VK_FORMAT_R16G16B16A16_SFLOAT;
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
    case ImageLayout::Present:
        return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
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

VkShaderStageFlagBits GetShaderStage(ShaderStage stage) {
    switch (stage) {
    case ShaderStage::Vertex:
        return VK_SHADER_STAGE_VERTEX_BIT;
    case ShaderStage::Fragment:
        return VK_SHADER_STAGE_FRAGMENT_BIT;
    case ShaderStage::Compute:
        return VK_SHADER_STAGE_COMPUTE_BIT;
    case ShaderStage::Task:
        return VK_SHADER_STAGE_TASK_BIT_NV;
    case ShaderStage::Mesh:
        return VK_SHADER_STAGE_MESH_BIT_NV;
    default:
        LOG_ERROR("Unsupported shader stage");
        return VK_SHADER_STAGE_VERTEX_BIT;
    }
}

void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size, VkDeviceSize srcOffset,
                VkDeviceSize dstOffset) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkBufferCopy copyRegion{
            .srcOffset = srcOffset,
            .dstOffset = dstOffset,
            .size = size,
        };

        vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);
    });
}

void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, u32 width, u32 height) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkBufferImageCopy region{
            .bufferOffset = 0,
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource =
                {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = 0,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .imageOffset = {0, 0, 0},
            .imageExtent = {width, height, 1},
        };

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
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        std::pair<VkPipelineStageFlags, VkAccessFlags> srcFlags =
            GetBarrierFlagsForLayout(oldLayout);
        std::pair<VkPipelineStageFlags, VkAccessFlags> dstFlags =
            GetBarrierFlagsForLayout(newLayout);

        VkImageMemoryBarrier barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = srcFlags.second,
            .dstAccessMask = dstFlags.second,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = {.aspectMask = GetImageAspectFlags(format),
                                 .baseMipLevel = baseMipLevel,
                                 .levelCount = mipLevels,
                                 .baseArrayLayer = 0,
                                 .layerCount = layerCount},
        };

        vkCmdPipelineBarrier(commandBuffer, srcFlags.first, dstFlags.first, 0,
                             0, nullptr, 0, nullptr, 1, &barrier);
    });
}

void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount) {
    std::pair<VkPipelineStageFlags, VkAccessFlags> srcFlags =
        GetBarrierFlagsForLayout(oldLayout);
    std::pair<VkPipelineStageFlags, VkAccessFlags> dstFlags =
        GetBarrierFlagsForLayout(newLayout);

    if (mipLevels == 1) {
        VkImageMemoryBarrier barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = srcFlags.second,
            .dstAccessMask = dstFlags.second,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange =
                {
                    .aspectMask = GetImageAspectFlags(format),
                    .baseMipLevel = baseMipLevel,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = layerCount,
                },
        };

        vkCmdPipelineBarrier(cmd, srcFlags.first, dstFlags.first, 0, 0, nullptr,
                             0, nullptr, 1, &barrier);
        return;
    }

    std::vector<VkImageMemoryBarrier> barriers(mipLevels);
    for (u32 i = 0; i < mipLevels; i++) {
        barriers[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barriers[i].oldLayout = oldLayout;
        barriers[i].newLayout = newLayout;
        barriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[i].image = image;
        barriers[i].subresourceRange = {
            .aspectMask = GetImageAspectFlags(format),
            .baseMipLevel = baseMipLevel + i,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = layerCount,
        };
        barriers[i].srcAccessMask = srcFlags.second;
        barriers[i].dstAccessMask = dstFlags.second;
    }

    vkCmdPipelineBarrier(cmd, srcFlags.first, dstFlags.first, 0, 0, nullptr, 0,
                         nullptr, static_cast<u32>(barriers.size()),
                         barriers.data());
}

void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format,
                           const std::vector<VkImageLayout> &currentMipLayouts,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount) {
    if (mipLevels == 0)
        return;

    std::vector<VkImageMemoryBarrier> barriers;
    VkPipelineStageFlags overallSrcStage = 0;
    VkPipelineStageFlags overallDstStage = 0;

    for (u32 i = 0; i < mipLevels; i++) {
        u32 currentMip = baseMipLevel + i;
        VkImageLayout oldLayout = currentMipLayouts[currentMip];

        if (oldLayout == newLayout)
            continue;

        auto [srcStage, srcAccess] = GetBarrierFlagsForLayout(oldLayout);
        auto [dstStage, dstAccess] = GetBarrierFlagsForLayout(newLayout);

        overallSrcStage |= srcStage;
        overallDstStage |= dstStage;

        VkImageMemoryBarrier barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = srcAccess,
            .dstAccessMask = dstAccess,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange =
                {
                    .aspectMask = GetImageAspectFlags(format),
                    .baseMipLevel = currentMip,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = layerCount,
                },
        };

        barriers.push_back(barrier);
    }

    if (!barriers.empty()) {
        vkCmdPipelineBarrier(
            cmd, overallSrcStage, overallDstStage, 0, 0, nullptr, 0, nullptr,
            static_cast<u32>(barriers.size()), barriers.data());
    }
}

void GenerateMipmaps(std::shared_ptr<VkCore> core, ::VkImage image,
                     VkFormat format, u32 width, u32 height, u32 mipLevels,
                     u32 layerCount, VkImageLayout oldLayout,
                     VkImageLayout newLayout) {

    auto [srcStageFlags, srcAccessFlags] = GetBarrierFlagsForLayout(oldLayout);
    auto [dstStageFlags, dstAccessFlags] = GetBarrierFlagsForLayout(newLayout);

    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkImageAspectFlags aspectMask = GetImageAspectFlags(format);

        for (u32 layer = 0; layer < layerCount; ++layer) {
            i32 mipWidth = static_cast<i32>(width);
            i32 mipHeight = static_cast<i32>(height);

            VkImageMemoryBarrier barrier{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = image,
                .subresourceRange =
                    {
                        .aspectMask = aspectMask,
                        .levelCount = 1,
                        .baseArrayLayer = layer,
                        .layerCount = 1,
                    },
            };

            for (u32 i = 1; i < mipLevels; i++) {
                barrier.subresourceRange.baseMipLevel = i - 1;
                barrier.oldLayout =
                    (i == 1) ? oldLayout : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                barrier.srcAccessMask =
                    (i == 1) ? srcAccessFlags : VK_ACCESS_TRANSFER_WRITE_BIT;
                barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

                VkPipelineStageFlags stageBefore =
                    (i == 1) ? srcStageFlags : VK_PIPELINE_STAGE_TRANSFER_BIT;

                vkCmdPipelineBarrier(commandBuffer, stageBefore,
                                     VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                                     nullptr, 0, nullptr, 1, &barrier);

                VkImageBlit blit{
                    .srcSubresource = {.aspectMask = aspectMask,
                                       .mipLevel = i - 1,
                                       .baseArrayLayer = layer,
                                       .layerCount = 1},
                    .srcOffsets = {{0, 0, 0}, {mipWidth, mipHeight, 1}},
                    .dstSubresource = {.aspectMask = aspectMask,
                                       .mipLevel = i,
                                       .baseArrayLayer = layer,
                                       .layerCount = 1},
                    .dstOffsets = {{0, 0, 0},
                                   {mipWidth > 1 ? mipWidth / 2 : 1,
                                    mipHeight > 1 ? mipHeight / 2 : 1, 1}},
                };

                vkCmdBlitImage(commandBuffer, image,
                               VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                               VK_FILTER_LINEAR);

                barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                barrier.newLayout = newLayout;
                barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                barrier.dstAccessMask = dstAccessFlags;

                vkCmdPipelineBarrier(
                    commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    dstStageFlags, 0, 0, nullptr, 0, nullptr, 1, &barrier);

                if (mipWidth > 1)
                    mipWidth /= 2;
                if (mipHeight > 1)
                    mipHeight /= 2;
            }

            barrier.subresourceRange.baseMipLevel = mipLevels - 1;
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = newLayout;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = dstAccessFlags;

            vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 dstStageFlags, 0, 0, nullptr, 0, nullptr, 1,
                                 &barrier);
        }
    });
}
} // namespace SnowEngine::Vulkan