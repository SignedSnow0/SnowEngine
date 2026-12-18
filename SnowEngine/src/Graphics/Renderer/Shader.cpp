#include "Shader.h"

#include "Core/Application.h"
#include "Graphics/Renderer/RenderDevice.h"

namespace SnowEngine {
Shader *Shader::Create(const std::string &filePath, ShaderStage stage,
                       const std::string &entryPoint) {
    return Application::Get()->GetRenderDevice()->CreateShader(filePath, stage,
                                                               entryPoint);
}
} // namespace SnowEngine
