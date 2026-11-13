#pragma once

#include <span>
#include <string>

#include "Core/Types.h"
#include "Graphics/Renderer/ShaderManifest.h"

namespace SnowEngine {
class VkShaderManifest {
public:
    static ShaderManifest Create(const std::string &path, u64 sourceHash,
                                 std::span<const u32> bytecode);
};
} // namespace SnowEngine