#version 450

layout (location = 0) in vec3 inPosition;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec3 inTangent;
layout (location = 3) in vec2 inTexCoords;

layout (location = 0) out vec3 fragPosition;
layout (location = 1) out vec3 fragNormal;
layout (location = 2) out vec2 fragTexCoords;

layout (set = 0, binding = 0) uniform Camera {
    mat4 view;
    mat4 proj;
} camera;

layout(push_constant) uniform PushConstants {
    mat4 modelMatrix;
    mat4 TransposeInverseModel;
} vertexPushConstants;

void main() {   
    fragPosition = vec3(vertexPushConstants.modelMatrix * vec4(inPosition, 1.0));
    fragNormal = normalize(mat3(vertexPushConstants.TransposeInverseModel) * inNormal);
    fragTexCoords = inTexCoords;

    gl_Position = camera.proj * camera.view * vec4(fragPosition, 1.0);
}