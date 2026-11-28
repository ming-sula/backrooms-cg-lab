// main_verify.cpp —— 环境验证：黑窗 + GLAD 加载 + GLM 验证（应输出 2 1 0 1）
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    float seconds = (argc > 1) ? (float)atof(argv[1]) : 2.0f;
    if (!glfwInit()) {
        printf("GLFW init failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(640, 480, "EnvTest", nullptr, nullptr);
    if (!win) {
        printf("window create failed\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(win);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        printf("glad load failed\n");
        return 1;
    }
    glViewport(0, 0, 640, 480);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);  // 黑窗

    // GLM 验证：平移 (1,-1,-3) 作用于 (1,2,3,1) → (2,1,0,1)
    glm::vec4 v(1.0f, 2.0f, 3.0f, 1.0f);
    glm::mat4 m = glm::mat4(1.0f);
    m = glm::translate(m, glm::vec3(1.0f, -1.0f, -3.0f));
    glm::vec4 r = m * v;
    printf("%g %g %g %g\n", (double)r.x, (double)r.y, (double)r.z, (double)r.w);
    printf("GL_VERSION=%s\n", (const char*)glGetString(GL_VERSION));

    double t0 = glfwGetTime();
    while (!glfwWindowShouldClose(win) && glfwGetTime() - t0 < seconds) {
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(win);
        glfwPollEvents();
    }
    glfwTerminate();
    return 0;
}
