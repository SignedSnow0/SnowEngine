#include "Graphics/Renderer/AccelerationStructure.h"

#include "Core/Application.h"
#include "RHI/VkAccelerationStructure.h"

namespace SnowEngine {
BottomLevelAccelerationStructure *
BottomLevelAccelerationStructure::Create(const BLASInput &input) {
    return new Vulkan::VkBottomLevelAccelerationStructure(
        Application::Get()->GetGraphicsCore(), input);
}

TopLevelAccelerationStructure *
TopLevelAccelerationStructure::Create(u32 instanceCount) {
    return new Vulkan::VkTopLevelAccelerationStructure(
        Application::Get()->GetGraphicsCore(), instanceCount);
}
} // namespace SnowEngine