#pragma once

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
/**
 * @brief Gets the byte size of a vertex attribute type.
 *
 * @param type The vertex attribute type.
 * @return u32 The attribute size in bytes.
 */
u32 GetVertexAttributeTypeSize(VertexAttributeType type);

/**
 * @brief Standard PBR vertex layout (position, normal, tangent, UV).
 */
struct alignas(16) Vertex {
    vec3 Position{}; ///< Object-space position.
    f32 _pad0{0.0f};
    vec3 Normal{};   ///< Object-space normal.
    f32 _pad1{0.0f};
    vec4 Tangent{0.0f, 0.0f, 0.0f,
                 1.0f}; ///< Object-space tangent (xyz) + bitangent sign (w).
    vec2 UV{};          ///< Texture coordinates.
    vec2 _pad3{0.0f, 0.0f};
};
static_assert(sizeof(Vertex) == 64);
} // namespace SnowEngine
