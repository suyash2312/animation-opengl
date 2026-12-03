#include "Renderer.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace Renderer
{
    GLint normalMatrixLoc = -1;
    std::vector<glm::mat4> shadowCubeModels;
    bool collectShadowCasters = true;

    // ------------------------------------------------------------
    // Draw a cube using the shared VAO and the supplied transforms
    // ------------------------------------------------------------

    void drawCube(
        GLuint VAO,
        GLint modelLoc,
        GLint colorLoc,
        const glm::vec3& position,
        const glm::vec3& scale,
        const glm::vec3& color,
        float rotationY)
    {
        glm::mat4 model(1.0f);

        model = glm::translate(model, position);
        model = glm::rotate(model, rotationY, glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::scale(model, scale);

        if (collectShadowCasters)
            shadowCubeModels.push_back(model);

        // Calculate the normal matrix
        glm::mat3 normalMatrix =
            glm::transpose(glm::inverse(glm::mat3(model)));

        // Send matrices and color to the shader
        glUniformMatrix4fv(
            modelLoc, 1, GL_FALSE, glm::value_ptr(model));

        glUniformMatrix3fv(
            normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

        glUniform3fv(colorLoc, 1, glm::value_ptr(color));

        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    }


    // ------------------------------------------------------------
    // Draw a traffic signal beside the intersection.
    // signalState: 0 = RED, 1 = YELLOW, 2 = GREEN
    // ------------------------------------------------------------
    void drawTrafficLight(
        GLuint VAO, GLint modelLoc, GLint colorLoc, int signalState,
        const glm::vec3& basePosition, float rotationY)
    {
        const glm::vec3 poleColor(0.22f, 0.23f, 0.25f);
        const glm::vec3 housingColor(0.08f, 0.08f, 0.09f);
        const glm::vec3 redOn(1.0f, 0.02f, 0.02f);
        const glm::vec3 yellowOn(1.0f, 0.65f, 0.0f);
        const glm::vec3 greenOn(0.02f, 0.9f, 0.08f);
        const glm::vec3 lightOff(0.16f, 0.16f, 0.16f);

        const glm::mat4 rotation =
            glm::rotate(glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

        auto signalPart = [&](const glm::vec3& localPosition,
            const glm::vec3& scale, const glm::vec3& color)
            {
                const glm::vec3 rotatedOffset =
                    glm::vec3(rotation * glm::vec4(localPosition, 1.0f));
                drawCube(VAO, modelLoc, colorLoc, basePosition + rotatedOffset,
                    scale, color, rotationY);
            };

        signalPart({ 0.0f, 0.55f, 0.0f }, { 0.12f, 1.9f, 0.12f }, poleColor);
        signalPart({ 0.0f, 1.65f, 0.0f }, { 0.42f, 1.05f, 0.32f }, housingColor);

        for (float faceZ : {0.18f, -0.18f})
        {
            signalPart({ 0.0f, 1.98f, faceZ }, { 0.25f, 0.25f, 0.08f },
                signalState == 0 ? redOn : lightOff);
            signalPart({ 0.0f, 1.65f, faceZ }, { 0.25f, 0.25f, 0.08f },
                signalState == 1 ? yellowOn : lightOff);
            signalPart({ 0.0f, 1.32f, faceZ }, { 0.25f, 0.25f, 0.08f },
                signalState == 2 ? greenOn : lightOff);
        }
    }

    void drawPedestrian(
        GLuint VAO, GLint modelLoc, GLint colorLoc,
        const glm::vec3& groundPosition,
        const glm::vec3& clothingColor,
        float rotationY,
        float walkCycle)
    {
        const glm::mat4 rotation =
            glm::rotate(glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

        auto part = [&](const glm::vec3& localPosition,
            const glm::vec3& scale, const glm::vec3& color)
            {
                const glm::vec3 offset =
                    glm::vec3(rotation * glm::vec4(localPosition, 1.0f));
                drawCube(VAO, modelLoc, colorLoc, groundPosition + offset,
                    scale, color, rotationY);
            };

        const glm::vec3 skinColor(0.82f, 0.62f, 0.45f);
        const glm::vec3 trouserColor(0.12f, 0.16f, 0.25f);
        const float stride = 0.10f * std::sin(walkCycle);
        const float armSwing = 0.08f * std::sin(walkCycle + 3.14159265f);
        part({ 0.0f, 0.48f, 0.0f }, { 0.28f, 0.48f, 0.20f }, clothingColor);
        part({ 0.0f, 0.86f, 0.0f }, { 0.22f, 0.22f, 0.22f }, skinColor);
        part({ -0.09f, 0.16f, stride }, { 0.09f, 0.30f, 0.11f }, trouserColor);
        part({ 0.09f, 0.16f, -stride }, { 0.09f, 0.30f, 0.11f }, trouserColor);
        part({ -0.19f, 0.51f, armSwing }, { 0.09f, 0.34f, 0.11f }, clothingColor);
        part({ 0.19f, 0.51f, -armSwing }, { 0.09f, 0.34f, 0.11f }, clothingColor);
    }

    void drawPedestrianSignal(
        GLuint VAO, GLint modelLoc, GLint colorLoc,
        bool walk, const glm::vec3& basePosition)
    {
        const glm::vec3 poleColor(0.22f, 0.23f, 0.25f);
        const glm::vec3 housingColor(0.07f, 0.07f, 0.08f);
        const glm::vec3 redColor(1.0f, 0.03f, 0.03f);
        const glm::vec3 greenColor(0.03f, 0.95f, 0.12f);
        const glm::vec3 offColor(0.13f, 0.13f, 0.13f);

        drawCube(VAO, modelLoc, colorLoc,
            basePosition + glm::vec3(0.0f, 0.55f, 0.0f),
            { 0.10f, 1.5f, 0.10f }, poleColor);
        drawCube(VAO, modelLoc, colorLoc,
            basePosition + glm::vec3(0.0f, 1.45f, 0.0f),
            { 0.38f, 0.65f, 0.28f }, housingColor);
        drawCube(VAO, modelLoc, colorLoc,
            basePosition + glm::vec3(0.0f, 1.60f, 0.16f),
            { 0.22f, 0.20f, 0.06f }, walk ? offColor : redColor);
        drawCube(VAO, modelLoc, colorLoc,
            basePosition + glm::vec3(0.0f, 1.30f, 0.16f),
            { 0.22f, 0.20f, 0.06f }, walk ? greenColor : offColor);
    }


}
