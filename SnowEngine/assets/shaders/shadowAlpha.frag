#version 460
#extension GL_EXT_nonuniform_qualifier : require

#include "material.glsl"

layout(location = 0) in vec2 inUV;
layout(location = 1) in flat uint inMaterialIndex;

layout(std430, set = 0, binding = 8) readonly buffer Materials {
    Material materials[];
};

layout(set = 1, binding = 0) uniform sampler2D uTextures[];

void main() {
    Material material = materials[inMaterialIndex];
    float alpha = texture(uTextures[nonuniformEXT(material.AlbedoTexIndex)], inUV).a * material.Opacity;
    if (alpha < material.AlphaCutoff) {
        discard;
    }
}
