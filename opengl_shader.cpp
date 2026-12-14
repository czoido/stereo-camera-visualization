//
//  opengl_shader.cpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//

#include "opengl_shader.hpp"

#include <GL/glew.h>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
void AttachShader(GLuint program, GLenum type, const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("Cannot open shader " + path.string());

    std::ostringstream stream;
    stream << file.rdbuf();
    const auto source = stream.str();
    const char* data = source.c_str();
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &data, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char log[1024] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error("Cannot compile " + path.string() + ": " + log);
    }
    glAttachShader(program, shader);
    glDeleteShader(shader);  // The program retains the shader until it is deleted.
}
}

Shader::Shader(const std::filesystem::path& vertex, const std::filesystem::path& fragment)
    : program_(glCreateProgram())
{
    try {
        AttachShader(program_, GL_VERTEX_SHADER, vertex);
        AttachShader(program_, GL_FRAGMENT_SHADER, fragment);
        glLinkProgram(program_);

        GLint linked = GL_FALSE;
        glGetProgramiv(program_, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[1024] = {};
            glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
            throw std::runtime_error("Cannot link " + vertex.string() + " and " + fragment.string() + ": " + log);
        }
    } catch (...) {
        glDeleteProgram(program_);
        throw;
    }
}

Shader::~Shader()
{
    glDeleteProgram(program_);
}

void Shader::use() const
{
    glUseProgram(program_);
}

void Shader::setFloat(const char* name, float value) const
{
    glUniform1f(glGetUniformLocation(program_, name), value);
}

void Shader::setMat4f(const char* name, const float* matrix) const
{
    glUniformMatrix4fv(glGetUniformLocation(program_, name), 1, GL_FALSE, matrix);
}
