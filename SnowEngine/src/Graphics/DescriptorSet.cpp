#include "DescriptorSet.h"

#include "Core/Application.h"
#include "RHI/VkDescriptorSet.hpp"
#include "RHI/VkPipeline.h"

namespace SnowEngine {
DescriptorSet *DescriptorSet::Create(const Pipeline *pipeline, u32 setIndex,
                                     u32 count) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkPipeline *>(pipeline), setIndex,
        count);
}

DescriptorSet *
DescriptorSet::Create(const ComputePipeline *pipeline, u32 setIndex,
                      const std::vector<Asset<Texture>> &textures) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    return new Vulkan::VkDescriptorSet(
        vkCore, dynamic_cast<const Vulkan::VkComputePipeline *>(pipeline),
        setIndex, textures.size());
}
} // namespace SnowEngine