#version 450

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexcoord;

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vWorldNormal;

layout(std140, set = 1, binding = 0) uniform FrameUniforms {
    mat4 uViewProj;
};

layout(std140, set = 1, binding = 1) uniform ObjectUniforms {
    mat4 uModel;
};

void main() {
    gl_Position = uViewProj * uModel * vec4(aPosition, 1.0);
    vWorldPos = (uViewProj * uModel * vec4(aPosition, 1.0)).xyz;
    vWorldNormal = mat3(uModel) * aNormal;
}