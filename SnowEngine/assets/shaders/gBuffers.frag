#version 460
#extension GL_EXT_nonuniform_qualifier : require

#include "material.glsl"

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in vec3 inTangent;
layout(location = 4) in vec3 inBitangent;
layout(location = 5) in flat uint inMaterialIndex;
layout(location = 6) in vec4 inCurrClip;
layout(location = 7) in vec4 inPrevClip;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec2 outNormal;
layout(location = 2) out vec2 outMotion;
layout(location = 3) out vec4 outMetallicRoughnessAo;
layout(location = 4) out vec3 outEmissive;

layout(std430, set = 0, binding = 8) readonly buffer Materials {
    Material materials[];
};

layout(set = 1, binding = 0) uniform sampler2D uTextures[];

vec2 EncodeOctNormal(vec3 n) {
    float l1 = abs(n.x) + abs(n.y) + abs(n.z);
    if (l1 <= 1e-6) {
        return vec2(0.0);
    }
    vec2 p = n.xy / l1;
    if (n.z < 0.0) {
        vec2 s = vec2(p.x >= 0.0 ? 1.0 : -1.0, p.y >= 0.0 ? 1.0 : -1.0);
        p = (1.0 - abs(p.yx)) * s;
    }
    return p;
}

void main() {
    Material material = materials[inMaterialIndex];

    vec4 albedoSample = texture(uTextures[nonuniformEXT(material.AlbedoTexIndex)], inUV);
    uint alphaMode = material.Flags & MATERIAL_FLAG_ALPHA_MODE_MASK;
    if (alphaMode == MATERIAL_ALPHA_MODE_MASK &&
        albedoSample.a * material.Opacity < material.AlphaCutoff) {
        discard;
    }

    vec3 albedo = material.Color * albedoSample.rgb;

    vec3 normalMap = texture(uTextures[nonuniformEXT(material.NormalTexIndex)], inUV).rgb * 2.0 - 1.0;
    vec3 geomNormal = normalize(inNormal);
    if (!gl_FrontFacing) {
        geomNormal = -geomNormal;
    }
    float tangentLen = length(inTangent);
    float bitangentLen = length(inBitangent);
    vec3 normal = geomNormal;
    if (tangentLen > 1e-6 && bitangentLen > 1e-6) {
        vec3 tangent = inTangent / tangentLen;
        vec3 bitangent = inBitangent / bitangentLen;
        mat3 TBN = mat3(tangent, bitangent, geomNormal);
        vec3 mapped = TBN * normalMap;
        normal = length(mapped) > 1e-6 ? normalize(mapped) : geomNormal;
    }

    outColor = vec4(albedo, 1.0);
    outNormal = EncodeOctNormal(normal);

    vec2 currNDC = inCurrClip.xy / max(inCurrClip.w, 1e-6);
    vec2 prevNDC = inPrevClip.xy / max(inPrevClip.w, 1e-6);

    vec2 motion = (currNDC - prevNDC) * vec2(0.5, -0.5);
    outMotion = motion;

    vec4 metallicRoughness = texture(uTextures[nonuniformEXT(material.MetallicRoughnessTexIndex)], inUV);
    vec4 ambientOcclusion = texture(uTextures[nonuniformEXT(material.AmbientOcclusionTexIndex)], inUV);

    outMetallicRoughnessAo = vec4(ambientOcclusion.r,
            metallicRoughness.g * material.RoughnessFactor,
            metallicRoughness.b * material.MetallicFactor, 1.0);

    vec3 emissive = material.EmissiveColor * texture(uTextures[nonuniformEXT(material.EmissionTexIndex)], inUV).rgb * material.EmissiveFactor;
    outEmissive = max(emissive, vec3(0.0));
}
