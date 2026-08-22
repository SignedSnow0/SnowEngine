#version 450

layout(location = 0) in vec3 fragPosition;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragTexCoords;
layout(location = 3) in mat3 fragTBN;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform CameraFrag { vec3 Position; }
camera;

layout(set = 1, binding = 0) uniform MaterialSettings {
    vec3 Color;
    vec3 EmissiveColor;
    float MetallicFactor;
    float RoughnessFactor;
    float EmissiveFactor;
}
material;

layout(set = 1, binding = 1) uniform sampler2D albedo;
layout(set = 1, binding = 2) uniform sampler2D normal;
layout(set = 1, binding = 3) uniform sampler2D metallicRoughness;
layout(set = 1, binding = 4) uniform sampler2D ambientOcclusion;
layout(set = 1, binding = 5) uniform sampler2D emission;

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
    denom = PI * denom * denom;

    return a2 / denom;
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = (roughness + 1.0);
    float k = (r * r) / 8.0;

    float denom = NdotV * (1.0 - k) + k;

    return NdotV / denom;
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

void main() {
    vec3 viewDirection = normalize(camera.Position - fragPosition);

    vec3 albedoColor = texture(albedo, fragTexCoords).rgb * material.Color.rgb;
    float metallic =
        texture(metallicRoughness, fragTexCoords).r * material.MetallicFactor;
    float roughness =
        texture(metallicRoughness, fragTexCoords).g * material.RoughnessFactor;
    float ao = texture(ambientOcclusion, fragTexCoords).r;
    vec3 emissionLight = texture(emission, fragTexCoords).rgb *
                         material.EmissiveColor.rgb * material.EmissiveFactor;

    vec3 normal = texture(normal, fragTexCoords).rgb;
    normal = normalize(normal * 2.0 - 1.0);
    normal = normalize(fragTBN * normal);

    vec3 L0 = vec3(0.0);

    vec3 F0 = vec3(0.04); // Base reflectivity for non-metals
    F0 = mix(F0, albedoColor, metallic);

    vec3 F = FresnelSchlick(max(dot(normal, viewDirection), 0.0), F0);

    float NDF = DistributionGGX(normal, viewDirection, roughness);
    float G = GeometrySmith(normal, viewDirection, viewDirection, roughness);

    vec3 numerator = NDF * G * F;
    float denominator = 4.0 * max(dot(normal, viewDirection), 0.0) *
                        max(dot(normal, viewDirection), 0.0);
    vec3 specular = numerator / max(denominator, 0.001);

    vec3 kS = F;
    vec3 kD = vec3(1.0) - kS;

    kD *= 1.0 - metallic;

    float NdotL = max(dot(normal, viewDirection), 0.0);
    L0 += (kD * albedoColor / PI + specular) * NdotL;

    vec3 ambient = vec3(0.03) * albedoColor;

    vec3 color = ambient + L0 + emissionLight;

    //color = color / (color + vec3(1.0));
    //color = pow(color, vec3(1.0 / 2.2));

    outColor = vec4(color, 1.0);
}
