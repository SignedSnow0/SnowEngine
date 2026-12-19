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

/**
 * @brief Builds Vulkan vertex input binding descriptions from a vertex
 * description.
 *
 * @param vertexDescription The vertex layout description.
 * @return std::vector<VkVertexInputBindingDescription> The binding
 * descriptions.
 */
std::vector<VkVertexInputBindingDescription>
GetBindingDescriptions(const VertexDescription &vertexDescription);
/**
 * @brief Builds Vulkan vertex input attribute descriptions from a vertex
 * description.
 *
 * @param vertexDescription The vertex layout description.
 * @return std::vector<VkVertexInputAttributeDescription> The attribute
 * descriptions.
 */
std::vector<VkVertexInputAttributeDescription>
GetAttributeDescriptions(const VertexDescription &vertexDescription);

/**
 * @brief Converts a render stage to Vulkan pipeline stage flags.
 *
 * @param stage The render stage.
 * @return VkPipelineStageFlags2 The matching Vulkan stage flags.
 */
VkPipelineStageFlags2 ConvertRenderStage(RenderStage stage);
/**
 * @brief Converts an engine image format to a Vulkan format.
 *
 * @param format The engine image format.
 * @return VkFormat The matching Vulkan format.
 */
VkFormat ConvertImageFormat(ImageFormat format);
/**
 * @brief Converts an engine image layout to a Vulkan image layout.
 *
 * @param layout The engine image layout.
 * @return VkImageLayout The matching Vulkan layout.
 */
VkImageLayout ConvertImageLayout(ImageLayout layout);
/**
 * @brief Gets the pipeline stage and access flags required for an image layout.
 *
 * @param layout The Vulkan image layout.
 * @return std::pair<VkPipelineStageFlags2, VkAccessFlags2> The stage and
 * access flags.
 */
std::pair<VkPipelineStageFlags2, VkAccessFlags2>
GetBarrierFlagsForLayout(VkImageLayout layout);
/**
 * @brief Gets the image aspect flags for a Vulkan format.
 *
 * @param format The Vulkan format.
 * @return VkImageAspectFlags The aspect flags (color, depth, and/or stencil).
 */
VkImageAspectFlags GetImageAspectFlags(VkFormat format);

/**
 * @brief Converts a shader stage to a Vulkan shader stage flag.
 *
 * @param stage The engine shader stage.
 * @return VkShaderStageFlagBits The Vulkan stage flag.
 */
VkShaderStageFlagBits GetShaderStage(ShaderStage stage);

/**
 * @brief Copies a range between two buffers using an instant command.
 *
 * @param core The Vulkan core used to submit the copy.
 * @param srcBuffer The source buffer.
 * @param dstBuffer The destination buffer.
 * @param size The number of bytes to copy.
 * @param srcOffset The byte offset into the source buffer.
 * @param dstOffset The byte offset into the destination buffer.
 */
void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size,
                VkDeviceSize srcOffset = 0, VkDeviceSize dstOffset = 0);
/**
 * @brief Copies a buffer into a two-dimensional image using an instant
 * command.
 *
 * @param core The Vulkan core used to submit the copy.
 * @param srcBuffer The source buffer.
 * @param dstImage The destination image.
 * @param width The image width in pixels.
 * @param height The image height in pixels.
 */
void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, u32 width, u32 height);
/**
 * @brief Transitions an image layout immediately through an instant command.
 *
 * @param core The Vulkan core used to submit the transition.
 * @param image The image to transition.
 * @param format The image format.
 * @param oldLayout The current image layout.
 * @param newLayout The target image layout.
 * @param baseMipLevel The first mip level to transition.
 * @param mipLevels The number of mip levels to transition.
 * @param layerCount The number of array layers to transition.
 */
void TransitionImageLayout(std::shared_ptr<VkCore> core, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount);
/**
 * @brief Records an image layout transition into a command buffer.
 *
 * @param cmd The command buffer to record into.
 * @param image The image to transition.
 * @param format The image format.
 * @param oldLayout The current image layout.
 * @param newLayout The target image layout.
 * @param baseMipLevel The first mip level to transition.
 * @param mipLevels The number of mip levels to transition.
 * @param layerCount The number of array layers to transition.
 */
void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout, u32 baseMipLevel,
                           u32 mipLevels, u32 layerCount);
/**
 * @brief Records per-layout image transitions into a command buffer.
 *
 * @param cmd The command buffer to record into.
 * @param image The image to transition.
 * @param format The image format.
 * @param currentLayouts The current layout of each subresource.
 * @param arrayLayers The number of array layers in the image.
 * @param newLayout The target image layout.
 * @param baseMipLevel The first mip level to transition.
 * @param mipLevels The number of mip levels to transition.
 * @param layerCount The number of array layers to transition.
 */
void TransitionImageLayout(::VkCommandBuffer cmd, ::VkImage image,
                           VkFormat format,
                           const std::vector<VkImageLayout> &currentLayouts,
                           u32 arrayLayers, VkImageLayout newLayout,
                           u32 baseMipLevel, u32 mipLevels, u32 layerCount);
/**
 * @brief Generates the mip chain of an image immediately.
 *
 * @param core The Vulkan core used to submit the blits.
 * @param image The image to generate mipmaps for.
 * @param format The image format.
 * @param width The image width in pixels.
 * @param height The image height in pixels.
 * @param mipLevels The number of mip levels.
 * @param layerCount The number of array layers.
 * @param oldLayout The layout to restore or transition from.
 * @param newLayout The layout to leave the image in.
 */
void GenerateMipmaps(std::shared_ptr<VkCore> core, ::VkImage image,
                     VkFormat format, u32 width, u32 height, u32 mipLevels,
                     u32 layerCount, VkImageLayout oldLayout,
                     VkImageLayout newLayout);

/**
 * @brief Assigns a debug name to a Vulkan object.
 *
 * @param core The Vulkan core providing the device.
 * @param objectType The Vulkan object type.
 * @param objectHandle The handle of the object to name.
 * @param name The debug name to assign.
 */
void SetDebugName(std::shared_ptr<VkCore> core, VkObjectType objectType,
                  u64 objectHandle, const std::string &name);
/**
 * @brief Computes the byte size of a two-dimensional array image.
 *
 * @param width The image width in pixels.
 * @param height The image height in pixels.
 * @param arrayLayers The number of array layers.
 * @param format The Vulkan image format.
 * @return VkDeviceSize The total size in bytes.
 */
VkDeviceSize GetImageSize(u32 width, u32 height, u32 arrayLayers,
                          VkFormat format);
} // namespace SnowEngine::Vulkan
