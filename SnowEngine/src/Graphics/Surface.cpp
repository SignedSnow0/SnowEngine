#include "Surface.h"

#include "Core/Application.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {
std::pair<Surface *, std::shared_ptr<RenderPass>>
Surface::CreateFromWindow(std::shared_ptr<Window> window, bool useDepth,
                          ImageFormat colorFormat) {
    auto [vkSurface, vkRenderPass] = Vulkan::VkSurface::CreateSurface(
        Application::Get()->GetGraphicsCore(), window, useDepth,
        Vulkan::ConvertImageFormat(colorFormat));

    return {reinterpret_cast<Surface *>(vkSurface),
            std::static_pointer_cast<RenderPass>(vkRenderPass)};
}
} // namespace SnowEngine