#include "DescriptorSet.h"

#include "Core/Application.h"
#include "RHI/VkDescriptorSet.h"
#include "RHI/VkPipeline.h"

namespace SnowEngine {
DescriptorSet *DescriptorSet::Create(const Pipeline *pipeline, u32 setIndex,
                                     u32 count,
                                     u32 maxVariableDescriptorCount) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkPipeline *>(pipeline), setIndex,
        count, maxVariableDescriptorCount);
}

DescriptorSet *DescriptorSet::Create(const ComputePipeline *pipeline,
                                     u32 setIndex, u32 count,
                                     u32 maxVariableDescriptorCount) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkPipeline *>(pipeline), setIndex,
        count, maxVariableDescriptorCount);
}

DescriptorSet *DescriptorSet::Create(const RayTracingPipeline *pipeline,
                                     u32 setIndex, u32 count,
                                     u32 maxVariableDescriptorCount) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkPipeline *>(pipeline), setIndex,
        count, maxVariableDescriptorCount);
}
} // namespace SnowEngine