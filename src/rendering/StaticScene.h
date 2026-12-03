#pragma once

#include <glad/gl.h>

namespace StaticScene
{
    // Draws the fixed city environment: ground, roads, sidewalks, markings,
    // trees, streetlights, buildings, windows and doors.
    void draw(GLuint cubeVAO, GLint modelLocation, GLint colorLocation);
}
