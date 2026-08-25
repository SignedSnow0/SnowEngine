#include "Framebuffer.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Surface.h"
#include "RHI/VkFramebuffer.h"
#include "RHI/VkImage.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {

std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
Framebuffer::Create(u32 width, u32 height, ImageFormat colorFormat, u32 count) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    std::shared_ptr<Vulkan::VkRenderPass> vkRenderPass;
    std::vector<Framebuffer *> framebuffers;
    framebuffers.reserve(count);
    for (u32 i = 0; i < count; i++) {
        auto colorImage = std::make_shared<Vulkan::VkImage>(
            vkCore, width, height, Vulkan::ConvertImageFormat(colorFormat),
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        if (i == 0) {
            vkRenderPass = std::make_shared<Vulkan::VkRenderPass>(
                vkCore, colorImage.get(), nullptr);
        }

        framebuffers.push_back(new Vulkan::VkFramebuffer(
            vkCore, vkRenderPass, std::move(colorImage), nullptr));
    }

    return std::make_pair(framebuffers,
                          std::static_pointer_cast<RenderPass>(vkRenderPass));
}

std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
Framebuffer::Create(u32 width, u32 height, ImageFormat colorFormat,
                    ImageFormat depthFormat, u32 count) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    std::shared_ptr<Vulkan::VkRenderPass> vkRenderPass;
    std::vector<Framebuffer *> framebuffers;
    framebuffers.reserve(count);
    for (u32 i = 0; i < count; i++) {
        auto colorImage = std::make_shared<Vulkan::VkImage>(
            vkCore, width, height, Vulkan::ConvertImageFormat(colorFormat),
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        auto depthImage = std::make_shared<Vulkan::VkImage>(
            vkCore, width, height, Vulkan::ConvertImageFormat(depthFormat),
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        if (i == 0) {
            vkRenderPass = std::make_shared<Vulkan::VkRenderPass>(
                vkCore, colorImage.get(), depthImage.get());
        }

        framebuffers.push_back(new Vulkan::VkFramebuffer(
            vkCore, vkRenderPass, std::move(colorImage),
            std::move(depthImage)));
    }

    return std::make_pair(framebuffers,
                          std::static_pointer_cast<RenderPass>(vkRenderPass));
}

std::vector<std::shared_ptr<Framebuffer>>
Framebuffer::FromSurface(std::shared_ptr<RenderPass> renderPass,
                         std::shared_ptr<Surface> surface) {
    auto vkSurface = std::static_pointer_cast<Vulkan::VkSurface>(surface);

    std::vector<std::shared_ptr<Framebuffer>> framebuffers;
    for (const auto &framebuffer : vkSurface->GetFramebuffers()) {
        framebuffers.push_back(
            std::static_pointer_cast<Framebuffer>(framebuffer));
    }

    return framebuffers;
}

} // namespace SnowEngine