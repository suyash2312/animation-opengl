#pragma once

#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>

namespace Renderer
{
    extern GLint normalMatrixLoc;
    extern std::vector<glm::mat4> shadowCubeModels;
    extern bool collectShadowCasters;

    void drawCube(
        GLuint VAO,
        GLint modelLoc,
        GLint colorLoc,
        const glm::vec3& position,
        const glm::vec3& scale,
        const glm::vec3& color,
        float rotationY = 0.0f);

    void drawTrafficLight(
        GLuint VAO, GLint modelLoc, GLint colorLoc, int signalState,
        const glm::vec3& basePosition, float rotationY);

    void drawPedestrian(
        GLuint VAO, GLint modelLoc, GLint colorLoc,
        const glm::vec3& groundPosition,
        const glm::vec3& clothingColor,
        float rotationY, float walkCycle);

    void drawPedestrianSignal(
        GLuint VAO, GLint modelLoc, GLint colorLoc,
        bool walk, const glm::vec3& basePosition);
}
