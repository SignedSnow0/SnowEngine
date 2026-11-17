#pragma once

#include <memory>
#include <utility>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine::Vulkan {
class VkCore;
std::vector<VkVertexInputBindingDescription>
GetBindingDescriptions(const VertexDescription &vertexDescription);
std::vector<VkVertexInputAttributeDescription>
GetAttributeDescriptions(const VertexDescription &vertexDescription);

VkPipelineStageFlags2 ConvertRenderStage(RenderStage stage);
VkFormat ConvertImageFormat(ImageFormat format);
VkImageLayout ConvertImageLayout(ImageLayout layout);
std::pair<VkPipelineStageFlags2, VkAccessFlags2>
GetBarrierFlagsForLayout(VkImageLayout layout);
VkImageAspectFlags GetImageAspectFlags(VkFormat format);

VkShaderStageFlagBits GetShaderStage(ShaderStage stage);

void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size,
                VkDeviceSize srcOffset = 0, VkDeviceSize dstOffset = 0);
void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, u32 width, u32 height);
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
                           const std::vector<VkImageLayout> &currentLayouts,
                           u32 arrayLayers, VkImageLayout newLayout,
                           u32 baseMipLevel, u32 mipLevels, u32 layerCount);
void GenerateMipmaps(std::shared_ptr<VkCore> core, ::VkImage image,
                     VkFormat format, u32 width, u32 height, u32 mipLevels,
                     u32 layerCount, VkImageLayout oldLayout,
                     VkImageLayout newLayout);

void SetDebugName(std::shared_ptr<VkCore> core, VkObjectType objectType,
                  u64 objectHandle, const std::string &name);
VkDeviceSize GetImageSize(u32 width, u32 height, u32 arrayLayers,
                          VkFormat format);
} // namespace SnowEngine::Vulkan