#version 460

#define CASCADE_COUNT 4

layout(location = 0) in vec3 fragPosition;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoords;
layout(location = 3) in vec3 fragTangent;
layout(location = 4) in vec3 fragBitangent;
layout(location = 5) in vec3 fragTbnNormal;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform CameraFrag {
    mat4 View;
    vec3 Position;
} camera;

layout(set = 0, binding = 2) uniform AmbientLight {
    vec3 Color;
    float Intensity;
} ambientLight;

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

layout(std430, set = 0, binding = 3) readonly buffer DirectionalLights {
    DirectionalLight Lights[];
} directionalLights;

layout(std430, set = 0, binding = 4) readonly buffer PointLights {
    PointLight Lights[];
} pointLights;

layout(std430, set = 0, binding = 5) readonly buffer SpotLights {
    SpotLight Lights[];
} spotLights;

layout(set = 0, binding = 6) uniform sampler2DArray shadowMap;

layout(set = 0, binding = 7) uniform CascadeData {
    mat4 LightSpaceMatrices[CASCADE_COUNT];
    vec4 SplitDepths[CASCADE_COUNT];
} cascades;

layout(set = 1, binding = 0) uniform MaterialSettings {
    vec3 Color;
    vec3 EmissiveColor;
    float MetallicFactor;
    float RoughnessFactor;
    float EmissiveFactor;
} material;

layout(set = 1, binding = 1) uniform sampler2D albedoMap;
layout(set = 1, binding = 2) uniform sampler2D normalMap;
layout(set = 1, binding = 3) uniform sampler2D metallicRoughnessMap;
layout(set = 1, binding = 4) uniform sampler2D ambientOcclusionMap;
layout(set = 1, binding = 5) uniform sampler2D emissionMap;

layout(push_constant) uniform PushConstants {
    layout(offset = 132) uint NumDirectionalLights;
    uint NumPointLights;
    uint NumSpotLights;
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

const mat4 biasMat = mat4(
        0.5, 0.0, 0.0, 0.0,
        0.0, -0.5, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.5, 0.5, 0.0, 1.0
    );

float textureProj(vec4 shadowCoord, vec2 offset, uint cascadeIndex)
{
    float shadow = 1.0;
    float bias = 0.005;

    if (shadowCoord.z > -1.0 && shadowCoord.z < 1.0) {
        float dist = texture(shadowMap, vec3(shadowCoord.st + offset, cascadeIndex)).r;
        if (shadowCoord.w > 0 && dist < shadowCoord.z - bias) {
            shadow = 0.3;
        }
    }
    return shadow;
}

float filterPCF(vec4 sc, uint cascadeIndex)
{
    ivec2 texDim = textureSize(shadowMap, 0).xy;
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
    if (texture(albedoMap, fragTexCoords).a < 0.1) {
        discard;
    }

    vec3 albedoColor = texture(albedoMap, fragTexCoords).rgb * material.Color;
    float metallic = texture(metallicRoughnessMap, fragTexCoords).b * material.MetallicFactor;
    float roughness = texture(metallicRoughnessMap, fragTexCoords).g * material.RoughnessFactor;
    float ao = texture(ambientOcclusionMap, fragTexCoords).r;
    vec3 emissionLight = texture(emissionMap, fragTexCoords).rgb * material.EmissiveColor * material.EmissiveFactor;

    vec3 N = texture(normalMap, fragTexCoords).rgb * 2.0 - 1.0;
    N = normalize(mat3(fragTangent, fragBitangent, fragTbnNormal) * N);

    vec3 V = normalize(camera.Position - fragPosition);

    vec3 F0 = mix(vec3(0.04), albedoColor, metallic);

    vec3 Lo = vec3(0.0);

    float viewDepth = -(camera.View * vec4(fragPosition, 1.0)).z;

    for (uint i = 0u; i < fragmentPushConstants.NumDirectionalLights; ++i) {
        DirectionalLight light = directionalLights.Lights[i];
        vec3 L = normalize(-light.Direction);
        vec3 radiance = light.Color * light.Intensity;

        float shadowFactor = 1.0;
        if (light.ShadowMapIndex >= 0) {
            uint cascadeIndex = 0;
            float viewZ = (camera.View * vec4(fragPosition, 1.0)).z;
            for (uint i = 0; i < CASCADE_COUNT - 1; ++i) {
                if (viewZ < cascades.SplitDepths[i].x) {
                    cascadeIndex = i + 1;
                }
            }

            vec4 shadowCoord = (biasMat * cascades.LightSpaceMatrices[cascadeIndex]) * vec4(fragPosition, 1.0);
            shadowCoord /= shadowCoord.w;

            shadowFactor = filterPCF(shadowCoord, cascadeIndex);
        }

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0) * shadowFactor;
    }

    for (uint i = 0u; i < fragmentPushConstants.NumPointLights; ++i) {
        PointLight light = pointLights.Lights[i];
        vec3 lightDir = light.Position - fragPosition;
        float distance = length(lightDir);

        if (distance > light.Radius) continue;

        vec3 L = normalize(lightDir);

        float attenuation = 1.0 / (distance * distance + 1.0);
        float falloff = clamp(1.0 - pow(distance / light.Radius, 4.0), 0.0, 1.0);
        vec3 radiance = light.Color * light.Intensity * attenuation * (falloff * falloff);

        Lo += CalculateDirectLight(L, V, N, radiance, albedoColor, metallic, roughness, F0);
    }

    for (uint i = 0u; i < fragmentPushConstants.NumSpotLights; ++i) {
        SpotLight light = spotLights.Lights[i];
        vec3 lightDir = light.Position - fragPosition;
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

    vec3 ambient = ambientLight.Color * ambientLight.Intensity * albedoColor * ao;
    vec3 finalColor = ambient + Lo + emissionLight;

    outColor = vec4(finalColor, 1.0);
}
