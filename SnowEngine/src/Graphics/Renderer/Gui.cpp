#include "Gui.h"

#include "Core/Application.h"
#include "RHI/VkGui.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {
Gui *Gui::Create(std::shared_ptr<Window> window,
                 std::shared_ptr<Surface> surface, ImageFormat colorFormat) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkGui(
        vkCore, window, std::static_pointer_cast<Vulkan::VkSurface>(surface),
        Vulkan::ConvertImageFormat(colorFormat));
}
} // namespace SnowEngine