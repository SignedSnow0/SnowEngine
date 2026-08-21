#include "Framebuffer.h"

#include "Core/Application.h"
#include "Graphics/RenderPass.h"
#include "Graphics/Surface.h"
#include "RHI/VkFramebuffer.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {

std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
Framebuffer::Create(u32 width, u32 height, ImageFormat colorFormat, u32 count) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    std::shared_ptr<Vulkan::VkRenderPass> vkRenderPass;
    std::vector<Framebuffer *> framebuffers;
    framebuffers.reserve(count);
    for (u32 i = 0; i < count; i++) {
        Vulkan::VkImage *colorImage = new Vulkan::VkImage(
            vkCore, width, height, Vulkan::ConvertImageFormat(colorFormat),
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        if (i == 0) {
            vkRenderPass = std::shared_ptr<Vulkan::VkRenderPass>(
                new Vulkan::VkRenderPass(vkCore, colorImage, nullptr));
        }

        framebuffers.push_back(new Vulkan::VkFramebuffer(
            vkCore, vkRenderPass, std::unique_ptr<Vulkan::VkImage>(colorImage),
            nullptr));
    }

    return std::make_pair(framebuffers,
                          std::static_pointer_cast<RenderPass>(vkRenderPass));
}

std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
Framebuffer::Create(u32 width, u32 height, ImageFormat colorFormat,
                    ImageFormat depthFormat, u32 count) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    std::shared_ptr<Vulkan::VkRenderPass> vkRenderPass;
    std::vector<Framebuffer *> framebuffers;
    framebuffers.reserve(count);
    for (u32 i = 0; i < count; i++) {
        Vulkan::VkImage *colorImage = new Vulkan::VkImage(
            vkCore, width, height, Vulkan::ConvertImageFormat(colorFormat),
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        Vulkan::VkImage *depthImage = new Vulkan::VkImage(
            vkCore, width, height, Vulkan::ConvertImageFormat(depthFormat),
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        if (i == 0) {
            vkRenderPass = std::shared_ptr<Vulkan::VkRenderPass>(
                new Vulkan::VkRenderPass(vkCore, colorImage, depthImage));
        }

        framebuffers.push_back(new Vulkan::VkFramebuffer(
            vkCore, vkRenderPass, std::unique_ptr<Vulkan::VkImage>(colorImage),
            std::unique_ptr<Vulkan::VkImage>(depthImage)));
    }

    return std::make_pair(framebuffers,
                          std::static_pointer_cast<RenderPass>(vkRenderPass));
}

std::vector<std::shared_ptr<Framebuffer>>
Framebuffer::FromSurface(std::shared_ptr<RenderPass> renderPass,
                         std::shared_ptr<Surface> surface) {
    Vulkan::VkSurface *vkSurface =
        std::static_pointer_cast<Vulkan::VkSurface>(surface).get();

    std::vector<std::shared_ptr<Framebuffer>> framebuffers;
    for (const auto &framebuffer : vkSurface->GetFramebuffers()) {
        framebuffers.push_back(
            std::static_pointer_cast<Framebuffer>(framebuffer));
    }

    return framebuffers;
}

} // namespace SnowEngine