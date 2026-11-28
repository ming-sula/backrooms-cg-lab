cmake_minimum_required(VERSION 3.16)
project(backrooms C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENVROOT ${CMAKE_CURRENT_SOURCE_DIR}/opengl_env)
set(GLMROOT ${ENVROOT}/glm_root/glm)
add_compile_options(/utf-8)

# ---- 环境验证目标（对应环境搭建文档第 13~19 步）----
add_executable(env_test src/main_verify.cpp src/glad.c)
target_include_directories(env_test PRIVATE ${ENVROOT}/include ${GLMROOT})
target_link_libraries(env_test PRIVATE ${ENVROOT}/libs/glfw3.lib opengl32.lib)

# ---- 上机主程序：低恐后室场景 ----
add_executable(backrooms_app
    src/main.cpp
    src/glad.c
)
target_include_directories(backrooms_app PRIVATE ${ENVROOT}/include ${GLMROOT} src)
target_link_libraries(backrooms_app PRIVATE ${ENVROOT}/libs/glfw3.lib opengl32.lib)
# 运行时从磁盘读取着色器：把 shaders 目录复制到可执行文件旁边
add_custom_command(TARGET backrooms_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:backrooms_app>/shaders)
