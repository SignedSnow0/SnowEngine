#version 450

#define CASCADE_COUNT 4

layout(location = 0) in vec3 fragPosition;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoords;
layout(location = 3) in mat3 fragTBN;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform CameraFrag {
    mat4 view;
    vec3 position;
} camera;

layout(set = 0, binding = 2) uniform AmbientLight {
    vec3 color;
    float intensity;
} ambientLight;

struct DirectionalLight {
    vec3 direction;
    vec3 color;
    float intensity;
    int shadowMapIndex;
};

struct PointLight {
    vec3 position;
    vec3 color;
    float radius;
    float intensity;
    float falloff;
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    vec3 color;
    float innerCutoff;
    float outerCutoff;
    float intensity;
    float radius;
    float falloff;
};

layout(std430, set = 0, binding = 3) readonly buffer DirectionalLights {
    DirectionalLight lights[];
} directionalLights;

layout(std430, set = 0, binding = 4) readonly buffer PointLights {
    PointLight lights[];
} pointLights;

layout(std430, set = 0, binding = 5) readonly buffer SpotLights {
    SpotLight lights[];
} spotLights;

layout(set = 0, binding = 6) uniform sampler2DArrayShadow shadowMapArray;

layout(set = 0, binding = 7) uniform CascadeData {
    mat4 lightSpaceMatrices[CASCADE_COUNT];
    vec4 splitDepths[CASCADE_COUNT];
} cascades;

layout(set = 1, binding = 0) uniform MaterialSettings {
    vec3 color;
    vec3 emissiveColor;
    float metallicFactor;
    float roughnessFactor;
    float emissiveFactor;
} material;

layout(set = 1, binding = 1) uniform sampler2D albedoMap;
layout(set = 1, binding = 2) uniform sampler2D normalMap;
layout(set = 1, binding = 3) uniform sampler2D metallicRoughnessMap;
layout(set = 1, binding = 4) uniform sampler2D ambientOcclusionMap;
layout(set = 1, binding = 5) uniform sampler2D emissionMap;

layout(push_constant) uniform PushConstants {
    layout(offset = 128) uint numDirectionalLights;
    uint numPointLights;
    uint numSpotLights;
} fragmentPushConstants;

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
    // Direct lighting formulation of k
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

float SampleCascade(vec3 worldPos, int cascadeIndex) {
    vec4 clipPos =
        cascades.lightSpaceMatrices[cascadeIndex] * vec4(worldPos, 1.0);
    if (clipPos.w <= 0.0) {
        return 1.0;
    }

    vec3 uvd = clipPos.xyz / clipPos.w * 0.5 + 0.5;
    uvd.y = 1.0 - uvd.y;

    if (uvd.z <= 0.0 || uvd.z >= 1.0 || uvd.x <= 0.0 || uvd.x >= 1.0 ||
            uvd.y <= 0.0 || uvd.y >= 1.0) {
        return 1.0;
    }

    vec2 texelSize = 1.0 / textureSize(shadowMapArray, 0).xy;
    float depthBias = 2.0 * texelSize.x;

    float shadow = 0.0;
    for (int x = -1; x <= 0; ++x) {
        for (int y = -1; y <= 0; ++y) {
            vec2 offset = vec2(float(x), float(y)) * texelSize;
            vec4 samplePos =
                vec4(uvd.xy + offset, float(cascadeIndex), uvd.z - depthBias);
            shadow += texture(shadowMapArray, samplePos);
        }
    }

    return 1.0 - shadow * 0.25;
}

float CalculateCSMShadow(vec3 worldPos, float viewDepth) {
    int cascadeIndex = CASCADE_COUNT - 1;
    for (int i = 0; i < CASCADE_COUNT - 1; ++i) {
        if (viewDepth < cascades.splitDepths[i].x) {
            cascadeIndex = i;
            break;
        }
    }

    float thisShadow = SampleCascade(worldPos, cascadeIndex);

    if (cascadeIndex >= CASCADE_COUNT - 1) {
        return thisShadow;
    }

    float farSplit = cascades.splitDepths[cascadeIndex].x;
    float blendBand = 1.0;
    float frac = (farSplit - viewDepth) / blendBand;
    float blend = clamp(frac, 0.0, 1.0);

    int nextCascade = cascadeIndex + 1;
    float nextShadow = SampleCascade(worldPos, nextCascade);

    return mix(nextShadow, thisShadow, blend);
}

void main() {
    vec3 albedoColor = texture(albedoMap, fragTexCoords).rgb * material.color;
    float metallic = texture(metallicRoughnessMap, fragTexCoords).b * material.metallicFactor;
    float roughness = texture(metallicRoughnessMap, fragTexCoords).g * material.roughnessFactor;
    float ao = texture(ambientOcclusionMap, fragTexCoords).r;
    vec3 emissionLight = texture(emissionMap, fragTexCoords).rgb * material.emissiveColor * material.emissiveFactor;

    vec3 N = texture(normalMap, fragTexCoords).rgb * 2.0 - 1.0;
    N = normalize(fragTBN * N);

    vec3 V = normalize(camera.position - fragPosition);

    vec3 F0 = mix(vec3(0.04), albedoColor, metallic);

    vec3 Lo = vec3(0.0);

    float viewDepth = -(camera.view * vec4(fragPosition, 1.0)).z;

    for (uint i = 0u; i < fragmentPushConstants.numDirectionalLights; ++i) {
        DirectionalLight light = directionalLights.lights[i];
        vec3 L = normalize(-light.direction);
        vec3 radiance = light.color * light.intensity;

        float shadowVisibility = 1.0;
        if (light.shadowMapIndex >= 0) {
            shadowVisibility = CalculateCSMShadow(fragPosition, viewDepth);
        }

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0) * shadowVisibility;
    }

    for (uint i = 0u; i < fragmentPushConstants.numPointLights; ++i) {
        PointLight light = pointLights.lights[i];
        vec3 lightDir = light.position - fragPosition;
        float distance = length(lightDir);

        if (distance > light.radius) continue;

        vec3 L = normalize(lightDir);

        float attenuation = 1.0 / (distance * distance + 1.0);
        float falloff = clamp(1.0 - pow(distance / light.radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.color * light.intensity * attenuation * (falloff * falloff);

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0);
    }

    for (uint i = 0u; i < fragmentPushConstants.numSpotLights; ++i) {
        SpotLight light = spotLights.lights[i];
        vec3 lightDir = light.position - fragPosition;
        float distance = length(lightDir);

        if (distance > light.radius) continue;

        vec3 L = normalize(lightDir);

        float theta = dot(L, normalize(-light.direction));
        float epsilon = light.innerCutoff - light.outerCutoff;
        float spotIntensity = clamp((theta - light.outerCutoff) / epsilon, 0.0, 1.0);

        if (spotIntensity <= 0.0) continue;

        float attenuation = 1.0 / (distance * distance + 1.0);
        float falloff = clamp(1.0 - pow(distance / light.radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.color * light.intensity * attenuation * (falloff * falloff) * spotIntensity;

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0);
    }

    vec3 ambient = ambientLight.color * ambientLight.intensity * albedoColor * ao;
    vec3 finalColor = ambient + Lo + emissionLight;

    outColor = vec4(finalColor, 1.0);
}
