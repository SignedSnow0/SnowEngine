#include "Gui.h"

#include "Core/Application.h"

#include "RHI/VkGui.h"

namespace SnowEngine {
Gui *Gui::Create(std::shared_ptr<Window> window,
                 std::shared_ptr<RenderPass> renderPass) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkGui(
        vkCore, window,
        std::dynamic_pointer_cast<Vulkan::VkRenderPass>(renderPass));
}
} // namespace SnowEngine