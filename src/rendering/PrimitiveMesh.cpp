#include "PrimitiveMesh.h"

void PrimitiveMesh::shutdown()
{
    if (EBO != 0)
        glDeleteBuffers(1, &EBO);
    if (VBO != 0)
        glDeleteBuffers(1, &VBO);
    if (VAO != 0)
        glDeleteVertexArrays(1, &VAO);

    EBO = 0;
    VBO = 0;
    VAO = 0;
}

bool PrimitiveMesh::initialize()
{
    shutdown();

    // Vertex layout: position (3), normal (3), texture coordinates (2).
    const float vertices[] = {
        // FRONT FACE (+Z)
        -0.5f,-0.5f, 0.5f,  0,0,1,  0,0,
         0.5f,-0.5f, 0.5f,  0,0,1,  1,0,
         0.5f, 0.5f, 0.5f,  0,0,1,  1,1,
        -0.5f, 0.5f, 0.5f,  0,0,1,  0,1,

        // BACK FACE (-Z)
         0.5f,-0.5f,-0.5f,  0,0,-1,  0,0,
        -0.5f,-0.5f,-0.5f,  0,0,-1,  1,0,
        -0.5f, 0.5f,-0.5f,  0,0,-1,  1,1,
         0.5f, 0.5f,-0.5f,  0,0,-1,  0,1,

         // RIGHT FACE (+X)
          0.5f,-0.5f, 0.5f,  1,0,0,  0,0,
          0.5f,-0.5f,-0.5f,  1,0,0,  1,0,
          0.5f, 0.5f,-0.5f,  1,0,0,  1,1,
          0.5f, 0.5f, 0.5f,  1,0,0,  0,1,

          // LEFT FACE (-X)
          -0.5f,-0.5f,-0.5f, -1,0,0,  0,0,
          -0.5f,-0.5f, 0.5f, -1,0,0,  1,0,
          -0.5f, 0.5f, 0.5f, -1,0,0,  1,1,
          -0.5f, 0.5f,-0.5f, -1,0,0,  0,1,

          // TOP FACE (+Y)
          -0.5f, 0.5f, 0.5f,  0,1,0,  0,0,
           0.5f, 0.5f, 0.5f,  0,1,0,  1,0,
           0.5f, 0.5f,-0.5f,  0,1,0,  1,1,
          -0.5f, 0.5f,-0.5f,  0,1,0,  0,1,

          // BOTTOM FACE (-Y)
          -0.5f,-0.5f,-0.5f,  0,-1,0,  0,0,
           0.5f,-0.5f,-0.5f,  0,-1,0,  1,0,
           0.5f,-0.5f, 0.5f,  0,-1,0,  1,1,
          -0.5f,-0.5f, 0.5f,  0,-1,0,  0,1
    };

    const unsigned int indices[] = {
         0, 1, 2,  2, 3, 0,
         4, 5, 6,  6, 7, 4,
         8, 9,10, 10,11, 8,
        12,13,14, 14,15,12,
        16,17,18, 18,19,16,
        20,21,22, 22,23,20
    };

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    if (VAO == 0 || VBO == 0 || EBO == 0)
    {
        shutdown();
        return false;
    }

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    constexpr GLsizei stride = 8 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
        (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
        (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
    return true;
}
