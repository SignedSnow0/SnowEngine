#version 450

layout (location = 0) in vec3 fragPosition;
layout (location = 1) in vec3 fragNormal;
layout (location = 2) in vec2 fragTexCoords;

layout (location = 0) out vec4 outColor;

layout (set = 0, binding = 1) uniform CameraFrag {
    vec3 Position;
} camera;

layout (set = 0, binding = 2) uniform DirectionalLight {
    vec3 Direction;
    vec3 Color;
    float Intensity;
} light;

layout (set = 1, binding = 0) uniform MaterialSettings {
    vec3 Color;
    vec3 EmissiveColor;
    float MetallicFactor;
    float RoughnessFactor;
    float EmissiveFactor;
} material;

layout (set = 1, binding = 1) uniform sampler2D albedo;

layout (push_constant) uniform PushConstants {
    uint numDirectionalLights;
    uint numPointLights;
    uint numSpotLights;
} fragmentPushConstants;

struct AmbientLight {
    vec3 Color;
    float Intensity;
};

struct DiffuseLight {
    vec3 Position;
    float AmbientStrength;
};

void main() {
    AmbientLight ambientLight = AmbientLight(vec3(1.0, 1.0, 1.0), 0.1);
    DiffuseLight diffuseLight = DiffuseLight(vec3(1.0, 1.0, 1.0), 0.5);
    float specularStrength = 0.5;

    // Ambient
    vec3 ambient = ambientLight.Intensity * ambientLight.Color;

    // Diffuse
    vec3 normal = normalize(fragNormal);
    vec3 lightDirection = normalize(diffuseLight.Position - fragPosition);
    float diffuseStrength = max(dot(normal, lightDirection), 0.0);
    vec3 diffuse = diffuseStrength * ambientLight.Color;

    // Specular
    vec3 viewDirection = normalize(camera.Position - fragPosition);
    vec3 reflectDirection = reflect(-lightDirection, fragNormal);
    float spec = pow(max(dot(viewDirection, reflectDirection), 0.0), 32);
    vec3 specular = specularStrength * spec * ambientLight.Color;

    vec3 result = (ambient + diffuse + specular) * texture(albedo, fragTexCoords).rgb;

    outColor = vec4(result, 1.0);
}