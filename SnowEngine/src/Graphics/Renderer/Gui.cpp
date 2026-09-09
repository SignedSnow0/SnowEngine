#include "Gui.h"

#include "Core/Application.h"
#include "RHI/VkGui.h"

namespace SnowEngine {
Gui *Gui::Create(std::shared_ptr<Window> window,
                 std::shared_ptr<Surface> surface,
                 std::shared_ptr<RenderPass> renderPass) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkGui(
        vkCore, window, std::static_pointer_cast<Vulkan::VkSurface>(surface),
        std::static_pointer_cast<Vulkan::VkRenderPass>(renderPass));
}
} // namespace SnowEngine