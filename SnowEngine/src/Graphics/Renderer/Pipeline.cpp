#include "Pipeline.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderPass.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkShader.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
Pipeline *Pipeline::Create(const std::vector<Asset<Shader>> &shaders,
                           const RenderPass *renderPass,
                           const Settings &settings) {
    auto core = Application::Get()->GetGraphicsCore();

    std::vector<const Vulkan::VkShader *> vkShaders;
    for (const auto &shader : shaders) {
        vkShaders.push_back(
            reinterpret_cast<const Vulkan::VkShader *>(shader.Get()));
    }

    const auto *vkRenderPass =
        reinterpret_cast<const Vulkan::VkRenderPass *>(renderPass);

    auto extent = Application::Get()->GetSurface()->GetExtent();

    return new Vulkan::VkPipeline(core, vkShaders,
                                  VkExtent2D{extent.x, extent.y}, vkRenderPass,
                                  settings);
}

ComputePipeline *ComputePipeline::Create(const Asset<Shader> &shader) {
    const auto *vkShader =
        reinterpret_cast<const Vulkan::VkShader *>(shader.Get());

    return new Vulkan::VkComputePipeline(Application::Get()->GetGraphicsCore(),
                                         vkShader);
}
} // namespace SnowEngine