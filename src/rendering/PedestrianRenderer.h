#pragma once

#include <glad/gl.h>

namespace PedestrianRenderer
{
    // Draws the four pedestrian signals and animates pedestrians during WALK.
    void drawCrossings(
        GLuint VAO,
        GLint modelLoc,
        GLint colorLoc,
        int horizontalSignal,
        int verticalSignal,
        bool pedestrianWalk,
        float pedestrianProgress,
        float elapsedTime);
}
