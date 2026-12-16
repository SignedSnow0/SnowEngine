#include "Shader.h"

#include "Core/Application.h"
#include "RHI/VkShader.h"
#include "RHI/VkUtils.h"

namespace SnowEngine {

Shader *Shader::Create(const std::string &filePath, ShaderStage stage,
                       const std::string &entryPoint) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    return Vulkan::VkShader::Create(vkCore, filePath,
                                    Vulkan::GetShaderStage(stage), entryPoint);
}
}; // namespace SnowEngine