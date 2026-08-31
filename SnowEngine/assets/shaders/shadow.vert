#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inTangent;
layout(location = 3) in vec2 inTexCoord;

layout(push_constant) uniform PushConstants {
    mat4 Model;
    mat4 LightSpaceMatrix;
}
data;

void main() {
    gl_Position = data.LightSpaceMatrix * data.Model * vec4(inPosition, 1.0);
}
