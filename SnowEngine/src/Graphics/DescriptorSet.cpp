#include "DescriptorSet.h"

#include "Core/Application.h"
#include "RHI/VkDescriptorSet.hpp"
#include "RHI/VkGraphicsPipeline.hpp"

namespace SnowEngine {
DescriptorSet *DescriptorSet::Create(const Pipeline *pipeline, u32 setIndex,
                                     u32 count) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkGraphicsPipeline *>(pipeline),
        setIndex, count);
}
} // namespace SnowEngine