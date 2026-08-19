#pragma once

#include <cstdint>
#include <memory>

#include <vulkan/vulkan.h>

#include "Graphics/Texture.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
VkFormat ConvertImageFormat(ImageFormat format);

void CopyBuffer(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                ::VkBuffer dstBuffer, VkDeviceSize size,
                VkDeviceSize srcOffset = 0, VkDeviceSize dstOffset = 0);
void CopyBufferToImage(std::shared_ptr<VkCore> core, ::VkBuffer srcBuffer,
                       ::VkImage dstImage, uint32_t width, uint32_t height);
uint32_t FindMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter,
                        VkMemoryPropertyFlags properties);
VkDeviceMemory AllocateMemory(VkPhysicalDevice physicalDevice, VkDevice device,
                              VkMemoryPropertyFlags properties,
                              VkMemoryRequirements memRequirements);
void TransitionImageLayout(std::shared_ptr<VkCore> core, ::VkImage image,
                           VkFormat format, VkImageLayout oldLayout,
                           VkImageLayout newLayout);
} // namespace SnowEngine::Vulkan