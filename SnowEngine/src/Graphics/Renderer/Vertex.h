#pragma once

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
u32 GetVertexAttributeTypeSize(VertexAttributeType type);

struct Vertex {
    vec3 Position;
    float _padding0;
    vec3 Normal;
    float _padding1;
    vec3 Tangent;
    float _padding2;
    vec2 UV;
    vec2 _padding3;
};
} // namespace SnowEngine