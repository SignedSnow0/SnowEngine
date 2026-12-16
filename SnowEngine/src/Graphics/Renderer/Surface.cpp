#include "Surface.h"

#include "Core/Application.h"
#include "Core/Logger.h"
#include "Graphics/Renderer/RenderPass.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {
ImageFormat ColorSpaceToImageFormat(ColorSpace colorSpace) {
    switch (colorSpace) {
    case ColorSpace::Linear:
        return ImageFormat::B8G8R8A8_UNORM;
    case ColorSpace::sRGB:
        return ImageFormat::B8G8R8A8_SRGB;
    default:
        LOG_ERROR("Unsupported color space");
        return ImageFormat::Undefined;
    }
}

std::pair<Surface *, std::shared_ptr<RenderPass>>
Surface::CreateFromWindow(std::shared_ptr<Window> window, b8 useDepth,
                          ImageFormat colorFormat) {
    auto [vkSurface, vkRenderPass] = Vulkan::VkSurface::CreateSurface(
        Application::Get()->GetGraphicsCore(), window, useDepth,
        Vulkan::ConvertImageFormat(colorFormat));

    return {reinterpret_cast<Surface *>(vkSurface),
            std::static_pointer_cast<RenderPass>(vkRenderPass)};
}

Surface *Surface::CreateDynamic(std::shared_ptr<Window> window, b8 useDepth,
                                ImageFormat colorFormat) {
    return new Vulkan::VkSurface(Application::Get()->GetGraphicsCore(), window,
                                 useDepth,
                                 Vulkan::ConvertImageFormat(colorFormat));
}
} // namespace SnowEngine