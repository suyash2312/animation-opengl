#include "StaticScene.h"

#include "Renderer.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace StaticScene
{
    void draw(GLuint VAO, GLint modelLoc, GLint colorLoc)
    {
        using Renderer::drawCube;

        // CITY GROUND AND ROADS
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.65f, 0.0f },
            { 34.0f, 0.3f, 34.0f }, { 0.10f, 0.30f, 0.11f });
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.42f, 0.0f },
            { 30.0f, 0.12f, 2.5f }, { 0.18f, 0.19f, 0.21f });
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.42f, 0.0f },
            { 2.5f, 0.12f, 30.0f }, { 0.18f, 0.19f, 0.21f });

        // SIDEWALKS AND CURBS
        // Sidewalk strips run alongside both roads, outside the vehicle lanes.
        const glm::vec3 sidewalkColor(0.48f, 0.49f, 0.46f);
        const glm::vec3 curbColor(0.72f, 0.73f, 0.68f);

        // Sidewalks alongside the east-west road.
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.405f, -1.68f },
            { 30.0f, 0.19f, 0.72f }, sidewalkColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.405f, 1.68f },
            { 30.0f, 0.19f, 0.72f }, sidewalkColor);

        // Sidewalks alongside the north-south road.
        drawCube(VAO, modelLoc, colorLoc, { -1.68f, -0.405f, 0.0f },
            { 0.72f, 0.19f, 30.0f }, sidewalkColor);
        drawCube(VAO, modelLoc, colorLoc, { 1.68f, -0.405f, 0.0f },
            { 0.72f, 0.19f, 30.0f }, sidewalkColor);

        // Raised curbs separate the asphalt from the sidewalks.
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.365f, -1.285f },
            { 30.0f, 0.12f, 0.07f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.365f, 1.285f },
            { 30.0f, 0.12f, 0.07f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { -1.285f, -0.365f, 0.0f },
            { 0.07f, 0.12f, 30.0f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { 1.285f, -0.365f, 0.0f },
            { 0.07f, 0.12f, 30.0f }, curbColor);

        // ROAD LANE MARKINGS
        const glm::vec3 laneColor(1.0f, 0.85f, 0.1f);
        for (int x = -13; x <= 13; x += 3)
        {
            if (x == 0) continue;
            drawCube(VAO, modelLoc, colorLoc,
                { static_cast<float>(x), -0.345f, 0.0f },
                { 1.0f, 0.025f, 0.08f }, laneColor);
        }
        for (int z = -13; z <= 13; z += 3)
        {
            if (z == 0) continue;
            drawCube(VAO, modelLoc, colorLoc,
                { 0.0f, -0.345f, static_cast<float>(z) },
                { 0.08f, 0.025f, 1.0f }, laneColor);
        }

        const glm::vec3 stopLineColor(0.92f, 0.92f, 0.88f);
        drawCube(VAO, modelLoc, colorLoc, { -5.25f, -0.335f, -0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 5.25f, -0.335f, 0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.7f, -0.335f, -5.25f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { -0.7f, -0.335f, 5.25f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);

        const glm::vec3 crosswalkColor(0.92f, 0.92f, 0.88f);
        for (int stripe = -4; stripe <= 4; ++stripe)
        {
            const float offset = static_cast<float>(stripe) * 0.22f;
            drawCube(VAO, modelLoc, colorLoc, { -4.25f, -0.335f, offset },
                { 0.12f, 0.025f, 0.16f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { 4.25f, -0.335f, offset },
                { 0.12f, 0.025f, 0.16f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { offset, -0.335f, -4.25f },
                { 0.16f, 0.025f, 0.12f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { offset, -0.335f, 4.25f },
                { 0.16f, 0.025f, 0.12f }, crosswalkColor);
        }

        // ROADSIDE TREES
        // Each tree is built from a brown trunk and three green foliage layers.
        auto drawTree = [&](const glm::vec3& base)
            {
                const glm::vec3 trunkColor(0.30f, 0.17f, 0.08f);
                const glm::vec3 lowerLeaves(0.10f, 0.34f, 0.12f);
                const glm::vec3 middleLeaves(0.13f, 0.42f, 0.14f);
                const glm::vec3 upperLeaves(0.17f, 0.48f, 0.16f);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 0.65f, 0.0f),
                    { 0.22f, 1.3f, 0.22f }, trunkColor);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 1.35f, 0.0f),
                    { 1.15f, 0.85f, 1.15f }, lowerLeaves);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 1.85f, 0.0f),
                    { 0.90f, 0.85f, 0.90f }, middleLeaves);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 2.30f, 0.0f),
                    { 0.62f, 0.70f, 0.62f }, upperLeaves);
            };

        drawTree({ -10.0f, -0.50f, -3.0f });
        drawTree({ 10.0f, -0.50f, 3.0f });
        drawTree({ -3.0f, -0.50f, 10.0f });
        drawTree({ 3.0f, -0.50f, -10.0f });

        // STREETLIGHTS
        // Each streetlight has a dark metal pole, a short arm, and a warm lamp head.
        // These are visual lamp fixtures; they do not alter the traffic-light system.
        auto drawStreetlight = [&](const glm::vec3& base, float rotationY)
            {
                const glm::mat4 rotation = glm::rotate(
                    glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

                auto lampPart = [&](const glm::vec3& localPosition,
                    const glm::vec3& scale, const glm::vec3& color)
                    {
                        const glm::vec3 offset =
                            glm::vec3(rotation * glm::vec4(localPosition, 1.0f));

                        drawCube(VAO, modelLoc, colorLoc, base + offset,
                            scale, color, rotationY);
                    };

                const glm::vec3 poleColor(0.13f, 0.15f, 0.17f);
                const glm::vec3 armColor(0.18f, 0.19f, 0.20f);
                const glm::vec3 lampHousingColor(0.20f, 0.21f, 0.18f);
                const glm::vec3 lampGlowColor(1.0f, 0.82f, 0.42f);

                lampPart({ 0.0f, 1.55f, 0.0f },
                    { 0.13f, 3.1f, 0.13f }, poleColor);
                lampPart({ 0.0f, 3.0f, 0.48f },
                    { 0.12f, 0.12f, 1.0f }, armColor);
                lampPart({ 0.0f, 2.91f, 0.91f },
                    { 0.42f, 0.16f, 0.48f }, lampHousingColor);
                lampPart({ 0.0f, 2.80f, 0.91f },
                    { 0.34f, 0.055f, 0.37f }, lampGlowColor);
            };

        // Two streetlights beside each road, kept outside the vehicle lanes.
        drawStreetlight({ -8.0f, -0.50f, -2.35f }, 0.0f);                 // Faces +Z, toward road
        drawStreetlight({ 8.0f, -0.50f,  2.35f }, 3.14159265359f);         // Faces -Z, toward road
        drawStreetlight({ -2.35f, -0.50f,  8.0f }, 1.57079632679f);       // Faces +X, toward road
        drawStreetlight({ 2.35f, -0.50f, -8.0f }, -1.57079632679f);       // Faces -X, toward road

        // FOUR BUILDINGS
        drawCube(VAO, modelLoc, colorLoc, { -5.0f, 1.1f, -5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.85f, 0.48f, 0.30f });
        drawCube(VAO, modelLoc, colorLoc, { 5.0f, 1.1f, -5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.35f, 0.55f, 0.85f });
        drawCube(VAO, modelLoc, colorLoc, { -5.0f, 1.1f, 5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.75f, 0.72f, 0.38f });

        // Purple building: reduce it to one floor to improve signal visibility.
        // Its base remains at the same ground level as the other buildings.
        drawCube(VAO, modelLoc, colorLoc, { 5.0f, 0.45f, 5.0f },
            { 3.0f, 1.7f, 3.0f }, { 0.55f, 0.38f, 0.75f });

        // BUILDING ARCHITECTURE: WINDOWS AND ENTRANCE DOORS
        // The buildings remain in their original positions and retain their original base colours.
        // Details are placed on the +Z and +X faces, which are visible from the current camera.

        const glm::vec3 windowFrameColor(0.12f, 0.17f, 0.21f);
        const glm::vec3 windowGlassColor(0.30f, 0.62f, 0.78f);
        const glm::vec3 doorColor(0.20f, 0.13f, 0.09f);
        const glm::vec3 doorHandleColor(0.85f, 0.68f, 0.25f);

        const glm::vec3 buildingCenters[] = {
            { -5.0f, 1.1f, -5.0f },
            { 5.0f, 1.1f, -5.0f },
            { -5.0f, 1.1f,  5.0f },
            { 5.0f, 0.45f, 5.0f } // Shortened purple building
        };

        for (const glm::vec3& building : buildingCenters)
        {
            // The purple building has one window row; the others retain two.
            const bool isPurpleBuilding =
                (building.x > 4.0f && building.z > 4.0f);
            const float windowRows[] = { 1.25f, 2.15f };
            const int windowRowCount = isPurpleBuilding ? 1 : 2;

            // Windows on the +Z-facing wall.
            for (int row = 0; row < windowRowCount; ++row)
            {
                const float windowY =
                    isPurpleBuilding ? 0.55f : windowRows[row];
                for (float windowX : { -0.78f, 0.78f })
                {
                    const glm::vec3 windowPosition(
                        building.x + windowX, windowY, building.z + 1.515f);

                    drawCube(VAO, modelLoc, colorLoc, windowPosition,
                        { 0.58f, 0.48f, 0.035f }, windowFrameColor);
                    drawCube(VAO, modelLoc, colorLoc,
                        windowPosition + glm::vec3(0.0f, 0.0f, 0.025f),
                        { 0.48f, 0.38f, 0.018f }, windowGlassColor);
                }
            }

            // Windows on the +X-facing wall.
            for (int row = 0; row < windowRowCount; ++row)
            {
                const float windowY =
                    isPurpleBuilding ? 0.55f : windowRows[row];
                for (float windowZ : { -0.78f, 0.78f })
                {
                    const glm::vec3 windowPosition(
                        building.x + 1.515f, windowY, building.z + windowZ);

                    drawCube(VAO, modelLoc, colorLoc, windowPosition,
                        { 0.035f, 0.48f, 0.58f }, windowFrameColor);
                    drawCube(VAO, modelLoc, colorLoc,
                        windowPosition + glm::vec3(0.025f, 0.0f, 0.0f),
                        { 0.018f, 0.38f, 0.48f }, windowGlassColor);
                }
            }

            // Main entrance on the +Z-facing wall.
            const glm::vec3 doorPosition(
                building.x, 0.30f, building.z + 1.525f);

            drawCube(VAO, modelLoc, colorLoc, doorPosition,
                { 0.62f, 1.35f, 0.06f }, doorColor);

            drawCube(VAO, modelLoc, colorLoc,
                doorPosition + glm::vec3(0.20f, 0.0f, 0.04f),
                { 0.045f, 0.045f, 0.025f }, doorHandleColor);
        }

    }
}
