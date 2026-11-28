// TextureGen.h —— 运行时算法生成全部纹理（满足上机约束3：禁止外部图片）
// 2x2 图集 512x512：tile0 泛黄墙纸 / tile1 潮湿地毯 / tile2 天花板矿棉板 / tile3 荧光灯板
#pragma once
#include <vector>
#include <cmath>
#include <cstdint>

namespace texgen {

inline float hash21(float x, float y) {
    float h = std::sin(x * 127.1f + y * 311.7f) * 43758.5453123f;
    return h - std::floorf(h);
}

inline float vnoise(float x, float y) {
    float xi = std::floorf(x), yi = std::floorf(y);
    float xf = x - xi, yf = y - yi;
    float u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    float a = hash21(xi, yi), b = hash21(xi + 1, yi), c = hash21(xi, yi + 1), d = hash21(xi + 1, yi + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

inline float fbm(float x, float y, int oct = 4) {
    float s = 0.0f, amp = 0.5f, f = 1.0f;
    for (int i = 0; i < oct; ++i) {
        s += amp * vnoise(x * f, y * f);
        f *= 2.03f;
        amp *= 0.5f;
    }
    return s;
}

inline uint8_t cl8(float v) {
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return (uint8_t)std::lround(v);
}

// 生成 512x512 RGBA 图集
inline std::vector<uint8_t> buildAtlas() {
    const int T = 256, A = 512;
    std::vector<uint8_t> img(A * A * 4, 255);
    auto put = [&](int tx, int ty, int px, int py, float r, float g, float b) {
        int x = tx * T + px, y = ty * T + py;
        uint8_t* p = &img[(y * A + x) * 4];
        p[0] = cl8(r); p[1] = cl8(g); p[2] = cl8(b); p[3] = 255;
    };
    for (int py = 0; py < T; ++py) {
        for (int px = 0; px < T; ++px) {
            float u = px / (float)T, v = py / (float)T;

            // tile0 墙纸：暗黄底 + 细竖条纹 + 噪声污渍（低恐：水渍霉斑）
            {
                float stripe = 0.5f + 0.5f * std::sinf(u * 3.14159f * 24.0f);
                float grain = fbm(u * 26.0f, v * 26.0f, 4);
                float stain = fbm(u * 5.0f + 11.7f, v * 5.0f + 3.1f, 4);
                stain = stain > 0.62f ? (stain - 0.62f) / 0.38f : 0.0f;   // 局部深色水渍
                float base = 168.0f + 26.0f * stripe + 18.0f * (grain - 0.5f);
                float r = base * 1.00f, g = base * 0.86f, b = base * 0.42f;
                r *= (1.0f - 0.45f * stain); g *= (1.0f - 0.50f * stain); b *= (1.0f - 0.42f * stain);
                // 墙裙线：底部一条更暗的踢脚带
                if (v > 0.93f) { r *= 0.55f; g *= 0.55f; b *= 0.50f; }
                put(0, 0, px, py, r, g, b);
            }
            // tile1 地毯：湿黄的圈绒噪声 + 深色潮斑
            {
                float n1 = fbm(u * 48.0f, v * 48.0f, 5);
                float n2 = vnoise(u * 160.0f, v * 160.0f);
                float damp = fbm(u * 3.0f + 41.2f, v * 3.0f + 7.7f, 3);
                damp = damp > 0.55f ? (damp - 0.55f) / 0.45f : 0.0f;
                float base = 96.0f + 46.0f * n1 + 22.0f * (n2 - 0.5f);
                float r = base * 1.00f, g = base * 0.92f, b = base * 0.52f;
                r *= (1.0f - 0.5f * damp); g *= (1.0f - 0.48f * damp); b *= (1.0f - 0.35f * damp);
                put(1, 0, px, py, r, g, b);
            }
            // tile2 天花板：矿棉板 + 网格缝 + 斑点
            {
                float speck = vnoise(u * 220.0f, v * 220.0f);
                float base = 205.0f + 26.0f * (speck - 0.5f) + 10.0f * (fbm(u * 12.0f, v * 12.0f, 3) - 0.5f);
                float gu = std::fminf(u, 1.0f - u), gv = std::fminf(v, 1.0f - v);
                if (gu < 0.02f || gv < 0.02f) base *= 0.55f;   // 板缝
                put(0, 1, px, py, base, base * 0.99f, base * 0.94f);
            }
            // tile3 荧光灯板：亮白 + 细格栅
            {
                float gu = std::fminf(u, 1.0f - u), gv = std::fminf(v, 1.0f - v);
                float base = 250.0f;
                float grid = (std::fmodf(u * 4.0f, 1.0f) < 0.06f || std::fmodf(v * 4.0f, 1.0f) < 0.06f) ? 0.82f : 1.0f;
                float edge = (gu < 0.04f || gv < 0.04f) ? 0.6f : 1.0f;
                base *= grid * edge;
                put(1, 1, px, py, base, base * 0.99f, base * 0.92f);
            }
        }
    }
    return img;
}

}  // namespace texgen
