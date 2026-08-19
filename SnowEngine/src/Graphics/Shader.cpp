#include "Shader.h"

#include "Core/Application.h"
#include "RHI/VkShader.h"

namespace SnowEngine {
VkShaderStageFlagBits getVkShaderStage(ShaderStage stage) {
    switch (stage) {
    case ShaderStage::Vertex:
        return VK_SHADER_STAGE_VERTEX_BIT;
    case ShaderStage::Fragment:
        return VK_SHADER_STAGE_FRAGMENT_BIT;
    case ShaderStage::Compute:
        return VK_SHADER_STAGE_COMPUTE_BIT;
    default:
        LOG_ERROR("Unsupported shader stage");
        return VK_SHADER_STAGE_VERTEX_BIT;
    }
}

Shader *Shader::Create(const std::string &filePath, ShaderStage stage,
                       const std::string &entryPoint) {
    std::shared_ptr<Vulkan::VkCore> vkCore =
        Application::Get()->GetGraphicsCore();

    return Vulkan::VkShader::Create(vkCore, filePath, getVkShaderStage(stage),
                                    entryPoint);
}
}; // namespace SnowEngine