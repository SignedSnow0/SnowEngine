#pragma once

#include <string>

#include "Graphics/Renderer/ShaderManifest.h"

namespace SnowEngine {
class Pipeline;

class Shader {
public:
    static Shader *Create(const std::string &filePath, ShaderStage stage,
                          const std::string &entryPoint = "main");
    virtual ~Shader() = default;

    virtual const ShaderManifest &GetShaderManifest() const = 0;

protected:
    Shader() = default;
};
} // namespace SnowEngine