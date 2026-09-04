#pragma once

#include "Core/Types.h"

namespace SnowEngine {
enum class VertexAttributeType {
    Float,
    Float2,
    Float3,
    Float4,
    Int,
    Int2,
    Int3,
    Int4
};

u32 GetVertexAttributeTypeSize(VertexAttributeType type);

struct VertexDescription {
    std::vector<VertexAttributeType> Attributes{};
    u32 Stride{0};

    VertexDescription() = default;
    VertexDescription(const std::vector<VertexAttributeType> &attributes);
    VertexDescription(const std::vector<VertexAttributeType> &attributes,
                      u32 stride);
};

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