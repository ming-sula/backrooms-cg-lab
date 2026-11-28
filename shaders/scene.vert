#version 330 core
// scene.vert —— 主场景顶点着色器
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aMat;   // 0墙 1地 2顶 3灯板

uniform mat4 uMVP;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out float vMat;

void main() {
    vWorld = aPos;
    vNormal = aNormal;
    vUV = aUV;
    vMat = aMat;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
