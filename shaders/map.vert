#version 330 core
// map.vert —— 俯视小地图：把迷宫平面坐标映射到屏幕右上角小窗
layout (location = 0) in vec2 aP;      // 迷宫坐标 (x, z)

uniform vec2 uMin;      // 迷宫包围盒最小角
uniform vec2 uMax;      // 迷宫包围盒最大角
uniform vec2 uOrigin;   // 小地图左下角 NDC
uniform vec2 uSize;     // 小地图 NDC 尺寸

void main() {
    vec2 m = (aP - uMin) / (uMax - uMin);
    vec2 s = uOrigin + m * uSize;
    gl_Position = vec4(s, 0.0, 1.0);
}
