#version 460
#extension GL_EXT_nonuniform_qualifier : require

struct Material {
    vec3 Color;
    float MetallicFactor;
    vec3 EmissiveColor;
    float RoughnessFactor;
    float EmissiveFactor;
};

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in vec3 inTangent;
layout(location = 4) in vec3 inBitangent;
layout(location = 5) in flat uint inMaterialIndex;
layout(location = 6) in vec4 inCurrClip;
layout(location = 7) in vec4 inPrevClip;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outMotion;
layout(location = 3) out vec4 outMetallicRoughnessAo;
layout(location = 4) out vec4 outEmissive;

layout(std430, set = 0, binding = 8) readonly buffer Materials {
    Material materials[];
};

layout(set = 0, binding = 9) uniform sampler2D uAlbedoMap[];
layout(set = 0, binding = 10) uniform sampler2D uNormalMap[];
layout(set = 0, binding = 11) uniform sampler2D uMetallicRoughnessMap[];
layout(set = 0, binding = 12) uniform sampler2D uAmbientOcclusionMap[];
layout(set = 0, binding = 13) uniform sampler2D uEmissionMap[];

void main() {
    Material material = materials[inMaterialIndex];

    vec3 albedo = material.Color * texture(uAlbedoMap[inMaterialIndex], inUV).rgb;

    vec3 normal = texture(uNormalMap[inMaterialIndex], inUV).rgb * 2.0 - 1.0;
    vec3 tangent = normalize(inTangent);
    vec3 bitangent = normalize(inBitangent);
    mat3 TBN = mat3(tangent, bitangent, inNormal);
    normal = normalize(TBN * normal);

    outColor = vec4(albedo, 1.0);
    outNormal = vec4(normal, 1.0);

    vec2 currNDC = inCurrClip.xy / max(inCurrClip.w, 1e-6);
    vec2 prevNDC = inPrevClip.xy / max(inPrevClip.w, 1e-6);

    vec2 motion = (currNDC - prevNDC) * vec2(0.5, -0.5);
    outMotion = vec4(motion, 0.0, 1.0);

    vec4 metallicRoughness = texture(uMetallicRoughnessMap[inMaterialIndex], inUV);
    vec4 ambientOcclusion = texture(uAmbientOcclusionMap[inMaterialIndex], inUV);

    outMetallicRoughnessAo = vec4(ambientOcclusion.r,
            metallicRoughness.g * material.RoughnessFactor,
            metallicRoughness.b * material.MetallicFactor, 1.0);

    vec3 emissive = material.EmissiveColor * texture(uEmissionMap[inMaterialIndex], inUV).rgb * material.EmissiveFactor;
    outEmissive = vec4(emissive, 1.0);
}
