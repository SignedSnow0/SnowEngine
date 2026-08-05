#version 450

layout (location = 0) in vec3 fragColor;
layout (location = 1) in vec2 fragTexCoords;

layout (location = 0) out vec4 outColor;

layout (set = 0, binding = 1) uniform sampler2D albedo;

void main() {
    vec3 albedoColor = texture(albedo, fragTexCoords).rgb;
    float alpha = texture(albedo, fragTexCoords).a;

    outColor = mix(vec4(fragColor, 1.0), vec4(albedoColor, 1.0), alpha);
}