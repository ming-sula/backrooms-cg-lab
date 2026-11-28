// main.cpp —— 计算机图形图像处理上机：第一人称低恐"后室"场景
// 约束落实：C++/OpenGL(GLFW+GLAD+GLM)、无引擎无模型库；着色器为独立 .vert/.frag 运行时加载；
//           几何与纹理全部代码生成；随机布局(坡/平地/>=6走廊/多转角/>=1分支/连通)；WASD+碰撞；
//           线性雾；>=2 距离衰减点光源(与荧光灯对应)；标题栏 FPS+相机坐标；右上角俯视小地图。
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
#include <cstring>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>
#include <random>
#include <algorithm>
#ifdef _WIN32
#include <direct.h>
#endif

#include "Shader.h"
#include "Camera.h"
#include "MazeGen.h"
#include "TextureGen.h"

// ---------------- 小工具 ----------------
static std::string exeDir;
static std::string shaderPath(const std::string& name) {
    return exeDir + "/shaders/" + name;
}

static void writeBMP(const std::string& path, int w, int h, const std::vector<unsigned char>& rgb) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    int rowPad = (4 - (w * 3) % 4) % 4;
    int dataSz = (w * 3 + rowPad) * h;
    unsigned char hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    int fsz = 54 + dataSz;
    memcpy(hdr + 2, &fsz, 4);
    int off = 54; memcpy(hdr + 10, &off, 4);
    int hs = 40; memcpy(hdr + 14, &hs, 4);
    memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
    short pl = 1; memcpy(hdr + 26, &pl, 2);
    short bpp = 24; memcpy(hdr + 28, &bpp, 2);
    memcpy(hdr + 34, &dataSz, 4);
    fwrite(hdr, 1, 54, f);
    std::vector<unsigned char> zero(rowPad, 0);
    for (int y = 0; y < h; ++y) {           // BMP 自底向上，glReadPixels 第 0 行即底行
        const unsigned char* row = &rgb[(y * w) * 3];
        for (int x = 0; x < w; ++x) {
            unsigned char px[3] = {row[x * 3 + 2], row[x * 3 + 1], row[x * 3 + 0]};
            fwrite(px, 1, 3, f);
        }
        if (rowPad) fwrite(zero.data(), 1, rowPad, f);
    }
    fclose(f);
    printf("[shot] saved %s\n", path.c_str());
}

// ---------------- 几何构建 ----------------
struct Vertex { float px, py, pz, nx, ny, nz, u, v, mat; };

static void quad(std::vector<Vertex>& out,
                 glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
                 glm::vec3 n, float mat, float us = 1.0f, float vs = 1.0f) {
    Vertex va{a.x, a.y, a.z, n.x, n.y, n.z, 0, 0, mat};
    Vertex vb{b.x, b.y, b.z, n.x, n.y, n.z, us, 0, mat};
    Vertex vc{c.x, c.y, c.z, n.x, n.y, n.z, us, vs, mat};
    Vertex vd{d.x, d.y, d.z, n.x, n.y, n.z, 0, vs, mat};
    out.push_back(va); out.push_back(vb); out.push_back(vc);
    out.push_back(va); out.push_back(vc); out.push_back(vd);
}

static glm::vec3 normalOf(glm::vec3 a, glm::vec3 b, glm::vec3 c) {
    return glm::normalize(glm::cross(b - a, c - a));
}

static void buildScene(const Maze& mz, std::vector<Vertex>& verts) {
    const float C = mz.CELL, WH = mz.WALL_H;
    for (int cz = 0; cz < mz.H; ++cz) for (int cx = 0; cx < mz.W; ++cx) {
        float x0 = cx * C, x1 = (cx + 1) * C, z0 = cz * C, z1 = (cz + 1) * C;
        float h00 = mz.nodeH[cz][cx], h10 = mz.nodeH[cz][cx + 1];
        float h01 = mz.nodeH[cz + 1][cx], h11 = mz.nodeH[cz + 1][cx + 1];
        // 地板（mat=1）
        {
            glm::vec3 a(x0, h00, z0), b(x1, h10, z0), c(x1, h11, z1), d(x0, h01, z1);
            quad(verts, a, b, c, d, normalOf(a, c, b), 1.0f);
        }
        // 天花板（mat=2）
        {
            glm::vec3 a(x0, h00 + WH, z0), b(x1, h10 + WH, z0), c(x1, h11 + WH, z1), d(x0, h01 + WH, z1);
            quad(verts, a, d, c, b, normalOf(a, c, d), 2.0f);
        }
        // 荧光灯板（mat=3，略低于天花板避免共面）
        bool isLight = std::find(mz.lightCells.begin(), mz.lightCells.end(), mz.idx(cx, cz)) != mz.lightCells.end();
        if (isLight) {
            float e = 0.7f, y = std::min(std::min(h00, h10), std::min(h01, h11)) + WH - 0.06f;
            glm::vec3 a(x0 + e, y, z0 + e), b(x1 - e, y, z0 + e), c(x1 - e, y, z1 - e), d(x0 + e, y, z1 - e);
            quad(verts, a, d, c, b, glm::vec3(0, -1, 0), 3.0f);
        }
    }
    // 墙（mat=0）：水平墙 hwall[j][i] 沿 x 方向
    for (int j = 0; j <= mz.H; ++j) for (int i = 0; i < mz.W; ++i) {
        if (!mz.hwall[j][i]) continue;
        float x0 = i * C, x1 = (i + 1) * C, z = j * C;
        float ha = mz.nodeH[j][i], hb = mz.nodeH[j][i + 1];
        glm::vec3 a(x0, ha, z), b(x1, hb, z), c(x1, hb + WH, z), d(x0, ha + WH, z);
        quad(verts, a, b, c, d, glm::vec3(0, 0, 1), 0.0f);
    }
    // 竖直墙 vwall[j][i] 沿 z 方向
    for (int j = 0; j < mz.H; ++j) for (int i = 0; i <= mz.W; ++i) {
        if (!mz.vwall[j][i]) continue;
        float x = i * C, z0 = j * C, z1 = (j + 1) * C;
        float ha = mz.nodeH[j][i], hb = mz.nodeH[j + 1][i];
        glm::vec3 a(x, ha, z0), b(x, ha, z1), c(x, hb + WH, z1), d(x, ha + WH, z0);
        quad(verts, a, b, c, d, glm::vec3(1, 0, 0), 0.0f);
    }
}

// ---------------- 小地图几何 ----------------
static void buildMap(const Maze& mz, std::vector<float>& wallQuads, std::vector<float>& lightQuads) {
    const float C = mz.CELL, t = 0.18f;
    auto rect = [](std::vector<float>& v, float x0, float z0, float x1, float z1) {
        float q[12] = {x0, z0, x1, z0, x1, z1, x0, z0, x1, z1, x0, z1};
        for (float f : q) v.push_back(f);
    };
    for (int j = 0; j <= mz.H; ++j) for (int i = 0; i < mz.W; ++i)
        if (mz.hwall[j][i]) rect(wallQuads, i * C, j * C - t, (i + 1) * C, j * C + t);
    for (int j = 0; j < mz.H; ++j) for (int i = 0; i <= mz.W; ++i)
        if (mz.vwall[j][i]) rect(wallQuads, i * C - t, j * C, i * C + t, (j + 1) * C);
    for (int lc : mz.lightCells) {
        float x = mz.centerX(lc), z = mz.centerZ(lc), r = 0.55f;
        rect(lightQuads, x - r, z - r, x + r, z + r);
    }
}

// ---------------- 主程序 ----------------
static Camera* g_cam = nullptr;
static void mouseCb(GLFWwindow*, double dx, double dy) {
    if (g_cam) g_cam->addMouse((float)dx, (float)dy);
}

int main(int argc, char** argv) {
    {   // exe 目录
        std::string a0 = argv[0];
        size_t p = a0.find_last_of("/\\");
        exeDir = (p == std::string::npos) ? "." : a0.substr(0, (int)p);
    }
    bool tour = false;
    uint32_t seed = (uint32_t)time(nullptr);
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--tour")) tour = true;
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = (uint32_t)atoi(argv[++i]);
    }

    Maze mz;
    if (!mz.generate(seed)) { printf("maze gen failed\n"); return 1; }
    printf("[maze] seed=%u corridors=%d turns=%d branches=%d lights=%d\n",
           seed, mz.corridors, mz.turns, mz.branches, (int)mz.lightCells.size());

    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(1280, 720, "Backrooms", nullptr, nullptr);
    if (!win) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return 1;
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    // 离屏 FBO：巡场模式隐藏窗口也能稳定渲染/截图
    const int RW = 1280, RH = 720;
    GLuint fbo, fboTex, fboDep;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenTextures(1, &fboTex);
    glBindTexture(GL_TEXTURE_2D, fboTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, RW, RH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
    glGenRenderbuffers(1, &fboDep);
    glBindRenderbuffer(GL_RENDERBUFFER, fboDep);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, RW, RH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fboDep);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 着色器（独立文件，运行时读取编译）
    Shader scene, mapSh;
    if (!scene.load(shaderPath("scene.vert"), shaderPath("scene.frag"))) return 1;
    if (!mapSh.load(shaderPath("map.vert"), shaderPath("map.frag"))) return 1;

    // 程序化纹理图集
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    std::vector<unsigned char> atlas = texgen::buildAtlas();
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 512, 512, 0, GL_RGBA, GL_UNSIGNED_BYTE, atlas.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 场景 VBO
    std::vector<Vertex> verts;
    buildScene(mz, verts);
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * 4));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(6 * 4));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(8 * 4));
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
    GLsizei sceneCount = (GLsizei)verts.size();

    // 小地图 VBO
    std::vector<float> wallQ, lightQ;
    buildMap(mz, wallQ, lightQ);
    GLuint mapVao, mapWallVbo, mapLightVbo, mapPlayerVbo, mapBgVbo;
    glGenVertexArrays(1, &mapVao);
    glBindVertexArray(mapVao);
    glGenBuffers(1, &mapWallVbo);
    glBindBuffer(GL_ARRAY_BUFFER, mapWallVbo);
    glBufferData(GL_ARRAY_BUFFER, wallQ.size() * 4, wallQ.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
    glEnableVertexAttribArray(0);
    glGenBuffers(1, &mapLightVbo);
    glBindBuffer(GL_ARRAY_BUFFER, mapLightVbo);
    glBufferData(GL_ARRAY_BUFFER, lightQ.size() * 4, lightQ.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &mapPlayerVbo);
    glBindBuffer(GL_ARRAY_BUFFER, mapPlayerVbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * 2 * 4, nullptr, GL_DYNAMIC_DRAW);
    glGenBuffers(1, &mapBgVbo);
    glBindBuffer(GL_ARRAY_BUFFER, mapBgVbo);
    float bg[12] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    glBufferData(GL_ARRAY_BUFFER, sizeof(bg), bg, GL_STATIC_DRAW);
    GLsizei wallCount = (GLsizei)(wallQ.size() / 2), lightCount = (GLsizei)(lightQ.size() / 2);

    // 光源（与荧光灯位置对应）
    const int MAXL = 5;
    glm::vec3 lpos[MAXL];
    float lint[MAXL] = {0};
    glm::vec3 lcol[MAXL];
    for (int i = 0; i < MAXL; ++i) lcol[i] = glm::vec3(1.0f, 0.95f, 0.82f);
    for (size_t i = 0; i < mz.lightCells.size() && i < (size_t)MAXL; ++i) {
        int c = mz.lightCells[i];
        lpos[i] = glm::vec3(mz.centerX(c), mz.heightAt(mz.centerX(c), mz.centerZ(c)) + mz.WALL_H - 0.35f, mz.centerZ(c));
        lint[i] = 2.8f;
    }
    if (mz.lightCells.size() > 2) lint[2] = 0.0f;   // 一处"坏灯"黑暗区（低恐氛围）

    // 相机与巡场
    Camera cam;
    float sx = mz.centerX(mz.start), sz = mz.centerZ(mz.start);
    cam.pos = glm::vec3(sx, mz.heightAt(sx, sz) + cam.eyeHeight, sz);
    std::vector<std::pair<glm::vec3, bool>> waypoints;   // (位置, 是否截图)
    if (tour) {
        std::vector<int> dist;
        mz.bfs(mz.start, dist);
        int far = mz.start, dead = mz.start, br = mz.start, hi = mz.start, lo = mz.start;
        for (int c = 0; c < mz.W * mz.H; ++c) {
            if (dist[c] < 0) continue;
            if (dist[c] > dist[far]) far = c;
            if (mz.openings(c % mz.W, c / mz.W) == 1 && dist[c] > dist[dead]) dead = c;
            if (mz.openings(c % mz.W, c / mz.W) >= 3 && dist[c] > dist[br]) br = c;
            if (mz.cellH[c] > mz.cellH[hi]) hi = c;
            if (mz.cellH[c] < mz.cellH[lo]) lo = c;
        }
        std::vector<int> chain;
        int cur = mz.start;
        for (int t : {far, br, hi, lo, mz.lightCells.back(), dead}) {
            std::vector<int> p = mz.path(cur, t);
            for (size_t k = 0; k < p.size(); ++k) {
                int c = p[k];
                if (chain.empty() || chain.back() != c) {
                    chain.push_back(c);
                    waypoints.push_back({glm::vec3(mz.centerX(c), 0, mz.centerZ(c)), k + 1 == p.size()});
                }
            }
            cur = t;
        }
        printf("[tour] waypoints=%d\n", (int)waypoints.size());
        if (waypoints.size() > 1) {   // 起点即面向第一个目标，避免面壁
            glm::vec3 d = waypoints[1].first - cam.pos;
            cam.yaw = std::atan2(d.x, -d.z);
        }
    }
    size_t wpIdx = 0;
    int shotIdx = 0;
    bool wantShot = tour;   // 巡场：起点先拍一张
    g_cam = &cam;
    if (!tour) {
        glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        glfwSetCursorPosCallback(win, mouseCb);
    } else {
        glfwHideWindow(win);   // 巡场不打扰桌面
    }
    bool f1Prev = false;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    double last = glfwGetTime(), fpsTimer = 0; int frames = 0; float fps = 0;
    double tourPause = 0.0;
    while (!glfwWindowShouldClose(win)) {
        double now = glfwGetTime();
        float dt = (float)std::min(now - last, 0.05);
        last = now;

        // ---- 输入 / 巡场移动 ----
        float speed = tour ? 9.0f
                           : (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) ? cam.runSpeed : cam.walkSpeed);
        glm::vec3 move(0);
        if (!tour) {
            if (glfwGetKey(win, GLFW_KEY_W)) move += cam.flatForward();
            if (glfwGetKey(win, GLFW_KEY_S)) move -= cam.flatForward();
            if (glfwGetKey(win, GLFW_KEY_D)) move += cam.flatRight();
            if (glfwGetKey(win, GLFW_KEY_A)) move -= cam.flatRight();
            if (glm::length(move) > 0) move = glm::normalize(move) * speed * dt;
            bool f1 = glfwGetKey(win, GLFW_KEY_F1) == GLFW_PRESS;
            if (f1 && !f1Prev) wantShot = true;
            f1Prev = f1;
            if (glfwGetKey(win, GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(win, 1);
        } else {
            if (tourPause > 0) {
                tourPause -= dt;
            } else if (wpIdx < waypoints.size()) {
                glm::vec3 tgt = waypoints[wpIdx].first;
                tgt.y = mz.heightAt(tgt.x, tgt.z) + cam.eyeHeight;
                glm::vec3 d = tgt - cam.pos; d.y = 0;
                float dl = glm::length(d);
                if (dl < 0.45f) {
                    if (waypoints[wpIdx].second) {
                        // 截图点：转向路径前进方向，避免面壁构图
                        if (wpIdx + 1 < waypoints.size()) {
                            glm::vec3 dd = waypoints[wpIdx + 1].first - waypoints[wpIdx].first;
                            dd.y = 0.0f;
                            if (glm::length(dd) > 1e-3f) cam.yaw = std::atan2(dd.x, -dd.z);
                        }
                        cam.pitch = -0.04f;
                        wantShot = true;
                        tourPause = 0.5;
                    }
                    ++wpIdx;
                } else {
                    move = d / dl * std::min(speed * 0.8f * dt, dl);
                    cam.yaw = std::atan2(d.x, -d.z);
                    cam.pitch = -0.06f;
                }
            } else if (tourPause <= 0 && shotIdx > 0) {
                break;  // 巡场结束
            }
        }
        // 碰撞：分轴尝试
        float r = 0.35f;
        float nx = cam.pos.x + move.x, nz = cam.pos.z + move.z;
        if (!mz.blocked(nx, cam.pos.z, r)) cam.pos.x = nx;
        if (!mz.blocked(cam.pos.x, nz, r)) cam.pos.z = nz;
        float ground = mz.heightAt(cam.pos.x, cam.pos.z);
        cam.pos.y = ground + cam.eyeHeight + 0.012f * std::sin((float)now * 0.7f);  // 极轻微"嗡鸣"浮动

        // ---- 渲染（恒定 1280x720 离屏 FBO；交互模式再 blit 到窗口）----
        int ww = 0, wh = 0;
        glfwGetFramebufferSize(win, &ww, &wh);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, RW, RH);
        glClearColor(0.05f, 0.05f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 灯光闪烁（平滑噪声 + 偶发渐暗，非突然全屏强闪）
        float flick = 1.0f;
        {
            float n = 0.5f + 0.5f * std::sin((float)now * 13.0f) * std::sin((float)now * 7.3f + 1.7f);
            flick = 0.82f + 0.18f * n;
            float dip = std::sin((float)now * 0.37f);
            if (dip > 0.985f) flick *= 0.55f;
        }
        float ints[MAXL];
        for (int i = 0; i < MAXL; ++i) ints[i] = (i == 1) ? lint[i] * flick : lint[i];
        float fogFar = 26.0f * (1.0f + 0.08f * std::sin((float)now * 0.21f));  // 雾"呼吸"

        glm::mat4 proj = glm::perspective(glm::radians(75.0f), (float)RW / RH, 0.1f, 120.0f);
        glm::mat4 mvp = proj * cam.view();
        scene.use();
        scene.setMat4("uMVP", &mvp[0][0]);
        scene.setVec3("uCam", cam.pos.x, cam.pos.y, cam.pos.z);
        float lp[MAXL * 3], lc[MAXL * 3];
        for (int i = 0; i < MAXL; ++i) {
            lp[i * 3] = lpos[i].x; lp[i * 3 + 1] = lpos[i].y; lp[i * 3 + 2] = lpos[i].z;
            lc[i * 3] = lcol[i].x; lc[i * 3 + 1] = lcol[i].y; lc[i * 3 + 2] = lcol[i].z;
        }
        scene.setVec3Arr("uLightPos", MAXL, lp);
        scene.setVec3Arr("uLightCol", MAXL, lc);
        scene.setFloatArr("uLightInt", MAXL, ints);
        scene.setVec3("uFogColor", 0.10f, 0.09f, 0.06f);
        scene.setFloat("uFogNear", 6.0f);
        scene.setFloat("uFogFar", fogFar);
        scene.setInt("uTex", 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, sceneCount);

        // ---- 小地图 ----
        glDisable(GL_DEPTH_TEST);
        mapSh.use();
        mapSh.setVec2("uMin", 0.0f, 0.0f);
        mapSh.setVec2("uMax", mz.W * mz.CELL, mz.H * mz.CELL);
        mapSh.setVec2("uOrigin", 0.60f, 0.60f);
        mapSh.setVec2("uSize", 0.37f, 0.37f);
        glBindVertexArray(mapVao);
        glBindBuffer(GL_ARRAY_BUFFER, mapBgVbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        mapSh.setVec4("uColor", 0.02f, 0.02f, 0.02f, 0.55f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindBuffer(GL_ARRAY_BUFFER, mapWallVbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        mapSh.setVec4("uColor", 0.80f, 0.75f, 0.55f, 0.90f);
        glDrawArrays(GL_TRIANGLES, 0, wallCount);
        glBindBuffer(GL_ARRAY_BUFFER, mapLightVbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        mapSh.setVec4("uColor", 1.0f, 0.93f, 0.55f, 0.95f);
        glDrawArrays(GL_TRIANGLES, 0, lightCount);
        // 玩家箭头
        {
            glm::vec2 f(std::sin(cam.yaw), -std::cos(cam.yaw));
            glm::vec2 rt(f.y, -f.x);
            glm::vec2 p(cam.pos.x, cam.pos.z);
            float tri[6] = {
                p.x + f.x * 1.5f, p.y + f.y * 1.5f,
                p.x - f.x * 0.7f + rt.x * 0.8f, p.y - f.y * 0.7f + rt.y * 0.8f,
                p.x - f.x * 0.7f - rt.x * 0.8f, p.y - f.y * 0.7f - rt.y * 0.8f};
            glBindBuffer(GL_ARRAY_BUFFER, mapPlayerVbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
            mapSh.setVec4("uColor", 0.3f, 0.9f, 1.0f, 1.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glEnable(GL_DEPTH_TEST);

        // ---- 截图 ----
        if (wantShot) {
            wantShot = false;
            std::vector<unsigned char> buf(ww * wh * 3);
            glReadPixels(0, 0, ww, wh, GL_RGB, GL_UNSIGNED_BYTE, buf.data());
            char name[128];
            snprintf(name, sizeof(name), "%s/screenshots/shot_%02d.bmp", exeDir.c_str(), shotIdx);
#ifdef _WIN32
            _mkdir((exeDir + "/screenshots").c_str());
#endif
            writeBMP(name, ww, wh, buf);
            ++shotIdx;
        }

        if (!tour && ww >= 2 && wh >= 2) {   // 交互模式：FBO 结果 blit 到窗口
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glBlitFramebuffer(0, 0, RW, RH, 0, 0, ww, wh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glfwSwapBuffers(win);
        } else {
            glfwSwapBuffers(win);
        }
        glfwPollEvents();

        // ---- 标题栏 FPS + 坐标 ----
        frames++;
        fpsTimer += dt;
        if (fpsTimer >= 0.5) {
            fps = frames / (float)fpsTimer;
            frames = 0; fpsTimer = 0;
            char t[160];
            snprintf(t, sizeof(t), "Backrooms LowHorror | FPS %.0f | cam (%.1f, %.1f, %.1f)",
                     fps, (double)cam.pos.x, (double)cam.pos.y, (double)cam.pos.z);
            glfwSetWindowTitle(win, t);
        }
    }
    int closedFlag = glfwWindowShouldClose(win) ? 1 : 0;
    glfwTerminate();
    printf("[done] shots=%d closed=%d wp=%u/%u\n", shotIdx,
           closedFlag, (unsigned)wpIdx, (unsigned)waypoints.size());
    return 0;
}
