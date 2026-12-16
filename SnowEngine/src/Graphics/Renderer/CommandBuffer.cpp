#include "CommandBuffer.h"

#include "Core/Application.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
CommandBuffer *CommandBuffer::Create(u32 count, const std::string &debugName) {
    auto core = Application::Get()->GetGraphicsCore();
    auto queueFamilyIndex = core->GetGraphicsQueue().Index;

    return new Vulkan::VkCommandBuffer(core, queueFamilyIndex, count,
                                       debugName);
}
} // namespace SnowEngine