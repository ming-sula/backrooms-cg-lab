// Camera.h —— 第一人称相机：WASD 平移 + 鼠标视角
#pragma once
#include <glm/glm.hpp>
#include <cmath>

struct Camera {
    glm::vec3 pos{0.0f, 1.6f, 0.0f};   // pos.y 由调用方设为 地面高+眼高
    float yaw = 0.0f;                  // 绕 Y 轴，弧度
    float pitch = 0.0f;
    float eyeHeight = 1.6f;
    float walkSpeed = 3.2f;
    float runSpeed = 5.4f;

    glm::vec3 forward() const {
        return glm::normalize(glm::vec3(std::cos(pitch) * std::sin(yaw),
                                        std::sin(pitch),
                                        -std::cos(pitch) * std::cos(yaw)));
    }
    glm::vec3 right() const {
        return glm::normalize(glm::cross(forward(), glm::vec3(0.0f, 1.0f, 0.0f)));
    }
    // 水平移动方向（忽略 pitch，避免低头时下沉）
    glm::vec3 flatForward() const { return glm::normalize(glm::vec3(std::sin(yaw), 0.0f, -std::cos(yaw))); }
    glm::vec3 flatRight() const { return glm::normalize(glm::cross(flatForward(), glm::vec3(0.0f, 1.0f, 0.0f))); }

    glm::mat4 view() const {
        return glm::lookAt(pos, pos + forward(), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    void addMouse(float dx, float dy, float sens = 0.0026f) {
        yaw += dx * sens;
        pitch -= dy * sens;
        const float lim = 1.45f;
        if (pitch > lim) pitch = lim;
        if (pitch < -lim) pitch = -lim;
    }
};
