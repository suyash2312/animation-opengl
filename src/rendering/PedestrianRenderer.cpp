#include "PedestrianRenderer.h"

#include "Renderer.h"

#include <glm/glm.hpp>

namespace PedestrianRenderer
{
    void drawCrossings(
        GLuint VAO,
        GLint modelLoc,
        GLint colorLoc,
        int horizontalSignal,
        int verticalSignal,
        bool pedestrianWalk,
        float pedestrianProgress,
        float elapsedTime)
    {
        constexpr float pi = 3.14159265359f;
        Renderer::drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { -6.35f, 0.0f, -1.75f }, -0.5f * pi);
        Renderer::drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { 6.35f, 0.0f, 1.75f }, 0.5f * pi);
        Renderer::drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { 1.75f, 0.0f, -6.35f }, pi);
        Renderer::drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { -1.75f, 0.0f, 6.35f }, 0.0f);

        Renderer::drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { -4.65f, 0.0f, -2.35f });
        Renderer::drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { 4.65f, 0.0f, 2.35f });
        Renderer::drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { 2.35f, 0.0f, -4.65f });
        Renderer::drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { -2.35f, 0.0f, 4.65f });

        if (pedestrianWalk && pedestrianProgress < 1.0f)
        {
            const float crossPosition = -1.1f + 2.2f * pedestrianProgress;
            const float walkCycle = elapsedTime * 8.0f;

            Renderer::drawPedestrian(VAO, modelLoc, colorLoc,
                { -4.25f, -0.50f, crossPosition },
                { 0.85f, 0.25f, 0.18f }, 0.0f, walkCycle);

            Renderer::drawPedestrian(VAO, modelLoc, colorLoc,
                { 4.25f, -0.50f, -crossPosition },
                { 0.18f, 0.45f, 0.85f }, 0.0f, walkCycle + 1.2f);

            Renderer::drawPedestrian(VAO, modelLoc, colorLoc,
                { crossPosition, -0.50f, -4.25f },
                { 0.20f, 0.72f, 0.35f }, 1.57079632679f, walkCycle + 2.4f);

            Renderer::drawPedestrian(VAO, modelLoc, colorLoc,
                { -crossPosition, -0.50f, 4.25f },
                { 0.75f, 0.55f, 0.15f }, 1.57079632679f, walkCycle + 3.6f);
        }
    }
}
