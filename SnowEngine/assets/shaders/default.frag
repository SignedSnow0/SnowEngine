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
    vec3 SpecularColor;
    float Shininess;
} material;

layout(set = 1, binding = 1) uniform sampler2D albedo;

layout(push_constant) uniform PushConstants {
    layout(offset = 132) uint NumDirectionalLights;
    uint NumPointLights;
    uint NumSpotLights;
} fragmentPushConstants;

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

void main()
{
    if (texture(albedo, fragTexCoords).a < 0.1) {
        discard;
    }

    vec3 albedoColor = texture(albedo, fragTexCoords).rgb;
    vec3 normal = normalize(fragNormal);
    vec3 viewDir = normalize(camera.Position - fragPosition);

    vec3 ambient = ambientLight.Color * ambientLight.Intensity * albedoColor;

    vec3 Lo = vec3(0.0);

    for (uint i = 0u; i < fragmentPushConstants.NumDirectionalLights; ++i) {
        DirectionalLight light = directionalLights.Lights[i];

        vec3 lightDir = normalize(-light.Direction);
        float diff = max(dot(normal, lightDir), 0.0);

        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(normal, halfwayDir), 0.0), material.Shininess);

        vec3 diffuse = diff * albedoColor;
        vec3 specular = spec * material.SpecularColor;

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

        Lo += (diffuse + specular) * light.Color * light.Intensity * shadowFactor;
    }

    for (uint i = 0u; i < fragmentPushConstants.NumPointLights; ++i) {
        PointLight light = pointLights.Lights[i];

        float distance = length(light.Position - fragPosition);
        vec3 lightDir = normalize(light.Position - fragPosition);

        if (distance > light.Radius) continue;

        float normDist = distance / light.Radius;
        float attenuation = pow(clamp(1.0 - pow(normDist, light.Falloff), 0.0, 1.0), 2.0);

        float diff = max(dot(normal, lightDir), 0.0);

        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(normal, halfwayDir), 0.0), material.Shininess);

        vec3 diffuse = diff * albedoColor;
        vec3 specular = spec * material.SpecularColor;

        Lo += (diffuse + specular) * light.Color * light.Intensity * attenuation;
    }

    for (uint i = 0u; i < fragmentPushConstants.NumSpotLights; ++i) {
        SpotLight light = spotLights.Lights[i];

        float distance = length(light.Position - fragPosition);
        vec3 lightDir = normalize(light.Position - fragPosition);

        if (distance > light.Radius) continue;

        float theta = dot(-lightDir, light.Direction);
        float epsilon = light.InnerCutoff - light.OuterCutoff;
        float spotIntensity = clamp((theta - light.OuterCutoff) / epsilon, 0.0, 1.0);

        if (spotIntensity <= 0.0) continue;

        float normDist = distance / light.Radius;
        float attenuation = pow(clamp(1.0 - pow(normDist, light.Falloff), 0.0, 1.0), 2.0);

        float diff = max(dot(normal, lightDir), 0.0);

        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(normal, halfwayDir), 0.0), material.Shininess);

        vec3 diffuse = diff * albedoColor;
        vec3 specular = spec * material.SpecularColor;

        Lo += (diffuse + specular) * light.Color * light.Intensity * attenuation * spotIntensity;
    }

    vec3 result = ambient + Lo;

    outColor = vec4(result, 1.0);
}
