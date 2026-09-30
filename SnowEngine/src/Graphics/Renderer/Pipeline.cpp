#include "Pipeline.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderPass.h"
#include "RHI/VkPipeline.h"
#include "RHI/VkShader.h"
#include "RHI/VkSurface.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {
Pipeline *Pipeline::Create(const std::vector<Asset<Shader>> &shaders,
                           const RenderPass *renderPass,
                           const PipelineSettings &settings) {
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

Pipeline *Pipeline::CreateDynamic(const std::vector<Asset<Shader>> &shaders,
                                  const PipelineDynamicInfo &dynamicInfo,
                                  const PipelineSettings &settings) {
    auto core = Application::Get()->GetGraphicsCore();

    std::vector<const Vulkan::VkShader *> vkShaders;
    for (const auto &shader : shaders) {
        vkShaders.push_back(
            reinterpret_cast<const Vulkan::VkShader *>(shader.Get()));
    }

    Vulkan::DynamicRenderingInfo formats;
    formats.ColorFormats.reserve(dynamicInfo.ColorAttachmentFormats.size());
    for (const auto &format : dynamicInfo.ColorAttachmentFormats) {
        formats.ColorFormats.push_back(Vulkan::ConvertImageFormat(format));
    }
    formats.DepthFormat =
        Vulkan::ConvertImageFormat(dynamicInfo.DepthAttachmentFormat);
    formats.StencilFormat =
        Vulkan::ConvertImageFormat(dynamicInfo.StencilAttachmentFormat);

    auto extent = Application::Get()->GetSurface()->GetExtent();

    return new Vulkan::VkPipeline(
        core, vkShaders, VkExtent2D{extent.x, extent.y}, formats, settings);
}

ComputePipeline *ComputePipeline::Create(const Asset<Shader> &shader) {
    const auto *vkShader =
        reinterpret_cast<const Vulkan::VkShader *>(shader.Get());

    return new Vulkan::VkComputePipeline(Application::Get()->GetGraphicsCore(),
                                         vkShader);
}

RayTracingPipeline *RayTracingPipeline::Create(
    const std::vector<Asset<Shader>> &shaders, u32 maxRecursionDepth) {
    auto core = Application::Get()->GetGraphicsCore();

    std::vector<const Vulkan::VkShader *> vkShaders;
    for (const auto &shader : shaders) {
        vkShaders.push_back(
            reinterpret_cast<const Vulkan::VkShader *>(shader.Get()));
    }

    return new Vulkan::VkRayTracingPipeline(core, vkShaders, maxRecursionDepth);
}
} // namespace SnowEngine