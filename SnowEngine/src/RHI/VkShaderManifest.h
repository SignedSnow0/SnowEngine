#pragma once

#include <span>
#include <string>

#include "Core/Types.h"
#include "Graphics/Renderer/ShaderManifest.h"

namespace SnowEngine {
/**
 * @brief Builds a ShaderManifest from a shader source path, hash, and
 * bytecode.
 */
class VkShaderManifest {
public:
    /**
     * @brief Creates a shader manifest wrapping compiled SPIR-V bytecode.
     *
     * @param path The shader source file path.
     * @param sourceHash The hash of the shader source contents.
     * @param bytecode The compiled SPIR-V bytecode words.
     * @return ShaderManifest The populated manifest.
     */
    static ShaderManifest Create(const std::string &path, u64 sourceHash,
                                 std::span<const u32> bytecode);
};
} // namespace SnowEngine
