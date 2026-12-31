#version 450

layout(std140, set = 3, binding = 0) uniform FrameUniforms {
    vec3 uLightPos;
    vec3 uLightColor;
};

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vWorldNormal;

layout(location = 0) out vec4 FragColor;

void main() {
    vec3 normal = normalize(vWorldNormal);
    vec3 lightDir = normalize(uLightPos - vWorldPos);
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = diff * uLightColor;

    FragColor = vec4(diffuse, 1.0);
}