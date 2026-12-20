#pragma once

#include <string>

#include "Graphics/Renderer/ShaderManifest.h"

namespace SnowEngine {
class Pipeline;

/**
 * @brief Backend-agnostic shader binding.
 */
class Shader {
public:
    /**
     * @brief Creates a shader for the active backend.
     *
     * @param filePath The shader file path.
     * @param stage The shader stage.
     * @param entryPoint The entry point function name.
     * @return Shader* The created shader.
     */
    static Shader *Create(const std::string &filePath, ShaderStage stage,
                          const std::string &entryPoint = "main");
    /** @brief Releases the shader. */
    virtual ~Shader() = default;

    /**
     * @brief Gets the manifest describing the compiled shader.
     *
     * @return const ShaderManifest& The shader manifest.
     */
    virtual const ShaderManifest &GetShaderManifest() const = 0;

protected:
    /** @brief Constructor for derived shader implementations. */
    Shader() = default;
};
} // namespace SnowEngine
