#include "Vertex.h"

#include "Core/Logger.h"

namespace SnowEngine {
VertexDescription::VertexDescription(
    const std::vector<VertexAttributeType> &attributes)
    : Attributes(attributes) {
    Stride = 0;
    for (const auto &attr : Attributes) {
        Stride += GetVertexAttributeTypeSize(attr);
    }
}

VertexDescription::VertexDescription(
    const std::vector<VertexAttributeType> &attributes, u32 stride)
    : Attributes(attributes), Stride(stride) {}

u32 GetVertexAttributeTypeSize(VertexAttributeType type) {
    switch (type) {
    case VertexAttributeType::Float:
        return sizeof(f32);
    case VertexAttributeType::Float2:
        return sizeof(f32) * 2;
    case VertexAttributeType::Float3:
        return sizeof(f32) * 3;
    case VertexAttributeType::Float4:
        return sizeof(f32) * 4;
    case VertexAttributeType::Int:
        return sizeof(i32);
    case VertexAttributeType::Int2:
        return sizeof(i32) * 2;
    case VertexAttributeType::Int3:
        return sizeof(i32) * 3;
    case VertexAttributeType::Int4:
        return sizeof(i32) * 4;
    default:
        LOG_ERROR("Unknown vertex attribute type");
        return 0;
    }
}
} // namespace SnowEngine