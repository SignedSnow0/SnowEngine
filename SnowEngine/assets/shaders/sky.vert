#version 460

layout(location = 0) out vec2 outPosition;

void main() {
    outPosition = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(outPosition * 2.0 - 1.0, 1.0, 1.0);
}
