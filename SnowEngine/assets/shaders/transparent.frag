#version 460
#extension GL_EXT_nonuniform_qualifier : require

#include "material.glsl"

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

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in vec3 inTangent;
layout(location = 4) in vec3 inBitangent;
layout(location = 5) in flat uint inMaterialIndex;
layout(location = 6) in vec4 inCurrClip;
layout(location = 7) in vec4 inPrevClip;

layout(location = 0) out vec4 outSceneColor;

layout(set = 0, binding = 1) uniform CameraData {
    mat4 View;
    mat4 InverseViewProjection;
    vec4 Position;
    vec4 ClusterParams; // x = near, y = far, z = sliceScale, w = sliceBias
} uCamera;

layout(std430, set = 0, binding = 2) readonly buffer DirectionalLights {
    DirectionalLight directionalLights[];
};

layout(std430, set = 0, binding = 3) readonly buffer PointLights {
    PointLight pointLights[];
};

layout(std430, set = 0, binding = 4) readonly buffer SpotLights {
    SpotLight spotLights[];
};

layout(set = 0, binding = 5) uniform sampler2DArrayShadow uShadowMap;

layout(set = 0, binding = 6) uniform CascadeData {
    mat4 LightSpaceMatrices[CASCADE_COUNT];
    vec4 CascadeParams[CASCADE_COUNT];
} uCascades;

layout(set = 0, binding = 7) uniform LightCounts {
    uint NumDirectionalLights;
    uint NumPointLights;
    uint NumSpotLights;
} uLightCounts;

layout(std430, set = 0, binding = 8) readonly buffer Materials {
    Material materials[];
};

layout(set = 0, binding = 9) uniform Settings {
    mat4 InverseViewProjection;
    vec3 SunDirection;
    float Time;
    float SunIntensity;
} uSky;

layout(std430, set = 0, binding = 10) readonly buffer ClusterCounts {
    uvec2 clusterCounts[];
};

layout(std430, set = 0, binding = 11) readonly buffer ClusterPointIndices {
    uint pointLightIndices[];
};

layout(std430, set = 0, binding = 12) readonly buffer ClusterSpotIndices {
    uint spotLightIndices[];
};

layout(set = 1, binding = 0) uniform sampler2D uTextures[];

const uint CLUSTER_X = 16u;
const uint CLUSTER_Y = 9u;
const uint CLUSTER_Z = 24u;
const uint MAX_LIGHTS_PER_CLUSTER = 64u;
const float PI = 3.14159265359;

const mat4 BIAS_MAT = mat4(
    0.5, 0.0, 0.0, 0.0,
    0.0, -0.5, 0.0, 0.0,
    0.0, 0.0, 1.0, 0.0,
    0.5, 0.5, 0.0, 1.0
);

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
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return GeometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           GeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

float InterleavedGradientNoise(vec2 pixel) {
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

float textureProj(vec4 shadowCoord, vec2 offset, uint cascadeIndex, float bias) {
    if (shadowCoord.w > 0.0 && shadowCoord.z > 0.0 && shadowCoord.z < 1.0) {
        return texture(uShadowMap,
                       vec4(shadowCoord.xy + offset, float(cascadeIndex),
                            shadowCoord.z - bias));
    }
    return 1.0;
}

float filterPCF(vec4 sc, uint cascadeIndex, vec3 N, vec3 L, vec2 pixelCoord) {
    vec4 params = uCascades.CascadeParams[cascadeIndex];
    float texDim = max(params.w, 1.0);
    float texelWorld = params.y / texDim;
    float worldBias = max(texelWorld * 0.5,
                          texelWorld * 3.0 * (1.0 - max(dot(N, L), 0.0)));
    float bias = worldBias / max(params.z, 1.0e-4);

    const int kSampleCount = 8;
    const float kGoldenAngle = 2.39996323;
    float filterRadius = 2.0 / texDim;
    float baseAngle = InterleavedGradientNoise(pixelCoord) * (2.0 * PI);

    float lit = 0.0;
    for (int i = 0; i < kSampleCount; ++i) {
        float r = sqrt((float(i) + 0.5) / float(kSampleCount)) * filterRadius;
        float theta = float(i) * kGoldenAngle + baseAngle;
        lit += textureProj(sc, vec2(cos(theta), sin(theta)) * r, cascadeIndex, bias);
    }
    return lit / float(kSampleCount);
}

vec3 EvaluateSkyAmbient(vec3 dir) {
    vec3 zenithColor = vec3(0.15, 0.35, 0.65);
    vec3 horizonColor = vec3(0.68, 0.82, 0.95);
    vec3 groundColor = vec3(0.08, 0.08, 0.08);
    float up = dir.y;
    vec3 sky = mix(horizonColor, zenithColor, max(up, 0.0));
    if (up < 0.0) {
        sky = mix(horizonColor, groundColor, min(-up * 2.0, 1.0));
    }
    float sunLen = length(uSky.SunDirection);
    vec3 sunDir = sunLen > 1e-6 ? (uSky.SunDirection / sunLen) : vec3(0.0, 1.0, 0.0);
    float sunGlow = pow(max(dot(dir, sunDir), 0.0), 16.0) * 0.35;
    sky += vec3(1.0, 0.95, 0.8) * sunGlow * max(uSky.SunIntensity, 0.0) * max(up, 0.0);
    return max(sky, vec3(0.0));
}

void AccumulateLight(vec3 L, vec3 V, vec3 N, vec3 radiance, vec3 albedo,
                     float metallic, float roughness, vec3 F0,
                     inout vec3 diffuseSum, inout vec3 specularSum) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return;

    vec3 halfVec = V + L;
    float halfLen = length(halfVec);
    vec3 H = halfLen > 1e-6 ? (halfVec / halfLen) : N;

    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);

    float denom = 4.0 * max(dot(N, V), 0.0) * NdotL + 0.0001;
    vec3 spec = (NDF * G * F) / denom;
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);

    diffuseSum += (kD * albedo / PI) * radiance * NdotL;
    specularSum += spec * radiance * NdotL;
}

void main() {
    Material material = materials[inMaterialIndex];
    if (!gl_FrontFacing && (material.Flags & MATERIAL_FLAG_DOUBLE_SIDED) == 0u) {
        discard;
    }

    vec4 albedoSample = texture(uTextures[nonuniformEXT(material.AlbedoTexIndex)], inUV);
    float baseAlpha = clamp(albedoSample.a * material.Opacity, 0.0, 1.0);
    if (baseAlpha <= 1e-4) {
        discard;
    }

    vec3 albedo = material.Color * albedoSample.rgb;

    vec3 normalMap = texture(uTextures[nonuniformEXT(material.NormalTexIndex)], inUV).rgb * 2.0 - 1.0;
    vec3 geomNormal = normalize(inNormal);
    if (!gl_FrontFacing) {
        geomNormal = -geomNormal;
    }
    vec3 N = geomNormal;
    float tangentLen = length(inTangent);
    float bitangentLen = length(inBitangent);
    if (tangentLen > 1e-6 && bitangentLen > 1e-6) {
        mat3 TBN = mat3(inTangent / tangentLen, inBitangent / bitangentLen, geomNormal);
        vec3 mapped = TBN * normalMap;
        if (length(mapped) > 1e-6) {
            N = normalize(mapped);
        }
    }

    vec4 mrSample = texture(uTextures[nonuniformEXT(material.MetallicRoughnessTexIndex)], inUV);
    float ao = clamp(texture(uTextures[nonuniformEXT(material.AmbientOcclusionTexIndex)], inUV).r, 0.0, 1.0);
    float roughness = clamp(mrSample.g * material.RoughnessFactor, 0.045, 1.0);
    float metallic = clamp(mrSample.b * material.MetallicFactor, 0.0, 1.0);
    vec3 emissive = max(material.EmissiveColor *
                        texture(uTextures[nonuniformEXT(material.EmissionTexIndex)], inUV).rgb *
                        material.EmissiveFactor, vec3(0.0));

    vec3 worldPos = inPosition;
    vec3 toCam = uCamera.Position.xyz - worldPos;
    float toCamLen = length(toCam);
    vec3 V = toCamLen > 1e-6 ? (toCam / toCamLen) : vec3(0.0, 0.0, 1.0);

    // Derive dielectric F0 from material IOR (default 1.5 -> 0.04).
    float ior = max(material.IOR, 1.0);
    float f0Scalar = pow((ior - 1.0) / (ior + 1.0), 2.0);
    vec3 F0 = mix(vec3(f0Scalar), albedo, metallic);

    vec3 diffuseSum = vec3(0.0);
    vec3 specularSum = vec3(0.0);

    float fragViewZ = (uCamera.View * vec4(worldPos, 1.0)).z;

    for (uint i = 0u; i < uLightCounts.NumDirectionalLights; ++i) {
        DirectionalLight light = directionalLights[i];
        float dirLen = length(light.Direction);
        if (light.Intensity <= 0.0 || dirLen <= 1e-6) continue;

        vec3 L = -light.Direction / dirLen;
        vec3 radiance = light.Color * light.Intensity;

        float shadowFactor = 1.0;
        if (light.ShadowMapIndex >= 0) {
            uint cascadeIndex = 0u;
            for (uint c = 0u; c < CASCADE_COUNT - 1u; ++c) {
                if (fragViewZ < uCascades.CascadeParams[c].x) {
                    cascadeIndex = c + 1u;
                }
            }
            vec4 shadowCoord = (BIAS_MAT * uCascades.LightSpaceMatrices[cascadeIndex]) * vec4(worldPos, 1.0);
            shadowCoord /= shadowCoord.w;
            shadowFactor = filterPCF(shadowCoord, cascadeIndex, N, L, gl_FragCoord.xy);
        }

        AccumulateLight(L, V, N, radiance * shadowFactor, albedo, metallic,
                        roughness, F0, diffuseSum, specularSum);
    }

    // Clustered local lights (point & spot).
    vec2 screenUV = clamp((inCurrClip.xy / max(inCurrClip.w, 1e-6)) * vec2(0.5, -0.5) + 0.5,
                          vec2(0.0), vec2(0.9999));
    float linearDepth = max(-fragViewZ, max(uCamera.ClusterParams.x, 1e-4));
    uint sliceZ = uint(clamp(
        floor(log(linearDepth) * uCamera.ClusterParams.z + uCamera.ClusterParams.w),
        0.0, float(CLUSTER_Z - 1u)));
    uint tileX = min(uint(screenUV.x * float(CLUSTER_X)), CLUSTER_X - 1u);
    uint tileY = min(uint(screenUV.y * float(CLUSTER_Y)), CLUSTER_Y - 1u);
    uint clusterIdx = (sliceZ * CLUSTER_Y + tileY) * CLUSTER_X + tileX;
    uvec2 lightCountsInCluster = clusterCounts[clusterIdx];
    uint clusterBase = clusterIdx * MAX_LIGHTS_PER_CLUSTER;

    for (uint idx = 0u; idx < lightCountsInCluster.x; ++idx) {
        uint i = pointLightIndices[clusterBase + idx];
        if (i >= uLightCounts.NumPointLights) continue;
        PointLight light = pointLights[i];
        if (light.Intensity <= 0.0 || light.Radius <= 1e-6) continue;

        vec3 lightDir = light.Position - worldPos;
        float dist = length(lightDir);
        if (dist <= 1e-6 || dist > light.Radius) continue;

        vec3 L = lightDir / dist;
        float attenuation = 1.0 / (dist * dist + 1.0);
        float falloff = clamp(1.0 - pow(dist / light.Radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.Color * light.Intensity * attenuation * (falloff * falloff);
        AccumulateLight(L, V, N, radiance, albedo, metallic, roughness, F0,
                        diffuseSum, specularSum);
    }

    for (uint idx = 0u; idx < lightCountsInCluster.y; ++idx) {
        uint i = spotLightIndices[clusterBase + idx];
        if (i >= uLightCounts.NumSpotLights) continue;
        SpotLight light = spotLights[i];
        float spotDirLen = length(light.Direction);
        if (light.Intensity <= 0.0 || light.Radius <= 1e-6 || spotDirLen <= 1e-6) continue;

        vec3 lightDir = light.Position - worldPos;
        float dist = length(lightDir);
        if (dist <= 1e-6 || dist > light.Radius) continue;

        vec3 L = lightDir / dist;
        float theta = dot(L, -light.Direction / spotDirLen);
        float epsilon = max(light.InnerCutoff - light.OuterCutoff, 1e-4);
        float spotIntensity = clamp((theta - light.OuterCutoff) / epsilon, 0.0, 1.0);
        if (spotIntensity <= 0.0) continue;

        float attenuation = 1.0 / (dist * dist + 1.0);
        float falloff = clamp(1.0 - pow(dist / light.Radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.Color * light.Intensity * attenuation * (falloff * falloff) * spotIntensity;
        AccumulateLight(L, V, N, radiance, albedo, metallic, roughness, F0,
                        diffuseSum, specularSum);
    }

    // Subtle sky ambient & glossy sky Fresnel reflection so glass/dielectrics
    // catch crisp environment reflections even at glancing angles.
    float NdotV = max(dot(N, V), 0.0);
    vec3 F_env = FresnelSchlick(NdotV, F0);
    vec3 R = reflect(-V, N);
    vec3 envDiff = EvaluateSkyAmbient(N) * 0.22;
    vec3 envSpec = EvaluateSkyAmbient(R) * mix(0.65, 0.15, roughness);

    diffuseSum += albedo * (1.0 - metallic) * ao * envDiff;
    specularSum += F_env * envSpec * ao;

    // Premultiplied alpha output (ONE / ONE_MINUS_SRC_ALPHA):
    // Diffuse scales by baseAlpha while Fresnel specular reflections stay
    // physically crisp on low-opacity glass; effective opacity rises at grazing
    // angles according to Fresnel reflectance.
    float specCoverage = max(F_env.r, max(F_env.g, F_env.b)) * (1.0 - roughness * 0.6);
    float finalAlpha = clamp(baseAlpha + (1.0 - baseAlpha) * specCoverage, 0.0, 1.0);
    vec3 premulColor = diffuseSum * baseAlpha + specularSum + emissive * baseAlpha;

    if (any(isnan(premulColor)) || any(isinf(premulColor))) {
        premulColor = vec3(0.0);
    }
    premulColor = clamp(premulColor, vec3(0.0), vec3(65000.0));

    outSceneColor = vec4(premulColor, finalAlpha);
}
