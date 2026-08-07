#version 450

layout (location = 0) in vec3 fragNormal;
layout (location = 1) in vec2 fragTexCoords;

layout (location = 0) out vec4 outColor;

layout (set = 1, binding = 1) uniform sampler2D albedo;

vec3 lightDir = normalize(vec3(1.0, 1.0, 1.0));

void main() {
    vec3 albedoColor = texture(albedo, fragTexCoords).rgb;

    outColor = vec4(albedoColor * max(dot(fragNormal, lightDir), 0.1), 1.0);
}