#include "ShaderUtils.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace ShaderUtils
{
    namespace
    {
        // Compile one shader and report any compilation errors.
        GLuint compileShader(GLenum type, const char* source)
        {
            const GLuint shader = glCreateShader(type);
            if (shader == 0)
            {
                std::cerr << "Could not create OpenGL shader.\\n";
                return 0;
            }

            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);

            GLint success = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

            if (success != GL_TRUE)
            {
                char infoLog[1024] = {};
                glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
                std::cerr << "Shader compilation failed:\n" << infoLog << '\n';
                glDeleteShader(shader);
                return 0;
            }

            return shader;
        }
    }

    std::string readShaderFile(const std::string& path)
    {
        std::ifstream file(path);

        if (!file.is_open())
            throw std::runtime_error("Could not open shader: " + path);

        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    GLuint createShaderProgram(
        const char* vertexSource,
        const char* fragmentSource)
    {
        const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
        const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);

        if (vertexShader == 0 || fragmentShader == 0)
        {
            if (vertexShader != 0)
                glDeleteShader(vertexShader);

            if (fragmentShader != 0)
                glDeleteShader(fragmentShader);

            return 0;
        }

        GLuint program = glCreateProgram();
        if (program == 0)
        {
            std::cerr << "Could not create OpenGL shader program.\\n";
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);
            return 0;
        }

        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glLinkProgram(program);

        GLint success = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &success);

        if (success != GL_TRUE)
        {
            char infoLog[1024] = {};
            glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);
            std::cerr << "Shader linking failed:\n" << infoLog << '\n';
            glDeleteProgram(program);
            program = 0;
        }

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        return program;
    }
}
