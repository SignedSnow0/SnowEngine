#version 450

layout (location = 0) in vec3 inPosition;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec3 inTangent;
layout (location = 3) in vec2 inTexCoord;

layout (location = 0) out vec3 fragPosition;
layout (location = 1) out vec3 fragNormal;
layout (location = 2) out vec2 fragTexCoords;
layout (location = 3) out mat3 fragTBN;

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
    fragTexCoords = inTexCoord;

    vec3 T = normalize(vec3(vertexPushConstants.modelMatrix * vec4(inTangent, 0.0)));
    T = normalize(T - dot(T, fragNormal) * fragNormal);
    vec3 N = normalize(vec3(vertexPushConstants.modelMatrix * vec4(fragNormal, 0.0)));
    vec3 B = cross(N, T);

    fragTBN = mat3(T, B, N);

    gl_Position = camera.proj * camera.view * vec4(fragPosition, 1.0);
}