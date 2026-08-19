#include "CommandBuffer.h"

#include "Core/Application.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
CommandBuffer *CommandBuffer::Create(uint32_t count) {
    auto core = Application::Get()->GetGraphicsCore();
    auto queueFamilyIndex = core->GetGraphicsQueue().Index;

    return new Vulkan::VkCommandBuffer(core, queueFamilyIndex, count);
}
} // namespace SnowEngine