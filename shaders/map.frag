#version 330 core
// map.frag —— 小地图纯色输出（透明度由混合控制）
uniform vec4 uColor;
out vec4 FragColor;
void main() {
    FragColor = uColor;
}
