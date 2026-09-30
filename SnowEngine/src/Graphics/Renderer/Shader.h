#pragma once

#include <string>

namespace SnowEngine {
class Pipeline;

enum class ShaderStage {
    Vertex,
    Fragment,
    Compute,
    Task,
    Mesh,
    RayGen,
    RayClosestHit,
    RayMiss,
    RayAnyHit,
    RayIntersection,
    RayCallable,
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