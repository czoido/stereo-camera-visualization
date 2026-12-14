//
//  opengl_shader.hpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//  code from https://github.com/JoeyDeVries/LearnOpenGL

#pragma once

#include <filesystem>

class Shader
{
public:
    Shader(const std::filesystem::path& vertex, const std::filesystem::path& fragment);
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const;
    void setFloat(const char* name, float value) const;
    void setMat4f(const char* name, const float* matrix) const;

private:
    unsigned int program_;
};
