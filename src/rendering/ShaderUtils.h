#pragma once

#include <string>

#include <glad/gl.h>

// Reusable shader file loading, compilation, and program linking utilities.
// These functions require a current OpenGL context and initialized GLAD.
namespace ShaderUtils
{
    std::string readShaderFile(const std::string& path);

    GLuint createShaderProgram(
        const char* vertexSource,
        const char* fragmentSource
    );
}
