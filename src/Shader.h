// Shader.h —— 运行时从磁盘读取独立 .vert / .frag 文件并编译链接（满足上机约束2）
#pragma once
#include <glad/glad.h>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdio>

struct Shader {
    GLuint prog = 0;

    static bool readFile(const std::string& path, std::string& out) {
        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) return false;
        std::stringstream ss;
        ss << f.rdbuf();
        out = ss.str();
        return true;
    }

    bool load(const std::string& vertPath, const std::string& fragPath) {
        std::string vs, fs;
        if (!readFile(vertPath, vs) || !readFile(fragPath, fs)) {
            printf("[Shader] cannot read %s / %s\n", vertPath.c_str(), fragPath.c_str());
            return false;
        }
        auto compile = [](GLenum type, const std::string& src, const char* name) -> GLuint {
            GLuint sh = glCreateShader(type);
            const char* c = src.c_str();
            glShaderSource(sh, 1, &c, nullptr);
            glCompileShader(sh);
            GLint ok = 0;
            glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                char log[2048];
                glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
                printf("[Shader] compile failed (%s):\n%s\n", name, log);
                return 0;
            }
            return sh;
        };
        GLuint v = compile(GL_VERTEX_SHADER, vs, vertPath.c_str());
        GLuint f = compile(GL_FRAGMENT_SHADER, fs, fragPath.c_str());
        if (!v || !f) return false;
        prog = glCreateProgram();
        glAttachShader(prog, v);
        glAttachShader(prog, f);
        glLinkProgram(prog);
        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        glDeleteShader(v);
        glDeleteShader(f);
        if (!ok) {
            char log[2048];
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            printf("[Shader] link failed:\n%s\n", log);
            return false;
        }
        return true;
    }

    void use() const { glUseProgram(prog); }
    GLint loc(const char* n) const { return glGetUniformLocation(prog, n); }
    void setMat4(const char* n, const float* m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, m); }
    void setVec3(const char* n, float x, float y, float z) const { glUniform3f(loc(n), x, y, z); }
    void setVec2(const char* n, float x, float y) const { glUniform2f(loc(n), x, y); }
    void setVec4(const char* n, float x, float y, float z, float w) const { glUniform4f(loc(n), x, y, z, w); }
    void setFloat(const char* n, float v) const { glUniform1f(loc(n), v); }
    void setInt(const char* n, int v) const { glUniform1i(loc(n), v); }
    void setFloatArr(const char* n, int count, const float* v) const { glUniform1fv(loc(n), count, v); }
    void setVec3Arr(const char* n, int count, const float* v) const { glUniform3fv(loc(n), count, v); }
};
