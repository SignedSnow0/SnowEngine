#include "VkUtils.h"

#include <algorithm>

#include <vulkan/vk_enum_string_helper.h>

#include "Graphics/Renderer/Vertex.h"
#include "RHI/VkCore.h"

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

VkPipelineStageFlags2 ConvertRenderStage(RenderStage stage) {
    switch (stage) {
    case RenderStage::Graphics:
        return VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    case RenderStage::Compute:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    case RenderStage::Present:
        return VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
    default:
        LOG_ERROR("Unhandled render stage: {}", static_cast<int>(stage));
        return VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
    }
}

VkFormat ConvertImageFormat(ImageFormat format) {
    switch (format) {
    case ImageFormat::Undefined:
        return VK_FORMAT_UNDEFINED;
    case ImageFormat::R8_UNORM:
        return VK_FORMAT_R8_UNORM;
    case ImageFormat::R8_UINT:
        return VK_FORMAT_R8_UINT;
    case ImageFormat::R8G8B8A8_UNORM:
        return VK_FORMAT_R8G8B8A8_UNORM;
    case ImageFormat::R8G8B8A8_SRGB:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case ImageFormat::B8G8R8A8_UNORM:
        return VK_FORMAT_B8G8R8A8_UNORM;
    case ImageFormat::B8G8R8A8_SRGB:
        return VK_FORMAT_B8G8R8A8_SRGB;
    case ImageFormat::R16_SFLOAT:
        return VK_FORMAT_R16_SFLOAT;
    case ImageFormat::R16G16_SFLOAT:
        return VK_FORMAT_R16G16_SFLOAT;
    case ImageFormat::R16G16B16_SFLOAT:
        return VK_FORMAT_R16G16B16_SFLOAT;
    case ImageFormat::R16G16B16A16_UNORM:
        return VK_FORMAT_R16G16B16A16_UNORM;
    case ImageFormat::R16G16B16A16_SFLOAT:
        return VK_FORMAT_R16G16B16A16_SFLOAT;
    case ImageFormat::R16G16B16A16_UINT:
        return VK_FORMAT_R16G16B16A16_UINT;
    case ImageFormat::R32_UINT:
        return VK_FORMAT_R32_UINT;
    case ImageFormat::R32_SINT:
        return VK_FORMAT_R32_SINT;
    case ImageFormat::R32_SFLOAT:
        return VK_FORMAT_R32_SFLOAT;
    case ImageFormat::R32G32_UINT:
        return VK_FORMAT_R32G32_UINT;
    case ImageFormat::R32G32_SINT:
        return VK_FORMAT_R32G32_SINT;
    case ImageFormat::R32G32_SFLOAT:
        return VK_FORMAT_R32G32_SFLOAT;
    case ImageFormat::R32G32B32_UINT:
        return VK_FORMAT_R32G32B32_UINT;
    case ImageFormat::R32G32B32_SINT:
        return VK_FORMAT_R32G32B32_SINT;
    case ImageFormat::R32G32B32_SFLOAT:
        return VK_FORMAT_R32G32B32_SFLOAT;
    case ImageFormat::R32G32B32A32_UINT:
        return VK_FORMAT_R32G32B32A32_UINT;
    case ImageFormat::R32G32B32A32_SINT:
        return VK_FORMAT_R32G32B32A32_SINT;
    case ImageFormat::R32G32B32A32_SFLOAT:
        return VK_FORMAT_R32G32B32A32_SFLOAT;
    case ImageFormat::R11G11B10_UFLOAT:
        return VK_FORMAT_B10G11R11_UFLOAT_PACK32;
    case ImageFormat::D16_UNORM:
        return VK_FORMAT_D16_UNORM;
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

std::pair<VkPipelineStageFlags2, VkAccessFlags2>
GetBarrierFlagsForLayout(VkImageLayout layout) {
    switch (layout) {
    case VK_IMAGE_LAYOUT_UNDEFINED:
        return {VK_PIPELINE_STAGE_2_NONE, 0};
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
                    VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT};
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                    VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT |
                    VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
                VK_ACCESS_2_SHADER_READ_BIT};
    case VK_IMAGE_LAYOUT_GENERAL:
        return {VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                    VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT |
                    VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR |
                    VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT |
                    VK_ACCESS_2_TRANSFER_READ_BIT |
                    VK_ACCESS_2_TRANSFER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                VK_ACCESS_2_TRANSFER_READ_BIT};
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                VK_ACCESS_2_TRANSFER_WRITE_BIT};
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
        return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                VK_ACCESS_2_MEMORY_READ_BIT};
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
        return {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                    VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                    VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
    default:
        LOG_ERROR("Unhandled image layout: {}", string_VkImageLayout(layout));
        return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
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
    case ShaderStage::RayGen:
        return VK_SHADER_STAGE_RAYGEN_BIT_KHR;
    case ShaderStage::RayClosestHit:
        return VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
    case ShaderStage::RayMiss:
        return VK_SHADER_STAGE_MISS_BIT_KHR;
    case ShaderStage::RayAnyHit:
        return VK_SHADER_STAGE_ANY_HIT_BIT_KHR;
    case ShaderStage::RayIntersection:
        return VK_SHADER_STAGE_INTERSECTION_BIT_KHR;
    case ShaderStage::RayCallable:
        return VK_SHADER_STAGE_CALLABLE_BIT_KHR;
    default:
        LOG_ERROR("Unsupported shader stage");
        return VK_SHADER_STAGE_VERTEX_BIT;
    }
}

void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size, VkDeviceSize srcOffset,
                VkDeviceSize dstOffset) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkBufferCopy2 copyRegion{
            .sType = VK_STRUCTURE_TYPE_BUFFER_COPY_2,
            .srcOffset = srcOffset,
            .dstOffset = dstOffset,
            .size = size,
        };

        VkCopyBufferInfo2 copyInfo{
            .sType = VK_STRUCTURE_TYPE_COPY_BUFFER_INFO_2,
            .srcBuffer = srcBuffer,
            .dstBuffer = dstBuffer,
            .regionCount = 1,
            .pRegions = &copyRegion,
        };

        vkCmdCopyBuffer2(commandBuffer, &copyInfo);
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

void TransitionImageLayout(std::shared_ptr<VkCore> core, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount) {
    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        std::pair<VkPipelineStageFlags2, VkAccessFlags2> srcFlags =
            GetBarrierFlagsForLayout(oldLayout);
        std::pair<VkPipelineStageFlags2, VkAccessFlags2> dstFlags =
            GetBarrierFlagsForLayout(newLayout);

        VkImageMemoryBarrier2 barrier2{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = srcFlags.first,
            .srcAccessMask = srcFlags.second,
            .dstStageMask = dstFlags.first,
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

        VkDependencyInfo dependencyInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .dependencyFlags = 0,
            .memoryBarrierCount = 0,
            .pMemoryBarriers = nullptr,
            .bufferMemoryBarrierCount = 0,
            .pBufferMemoryBarriers = nullptr,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier2,
        };

        vkCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
    });
}

void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount) {
    std::pair<VkPipelineStageFlags2, VkAccessFlags2> srcFlags =
        GetBarrierFlagsForLayout(oldLayout);
    std::pair<VkPipelineStageFlags2, VkAccessFlags2> dstFlags =
        GetBarrierFlagsForLayout(newLayout);

    if (mipLevels == 1) {
        VkImageMemoryBarrier2 barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = srcFlags.first,
            .srcAccessMask = srcFlags.second,
            .dstStageMask = dstFlags.first,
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

        VkDependencyInfo dependencyInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .dependencyFlags = 0,
            .memoryBarrierCount = 0,
            .pMemoryBarriers = nullptr,
            .bufferMemoryBarrierCount = 0,
            .pBufferMemoryBarriers = nullptr,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier,
        };

        vkCmdPipelineBarrier2(cmd, &dependencyInfo);
        return;
    }

    std::vector<VkImageMemoryBarrier2> barriers(mipLevels);
    for (u32 i = 0; i < mipLevels; i++) {
        barriers[i].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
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
        barriers[i].srcStageMask = srcFlags.first;
        barriers[i].srcAccessMask = srcFlags.second;
        barriers[i].dstStageMask = dstFlags.first;
        barriers[i].dstAccessMask = dstFlags.second;
    }

    VkDependencyInfo dependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount = 0,
        .pBufferMemoryBarriers = nullptr,
        .imageMemoryBarrierCount = static_cast<u32>(barriers.size()),
        .pImageMemoryBarriers = barriers.data(),
    };

    vkCmdPipelineBarrier2(cmd, &dependencyInfo);
}

void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format,
                           const std::vector<VkImageLayout> &currentLayouts,
                           u32 arrayLayers, VkImageLayout newLayout,
                           u32 baseMipLevel, u32 mipLevels, u32 layerCount) {
    if (mipLevels == 0 || arrayLayers == 0) {
        return;
    }

    std::vector<VkImageMemoryBarrier2> barriers;
    const u32 lastMip = baseMipLevel + mipLevels;
    const u32 lastLayer = std::min(arrayLayers, layerCount);

    auto appendBarrier = [&](u32 mipLevel, u32 baseLayer, u32 layers,
                             VkImageLayout oldLayout) {
        auto [srcStage, srcAccess] = GetBarrierFlagsForLayout(oldLayout);
        auto [dstStage, dstAccess] = GetBarrierFlagsForLayout(newLayout);

        barriers.push_back(VkImageMemoryBarrier2{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = srcStage,
            .srcAccessMask = srcAccess,
            .dstStageMask = dstStage,
            .dstAccessMask = dstAccess,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange =
                {
                    .aspectMask = GetImageAspectFlags(format),
                    .baseMipLevel = mipLevel,
                    .levelCount = 1,
                    .baseArrayLayer = baseLayer,
                    .layerCount = layers,
                },
        });
    };

    for (u32 mip = baseMipLevel; mip < lastMip; ++mip) {
        u32 runStart = 0;
        VkImageLayout runLayout = currentLayouts[mip * arrayLayers];
        for (u32 layer = 1; layer < lastLayer; ++layer) {
            const VkImageLayout layout =
                currentLayouts[mip * arrayLayers + layer];
            if (layout != runLayout) {
                if (runLayout != newLayout) {
                    appendBarrier(mip, runStart, layer - runStart, runLayout);
                }
                runStart = layer;
                runLayout = layout;
            }
        }
        if (runLayout != newLayout) {
            appendBarrier(mip, runStart, lastLayer - runStart, runLayout);
        }
    }

    if (!barriers.empty()) {
        VkDependencyInfo dependencyInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .dependencyFlags = 0,
            .memoryBarrierCount = 0,
            .pMemoryBarriers = nullptr,
            .bufferMemoryBarrierCount = 0,
            .pBufferMemoryBarriers = nullptr,
            .imageMemoryBarrierCount = static_cast<u32>(barriers.size()),
            .pImageMemoryBarriers = barriers.data(),
        };

        vkCmdPipelineBarrier2(cmd, &dependencyInfo);
    }
}

void GenerateMipmaps(std::shared_ptr<VkCore> core, ::VkImage image,
                     VkFormat format, u32 width, u32 height, u32 mipLevels,
                     u32 layerCount, VkImageLayout oldLayout,
                     VkImageLayout newLayout) {
    if (mipLevels <= 1)
        return;

    auto [srcStageFlags, srcAccessFlags] = GetBarrierFlagsForLayout(oldLayout);
    auto [dstStageFlags, dstAccessFlags] = GetBarrierFlagsForLayout(newLayout);

    core->SubmitInstantCommand([=](VkCommandBuffer commandBuffer) {
        VkImageAspectFlags aspectMask = GetImageAspectFlags(format);

        for (u32 layer = 0; layer < layerCount; ++layer) {
            i32 mipWidth = static_cast<i32>(width);
            i32 mipHeight = static_cast<i32>(height);

            VkImageMemoryBarrier2 barrier{
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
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

            VkDependencyInfo dependencyInfo{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .dependencyFlags = 0,
                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &barrier,
            };

            barrier.subresourceRange.baseMipLevel = 0;
            barrier.oldLayout = oldLayout;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.srcStageMask = srcStageFlags;
            barrier.srcAccessMask = srcAccessFlags;
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            vkCmdPipelineBarrier2(commandBuffer, &dependencyInfo);

            for (u32 i = 1; i < mipLevels; i++) {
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

                if (i < mipLevels - 1) {
                    barrier.subresourceRange.baseMipLevel = i;
                    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                    barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
                    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
                    barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
                    barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
                    vkCmdPipelineBarrier2(commandBuffer, &dependencyInfo);
                }

                if (mipWidth > 1)
                    mipWidth /= 2;
                if (mipHeight > 1)
                    mipHeight /= 2;
            }

            std::vector<VkImageMemoryBarrier2> finalBarriers(mipLevels);
            for (u32 i = 0; i < mipLevels; i++) {
                b8 lastLevel = (i == mipLevels - 1);
                finalBarriers[i].sType =
                    VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
                finalBarriers[i].oldLayout =
                    lastLevel ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
                              : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                finalBarriers[i].newLayout = newLayout;
                finalBarriers[i].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                finalBarriers[i].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                finalBarriers[i].image = image;
                finalBarriers[i].subresourceRange = {
                    .aspectMask = aspectMask,
                    .baseMipLevel = i,
                    .levelCount = 1,
                    .baseArrayLayer = layer,
                    .layerCount = 1,
                };
                finalBarriers[i].srcStageMask =
                    VK_PIPELINE_STAGE_2_TRANSFER_BIT;
                finalBarriers[i].srcAccessMask =
                    lastLevel ? VK_ACCESS_2_TRANSFER_WRITE_BIT
                              : VK_ACCESS_2_TRANSFER_READ_BIT;
                finalBarriers[i].dstStageMask = dstStageFlags;
                finalBarriers[i].dstAccessMask = dstAccessFlags;
            }

            VkDependencyInfo finalInfo{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .dependencyFlags = 0,
                .imageMemoryBarrierCount =
                    static_cast<u32>(finalBarriers.size()),
                .pImageMemoryBarriers = finalBarriers.data(),
            };
            vkCmdPipelineBarrier2(commandBuffer, &finalInfo);
        }
    });
}

void SetDebugName(std::shared_ptr<VkCore> core, VkObjectType objectType,
                  u64 objectHandle, const std::string &name) {
    if (name.empty() || vkSetDebugUtilsObjectNameEXT == nullptr) {
        return;
    }

    VkDebugUtilsObjectNameInfoEXT nameInfo{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
        .objectType = objectType,
        .objectHandle = objectHandle,
        .pObjectName = name.c_str(),
    };

    vkSetDebugUtilsObjectNameEXT(core->GetDevice(), &nameInfo);
}

VkDeviceSize GetImageSize(u32 width, u32 height, u32 arrayLayers,
                          VkFormat format) {
    switch (format) {
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
    case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
    case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
    case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
    case VK_FORMAT_BC4_UNORM_BLOCK:
    case VK_FORMAT_BC4_SNORM_BLOCK: {
        const VkDeviceSize blocksX = std::max<u32>(1, (width + 3) / 4);
        const VkDeviceSize blocksY = std::max<u32>(1, (height + 3) / 4);
        return blocksX * blocksY * 8 * arrayLayers;
    }

    case VK_FORMAT_BC2_UNORM_BLOCK:
    case VK_FORMAT_BC2_SRGB_BLOCK:
    case VK_FORMAT_BC3_UNORM_BLOCK:
    case VK_FORMAT_BC3_SRGB_BLOCK:
    case VK_FORMAT_BC5_UNORM_BLOCK:
    case VK_FORMAT_BC5_SNORM_BLOCK:
    case VK_FORMAT_BC6H_UFLOAT_BLOCK:
    case VK_FORMAT_BC6H_SFLOAT_BLOCK:
    case VK_FORMAT_BC7_UNORM_BLOCK:
    case VK_FORMAT_BC7_SRGB_BLOCK: {
        const VkDeviceSize blocksX = std::max<u32>(1, (width + 3) / 4);
        const VkDeviceSize blocksY = std::max<u32>(1, (height + 3) / 4);
        return blocksX * blocksY * 16 * arrayLayers;
    }

    case VK_FORMAT_R8_UNORM:
    case VK_FORMAT_R8_SNORM:
    case VK_FORMAT_R8_UINT:
    case VK_FORMAT_R8_SINT:
        return static_cast<VkDeviceSize>(width) * height * 1 * arrayLayers;

    case VK_FORMAT_R8G8_UNORM:
    case VK_FORMAT_R8G8_SNORM:
    case VK_FORMAT_R16_SFLOAT:
    case VK_FORMAT_R16_UNORM:
        return static_cast<VkDeviceSize>(width) * height * 2 * arrayLayers;

    case VK_FORMAT_R8G8B8A8_UNORM:
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_B8G8R8A8_UNORM:
    case VK_FORMAT_B8G8R8A8_SRGB:
    case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
    case VK_FORMAT_R16G16_SFLOAT:
    case VK_FORMAT_R32_UINT:
    case VK_FORMAT_R32_SINT:
    case VK_FORMAT_R32_SFLOAT:
    case VK_FORMAT_D32_SFLOAT:
    case VK_FORMAT_D24_UNORM_S8_UINT:
        return static_cast<VkDeviceSize>(width) * height * 4 * arrayLayers;

    case VK_FORMAT_R16G16B16_SFLOAT:
        return static_cast<VkDeviceSize>(width) * height * 6 * arrayLayers;

    case VK_FORMAT_R16G16B16A16_SFLOAT:
    case VK_FORMAT_R16G16B16A16_UNORM:
    case VK_FORMAT_R16G16B16A16_UINT:
    case VK_FORMAT_R32G32_UINT:
    case VK_FORMAT_R32G32_SINT:
    case VK_FORMAT_R32G32_SFLOAT:
        return static_cast<VkDeviceSize>(width) * height * 8 * arrayLayers;

    case VK_FORMAT_R32G32B32_UINT:
    case VK_FORMAT_R32G32B32_SINT:
    case VK_FORMAT_R32G32B32_SFLOAT:
        return static_cast<VkDeviceSize>(width) * height * 12 * arrayLayers;

    case VK_FORMAT_R32G32B32A32_UINT:
    case VK_FORMAT_R32G32B32A32_SINT:
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        return static_cast<VkDeviceSize>(width) * height * 16 * arrayLayers;

    default:
        LOG_WARNING("Unknown VkFormat ({}) in GetImageSize, "
                    "defaulting to 4 bytes/pixel.",
                    static_cast<int>(format));
        return static_cast<VkDeviceSize>(width) * height * 4 * arrayLayers;
    }
}
} // namespace SnowEngine::Vulkan