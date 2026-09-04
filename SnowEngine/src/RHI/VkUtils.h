#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/Renderer/Vertex.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
std::vector<VkVertexInputBindingDescription>
GetBindingDescriptions(const VertexDescription &vertexDescription);
std::vector<VkVertexInputAttributeDescription>
GetAttributeDescriptions(const VertexDescription &vertexDescription);

VkPipelineStageFlags ConvertRenderStage(RenderStage stage);
VkFormat ConvertImageFormat(ImageFormat format);
VkImageLayout ConvertImageLayout(ImageLayout layout);
std::pair<VkPipelineStageFlags, VkAccessFlags>
GetBarrierFlagsForLayout(VkImageLayout layout);
VkImageAspectFlags GetImageAspectFlags(VkFormat format);

VkShaderStageFlagBits GetShaderStage(ShaderStage stage);

std::pair<VkPipelineStageFlags, VkAccessFlags>
GetBarrierFlagsForLayout(VkImageLayout layout);
void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size,
                VkDeviceSize srcOffset = 0, VkDeviceSize dstOffset = 0);
void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, u32 width, u32 height);
u32 FindMemoryType(VkPhysicalDevice physicalDevice, u32 typeFilter,
                   VkMemoryPropertyFlags properties);
VkDeviceMemory AllocateMemory(VkPhysicalDevice physicalDevice, VkDevice device,
                              VkMemoryPropertyFlags properties,
                              VkMemoryRequirements memRequirements);
void TransitionImageLayout(std::shared_ptr<VkCore> core, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount);
void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount);
void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format,
                           const std::vector<VkImageLayout> &currentMipLayouts,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount);
void GenerateMipmaps(std::shared_ptr<VkCore> core, ::VkImage image,
                     VkFormat format, u32 width, u32 height, u32 mipLevels,
                     u32 layerCount, VkImageLayout oldLayout,
                     VkImageLayout newLayout);
} // namespace SnowEngine::Vulkan