#include "RenderPass.h"

#include "Core/Application.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {

// RenderPass *RenderPass::Create(ImageFormat colorFormat) {
//     auto vkCore = Application::Get()->GetGraphicsCore();
//
//     return new Vulkan::VkRenderPass(
//         vkCore, Vulkan::ConvertImageFormat(colorFormat),
//         VK_FORMAT_UNDEFINED);
// }

// RenderPass *RenderPass::Create(ImageFormat colorFormat,
//                                ImageFormat depthFormat) {
//     auto vkCore = Application::Get()->GetGraphicsCore();
//
//     return new Vulkan::VkRenderPass(vkCore,
//                                     Vulkan::ConvertImageFormat(colorFormat),
//                                   Vulkan::ConvertImageFormat(depthFormat));
// }
} // namespace SnowEngine