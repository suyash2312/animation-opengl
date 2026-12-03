#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glad/gl.h>

struct HUDData
{
    int width = 0;
    int height = 0;
    float fps = 0.0f;
    bool nightMode = false;
    int phase = 0;
    float phaseRemaining = 0.0f;
    int horizontalQueue = 0;
    int verticalQueue = 0;
    int vehicleCount = 0;
    int completed = 0;
    float averageWait = 0.0f;
    float queueDelay = 0.0f;
    float speed = 0.0f;
    int density = 1;
};

class HUD
{
public:
    HUD() = default;
    ~HUD() = default;

    HUD(const HUD&) = delete;
    HUD& operator=(const HUD&) = delete;

    bool initialize();
    void render(const HUDData& data);
    void shutdown();

private:
    FT_Library fontLibrary_ = nullptr;
    FT_Face fontFace_ = nullptr;
    GLuint program_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
};
