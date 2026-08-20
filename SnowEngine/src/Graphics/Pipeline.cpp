#include "Pipeline.h"

#include "Core/Application.h"
#include "Graphics/RenderPass.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkShader.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
Pipeline *Pipeline::Create(const std::vector<Asset<Shader>> &shaders,
                           const RenderPass *renderPass,
                           const Settings &settings) {
    std::vector<const Vulkan::VkShader *> vkShaders;
    for (const auto &shader : shaders) {
        vkShaders.push_back(
            reinterpret_cast<const Vulkan::VkShader *>(shader.Get()));
    }

    const Vulkan::VkRenderPass *vkRenderPass =
        reinterpret_cast<const Vulkan::VkRenderPass *>(renderPass);

    auto extent = Application::Get()->GetSurface()->GetExtent();

    return new Vulkan::VkPipeline(Application::Get()->GetGraphicsCore(),
                                  vkShaders, VkExtent2D{extent.x, extent.y},
                                  vkRenderPass, settings);
}

ComputePipeline *ComputePipeline::Create(const Asset<Shader> &shader) {
    const Vulkan::VkShader *vkShader =
        reinterpret_cast<const Vulkan::VkShader *>(shader.Get());

    return new Vulkan::VkComputePipeline(Application::Get()->GetGraphicsCore(),
                                         vkShader);
}
} // namespace SnowEngine