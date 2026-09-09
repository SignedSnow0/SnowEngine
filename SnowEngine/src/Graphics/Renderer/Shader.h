#pragma once

#include <memory>
#include <string>

namespace SnowEngine {
class Pipeline;

enum class ShaderStage {
    Vertex,
    Fragment,
    Compute,
    Task,
    Mesh,
};

class Shader {
public:
    static Shader *Create(const std::string &filePath, ShaderStage stage,
                          const std::string &entryPoint = "main");
    virtual ~Shader() = default;

protected:
    Shader() = default;
};
} // namespace SnowEngine