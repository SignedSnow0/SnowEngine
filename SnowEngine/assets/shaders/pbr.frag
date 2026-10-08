#version 460
#extension GL_EXT_nonuniform_qualifier : require

#define CASCADE_COUNT 4

struct DirectionalLight {
    vec3 Direction;
    vec3 Color;
    float Intensity;
    int ShadowMapIndex;
};

struct PointLight {
    vec3 Position;
    vec3 Color;
    float Radius;
    float Intensity;
    float Falloff;
};

struct SpotLight {
    vec3 Position;
    vec3 Direction;
    vec3 Color;
    float InnerCutoff;
    float OuterCutoff;
    float Intensity;
    float Radius;
    float Falloff;
};

struct MaterialData {
    vec3 Color;
    float MetallicFactor;
    vec3 EmissiveColor;
    float RoughnessFactor;
    float EmissiveFactor;
};

const mat4 BIAS_MAT = mat4(
        0.5, 0.0, 0.0, 0.0,
        0.0, -0.5, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.5, 0.5, 0.0, 1.0
    );

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in vec3 inTangent;
layout(location = 4) in vec3 inBitangent;
layout(location = 5) in flat uint inMaterialIndex;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform CameraFrag {
    mat4 View;
    vec3 Position;
} uCamera;

layout(set = 0, binding = 2) uniform AmbientLight {
    vec3 Color;
    float Intensity;
} uAmbientLight;

layout(std430, set = 0, binding = 3) readonly buffer DirectionalLights {
    DirectionalLight directionalLights[];
};

layout(std430, set = 0, binding = 4) readonly buffer PointLights {
    PointLight pointLights[];
};

layout(std430, set = 0, binding = 5) readonly buffer SpotLights {
    SpotLight spotLights[];
};

layout(set = 0, binding = 6) uniform sampler2DArray uShadowMap;

layout(set = 0, binding = 7) uniform CascadeData {
    mat4 LightSpaceMatrices[CASCADE_COUNT];
    vec4 SplitDepths[CASCADE_COUNT];
} uCascades;

layout(std430, set = 0, binding = 8) readonly buffer Materials {
    MaterialData materials[];
};

layout(set = 0, binding = 9) uniform sampler2D uAlbedoMap[];
layout(set = 0, binding = 10) uniform sampler2D uNormalMap[];
layout(set = 0, binding = 11) uniform sampler2D uMetallicRoughnessMap[];
layout(set = 0, binding = 12) uniform sampler2D uAmbientOcclusionMap[];
layout(set = 0, binding = 13) uniform sampler2D uEmissionMap[];

layout(set = 0, binding = 17) uniform LightCounts {
    uint NumDirectionalLights;
    uint NumPointLights;
    uint NumSpotLights;
} uLightCounts;

const float PI = 3.14159265359;

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;

    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    return a2 / (PI * denom * denom);
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = (roughness + 1.0);
    float k = (r * r) / 8.0;

    return NdotV / (NdotV * (1.0 - k) + k);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

vec3 CalculateDirectLight(vec3 L, vec3 V, vec3 N, vec3 radiance, vec3 albedo, float metallic, float roughness, vec3 F0) {
    vec3 H = normalize(V + L);
    float NdotL = max(dot(N, L), 0.0);

    if (NdotL <= 0.0) return vec3(0.0);

    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 numerator = NDF * G * F;
    float denominator = 4.0 * max(dot(N, V), 0.0) * NdotL + 0.0001; // Avoid divide-by-zero
    vec3 specular = numerator / denominator;

    vec3 kS = F;
    vec3 kD = (vec3(1.0) - kS) * (1.0 - metallic);

    return (kD * albedo / PI + specular) * radiance * NdotL;
}

float textureProj(vec4 shadowCoord, vec2 offset, uint cascadeIndex) {
    float shadow = 1.0;
    float bias = 0.005;

    if (shadowCoord.z > -1.0 && shadowCoord.z < 1.0) {
        float dist = texture(uShadowMap, vec3(shadowCoord.st + offset, cascadeIndex)).r;
        if (shadowCoord.w > 0 && dist < shadowCoord.z - bias) {
            shadow = 0.3;
        }
    }
    return shadow;
}

float filterPCF(vec4 sc, uint cascadeIndex)
{
    ivec2 texDim = textureSize(uShadowMap, 0).xy;
    float scale = 0.75;
    float dx = scale * 1.0 / float(texDim.x);
    float dy = scale * 1.0 / float(texDim.y);

    float shadowFactor = 0.0;
    int count = 0;
    int range = 1;

    for (int x = -range; x <= range; x++) {
        for (int y = -range; y <= range; y++) {
            shadowFactor += textureProj(sc, vec2(dx * x, dy * y), cascadeIndex);
            count++;
        }
    }
    return shadowFactor / count;
}

void main() {
    uint materialIndex = nonuniformEXT(inMaterialIndex);
    MaterialData material = materials[materialIndex];

    vec4 albedoTex = texture(uAlbedoMap[materialIndex], inUV);
    if (albedoTex.a < 0.1) {
        discard;
    }

    vec3 albedoColor = albedoTex.rgb * material.Color;

    float metallic = material.MetallicFactor
            * texture(uMetallicRoughnessMap[materialIndex], inUV).b;
    float roughness = material.RoughnessFactor
            * texture(uMetallicRoughnessMap[materialIndex], inUV).g;

    float ao = texture(uAmbientOcclusionMap[materialIndex], inUV).r;

    vec3 emissionLight = texture(uEmissionMap[materialIndex], inUV).rgb
            * material.EmissiveColor
            * material.EmissiveFactor;

    vec3 textureNormal =
        texture(uNormalMap[materialIndex], inUV).rgb * 2.0 - 1.0;
    vec3 N = normalize(mat3(inTangent, inBitangent, inNormal) * textureNormal);

    vec3 V = normalize(uCamera.Position - inPosition);

    vec3 F0 = mix(vec3(0.04), albedoColor, metallic);

    vec3 Lo = vec3(0.0);

    float viewDepth = -(uCamera.View * vec4(inPosition, 1.0)).z;

    for (uint i = 0u; i < uLightCounts.NumDirectionalLights; ++i) {
        DirectionalLight light = directionalLights[i];

        vec3 L = normalize(-light.Direction);
        vec3 radiance = light.Color * light.Intensity;

        float shadowFactor = 1.0;
        if (light.ShadowMapIndex >= 0) {
            uint cascadeIndex = 0;
            float viewZ = (uCamera.View * vec4(inPosition, 1.0)).z;
            for (uint i = 0; i < CASCADE_COUNT - 1; ++i) {
                if (viewZ < uCascades.SplitDepths[i].x) {
                    cascadeIndex = i + 1;
                }
            }

            vec4 shadowCoord = (BIAS_MAT * uCascades.LightSpaceMatrices[cascadeIndex]) * vec4(inPosition, 1.0);
            shadowCoord /= shadowCoord.w;

            shadowFactor = filterPCF(shadowCoord, cascadeIndex);
        }

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0) * shadowFactor;
    }

    for (uint i = 0u; i < uLightCounts.NumPointLights; ++i) {
        PointLight light = pointLights[i];

        vec3 lightDir = light.Position - inPosition;
        float distance = length(lightDir);

        if (distance > light.Radius) continue;

        vec3 L = normalize(lightDir);

        float attenuation = 1.0 / (distance * distance + 1.0);
        float falloff = clamp(1.0 - pow(distance / light.Radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.Color * light.Intensity * attenuation * (falloff * falloff);

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0);
    }

    for (uint i = 0u; i < uLightCounts.NumSpotLights; ++i) {
        SpotLight light = spotLights[i];

        vec3 lightDir = light.Position - inPosition;
        float distance = length(lightDir);

        if (distance > light.Radius) continue;

        vec3 L = normalize(lightDir);

        float theta = dot(L, normalize(-light.Direction));
        float epsilon = light.InnerCutoff - light.OuterCutoff;
        float spotIntensity = clamp((theta - light.OuterCutoff) / epsilon, 0.0, 1.0);

        if (spotIntensity <= 0.0) continue;

        float attenuation = 1.0 / (distance * distance + 1.0);
        float falloff = clamp(1.0 - pow(distance / light.Radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.Color * light.Intensity * attenuation * (falloff * falloff) * spotIntensity;

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0);
    }

    vec3 ambient = uAmbientLight.Color * uAmbientLight.Intensity * albedoColor * ao;
    vec3 finalColor = ambient + Lo + emissionLight;

    outColor = vec4(finalColor, 1.0);
}
