#pragma once

#include <glad/gl.h>

class PrimitiveMesh
{
public:
    PrimitiveMesh() = default;
    ~PrimitiveMesh() = default;

    PrimitiveMesh(const PrimitiveMesh&) = delete;
    PrimitiveMesh& operator=(const PrimitiveMesh&) = delete;

    bool initialize();
    void shutdown();

    GLuint vao() const { return VAO; }

private:
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;
};
