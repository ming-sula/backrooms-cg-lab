// MazeGen.h —— 随机后室布局生成：网格迷宫 + 高度场(坡道/平地) + 荧光灯位 + 碰撞查询
// 满足上机约束 3.2：每次启动随机、有坡有平地、>=6 走廊、多转角、>=1 分支、连通可走通
#pragma once
#include <vector>
#include <random>
#include <queue>
#include <cmath>
#include <algorithm>

struct Maze {
    int W = 13, H = 13;
    float CELL = 4.0f, WALL_H = 3.0f;
    std::vector<std::vector<bool>> hwall;  // hwall[j][i]: z=j*CELL 处、跨 x 方向第 i 格的墙, j:0..H
    std::vector<std::vector<bool>> vwall;  // vwall[j][i]: x=i*CELL 处、跨 z 方向第 j 格的墙, i:0..W
    std::vector<float> cellH;              // 每格地面高度
    std::vector<std::vector<float>> nodeH; // (H+1)x(W+1) 角点高度
    std::vector<int> lightCells;           // 荧光灯(点光源)所在格
    int start = 0;
    int corridors = 0, turns = 0, branches = 0;

    int idx(int cx, int cz) const { return cz * W + cx; }
    bool inside(int cx, int cz) const { return cx >= 0 && cz >= 0 && cx < W && cz < H; }

    // 四个方向的墙查询: 0=-x, 1=+x, 2=-z, 3=+z
    bool wallAt(int cx, int cz, int dir) const {
        switch (dir) {
            case 0: return vwall[cz][cx];
            case 1: return vwall[cz][cx + 1];
            case 2: return hwall[cz][cx];
            default: return hwall[cz + 1][cx];
        }
    }
    int openings(int cx, int cz) const {
        int n = 0;
        for (int d = 0; d < 4; ++d) if (!wallAt(cx, cz, d)) ++n;
        return n;
    }

    bool generate(uint32_t seed) {
        for (int attempt = 0; attempt < 60; ++attempt) {
            if (tryGenerate(seed + attempt * 7919u)) return true;
        }
        return tryGenerate(seed);  // 兜底
    }

    bool tryGenerate(uint32_t seed) {
        std::mt19937 rng(seed);
        hwall.assign(H + 1, std::vector<bool>(W, true));
        vwall.assign(H, std::vector<bool>(W + 1, true));
        // 递归回溯挖迷宫（保证连通）
        std::vector<bool> vis(W * H, false);
        std::vector<int> stack{idx(W / 2, H / 2)};
        vis[stack[0]] = true;
        const int dx[4] = {-1, 1, 0, 0}, dz[4] = {0, 0, -1, 1};
        while (!stack.empty()) {
            int cur = stack.back();
            int cx = cur % W, cz = cur / W;
            std::vector<int> cands;
            for (int d = 0; d < 4; ++d) {
                int nx = cx + dx[d], nz = cz + dz[d];
                if (inside(nx, nz) && !vis[idx(nx, nz)]) cands.push_back(d);
            }
            if (cands.empty()) { stack.pop_back(); continue; }
            int d = cands[rng() % cands.size()];
            int nx = cx + dx[d], nz = cz + dz[d];
            if (d == 0) vwall[cz][cx] = false;
            else if (d == 1) vwall[cz][cx + 1] = false;
            else if (d == 2) hwall[cz][cx] = false;
            else hwall[cz + 1][cx] = false;
            vis[idx(nx, nz)] = true;
            stack.push_back(idx(nx, nz));
        }
        // 统计：走廊(直道段)/转角/分支
        corridors = turns = branches = 0;
        std::vector<std::vector<bool>> seen(H, std::vector<bool>(W, false));
        for (int cz = 0; cz < H; ++cz) for (int cx = 0; cx < W; ++cx) {
            int op = openings(cx, cz);
            if (op >= 3) ++branches;
            if (op == 2) {
                bool o[4] = {!wallAt(cx, cz, 0), !wallAt(cx, cz, 1), !wallAt(cx, cz, 2), !wallAt(cx, cz, 3)};
                bool straight = (o[0] && o[1]) || (o[2] && o[3]);
                if (!straight) ++turns;
            }
        }
        // 直道段计数：沿水平/竖直方向的最大直行链
        for (int cz = 0; cz < H; ++cz) {
            int run = 0;
            for (int cx = 0; cx < W; ++cx) {
                bool horizOpen = !wallAt(cx, cz, 0) && !wallAt(cx, cz, 1) && wallAt(cx, cz, 2) && wallAt(cx, cz, 3);
                run = horizOpen ? run + 1 : 0;
                if (run == 3) ++corridors;  // 长度>=3 的直走廊记一条
            }
        }
        for (int cx = 0; cx < W; ++cx) {
            int run = 0;
            for (int cz = 0; cz < H; ++cz) {
                bool vertOpen = !wallAt(cx, cz, 2) && !wallAt(cx, cz, 3) && wallAt(cx, cz, 0) && wallAt(cx, cz, 1);
                run = vertOpen ? run + 1 : 0;
                if (run == 3) ++corridors;
            }
        }
        if (corridors < 6 || turns < 4 || branches < 1) return false;

        // 高度场：起点区平地 + 一条上坡随机游走 + 一条下坡随机游走
        cellH.assign(W * H, 0.0f);
        start = idx(W / 2, H / 2);
        auto walk = [&](int from, int len, float step) {
            int cur = from, prev = -1;
            float h = cellH[cur];
            for (int s = 0; s < len; ++s) {
                int cx = cur % W, cz = cur / W;
                std::vector<int> ds;
                for (int d = 0; d < 4; ++d) {
                    int nx = cx + dx[d], nz = cz + dz[d];
                    if (!wallAt(cx, cz, d) && inside(nx, nz) && idx(nx, nz) != prev) ds.push_back(d);
                }
                if (ds.empty()) break;
                int d = ds[rng() % ds.size()];
                prev = cur;
                cur = idx(cx + dx[d], cz + dz[d]);
                h += step;
                h = std::max(-2.6f, std::min(2.6f, h));
                cellH[cur] = h;
            }
            return cur;
        };
        walk(start, 8, +0.55f);   // 上坡
        walk(start, 8, -0.55f);   // 下坡
        // 相邻格高差约束（保证坡道可走）
        for (int it = 0; it < 4; ++it)
            for (int cz = 0; cz < H; ++cz) for (int cx = 0; cx < W; ++cx)
                for (int d = 0; d < 4; ++d) {
                    int nx = cx + dx[d], nz = cz + dz[d];
                    if (wallAt(cx, cz, d) || !inside(nx, nz)) continue;
                    float diff = cellH[idx(nx, nz)] - cellH[idx(cx, cz)];
                    if (diff > 0.8f) cellH[idx(nx, nz)] = cellH[idx(cx, cz)] + 0.8f;
                    if (diff < -0.8f) cellH[idx(nx, nz)] = cellH[idx(cx, cz)] - 0.8f;
                }
        // 角点高度 = 邻格平均
        nodeH.assign(H + 1, std::vector<float>(W + 1, 0.0f));
        for (int j = 0; j <= H; ++j) for (int i = 0; i <= W; ++i) {
            float s = 0; int n = 0;
            for (int cz = j - 1; cz <= j; ++cz) for (int cx = i - 1; cx <= i; ++cx)
                if (inside(cx, cz)) { s += cellH[idx(cx, cz)]; ++n; }
            nodeH[j][i] = s / std::max(1, n);
        }
        // 荧光灯位：起点 + 分散随机格
        lightCells.clear();
        lightCells.push_back(start);
        std::vector<int> dist;
        bfs(start, dist);
        std::vector<int> order(W * H);
        for (int i = 0; i < W * H; ++i) order[i] = i;
        std::shuffle(order.begin(), order.end(), rng);
        for (int c : order) {
            if ((int)lightCells.size() >= 5) break;
            bool ok = dist[c] >= 4;
            for (int lc : lightCells) if (std::abs(lc % W - c % W) + std::abs(lc / W - c / W) < 4) ok = false;
            if (ok) lightCells.push_back(c);
        }
        return true;
    }

    void bfs(int from, std::vector<int>& dist) const {
        dist.assign(W * H, -1);
        std::queue<int> q;
        q.push(from);
        dist[from] = 0;
        const int dx[4] = {-1, 1, 0, 0}, dz[4] = {0, 0, -1, 1};
        while (!q.empty()) {
            int cur = q.front(); q.pop();
            int cx = cur % W, cz = cur / W;
            for (int d = 0; d < 4; ++d) {
                int nx = cx + dx[d], nz = cz + dz[d];
                if (wallAt(cx, cz, d) || !inside(nx, nz)) continue;
                if (dist[idx(nx, nz)] < 0) { dist[idx(nx, nz)] = dist[cur] + 1; q.push(idx(nx, nz)); }
            }
        }
    }

    std::vector<int> path(int from, int to) const {
        std::vector<int> dist, par(W * H, -1);
        bfs(from, dist);
        std::vector<int> p;
        if (dist[to] < 0) return p;
        for (int c = to; c != -1; c = par[c]) p.push_back(c);
        // 重建父链：再跑一次带 par 的 bfs
        std::queue<int> q;
        q.push(from);
        std::vector<int> d2(W * H, -1);
        d2[from] = 0; par[from] = -1;
        const int dx[4] = {-1, 1, 0, 0}, dz[4] = {0, 0, -1, 1};
        while (!q.empty()) {
            int cur = q.front(); q.pop();
            int cx = cur % W, cz = cur / W;
            for (int d = 0; d < 4; ++d) {
                int nx = cx + dx[d], nz = cz + dz[d];
                if (wallAt(cx, cz, d) || !inside(nx, nz)) continue;
                if (d2[idx(nx, nz)] < 0) { d2[idx(nx, nz)] = d2[cur] + 1; par[idx(nx, nz)] = cur; q.push(idx(nx, nz)); }
            }
        }
        p.clear();
        for (int c = to; c != -1; c = par[c]) p.push_back(c);
        std::reverse(p.begin(), p.end());
        return p;
    }

    float heightAt(float x, float z) const {
        float fx = x / CELL, fz = z / CELL;
        int cx = (int)std::floor(fx), cz = (int)std::floor(fz);
        cx = std::max(0, std::min(W - 1, cx));
        cz = std::max(0, std::min(H - 1, cz));
        float tx = fx - cx, tz = fz - cz;
        float h00 = nodeH[cz][cx], h10 = nodeH[cz][cx + 1], h01 = nodeH[cz + 1][cx], h11 = nodeH[cz + 1][cx + 1];
        float a = h00 + (h10 - h00) * tx;
        float b = h01 + (h11 - h01) * tx;
        return a + (b - a) * tz;
    }

    // 圆半径 r 的碰撞：检查贴近的墙边
    bool blocked(float x, float z, float r) const {
        if (x < r || z < r || x > W * CELL - r || z > H * CELL - r) return true;
        int cx = (int)(x / CELL), cz = (int)(z / CELL);
        float lx = x - cx * CELL, lz = z - cz * CELL;
        if (lx < r && vwall[cz][cx]) return true;
        if (lx > CELL - r && vwall[cz][cx + 1]) return true;
        if (lz < r && hwall[cz][cx]) return true;
        if (lz > CELL - r && hwall[cz + 1][cx]) return true;
        return false;
    }

    float centerX(int c) const { return (c % W + 0.5f) * CELL; }
    float centerZ(int c) const { return (c / W + 0.5f) * CELL; }
};
