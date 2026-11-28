#version 330 core
// scene.frag —— 主场景片元着色器：程序化图集 + 多光源距离衰减 + 线性雾
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in float vMat;

uniform vec3 uCam;
uniform sampler2D uTex;
uniform vec3  uLightPos[5];
uniform vec3  uLightCol[5];
uniform float uLightInt[5];
uniform vec3  uFogColor;
uniform float uFogNear;
uniform float uFogFar;

out vec4 FragColor;

vec4 sampleAtlas() {
    int idx = int(vMat + 0.5);
    float col = float(idx % 2);
    float row = float(idx / 2);
    vec2 uv = (vUV + vec2(col, row)) * 0.5;
    return texture(uTex, uv);
}

void main() {
    vec4 texel = sampleAtlas();
    vec3 color = vec3(0.0);

    if (vMat > 2.5) {
        // 荧光灯板：自发光
        color = texel.rgb * 1.45;
    } else {
        vec3 N = normalize(vNormal);
        color = texel.rgb * 0.30;                      // 环境光（后室的底噪光）
        for (int i = 0; i < 5; ++i) {
            if (uLightInt[i] <= 0.001) continue;
            vec3 d = uLightPos[i] - vWorld;
            float dist = length(d);
            vec3 L = d / max(dist, 0.0001);
            float atten = uLightInt[i] / (1.0 + 0.22 * dist + 0.10 * dist * dist);  // 距离衰减
            float diff = max(dot(N, L), 0.0);
            color += texel.rgb * uLightCol[i] * diff * atten;
        }
    }

    // 线性雾
    float dist = length(uCam - vWorld);
    float f = clamp((dist - uFogNear) / max(uFogFar - uFogNear, 0.001), 0.0, 1.0);
    color = mix(color, uFogColor, f);

    FragColor = vec4(color, 1.0);
}
