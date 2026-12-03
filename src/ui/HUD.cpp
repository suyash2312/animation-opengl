#include "HUD.h"
#include "../utils/AssetPaths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <filesystem>

namespace
{
    struct HudVertex { float x, y, r, g, b, a; };

    GLuint compileHudShader(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint success = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (success != GL_TRUE)
        {
            char log[1024] = {};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << "HUD shader compilation failed:\n" << log << '\n';
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    GLuint createHudProgram()
    {
        static const char* vertex = R"GLSL(#version 330 core
layout(location=0) in vec2 aPosition;
layout(location=1) in vec4 aColor;
uniform vec2 viewportSize;
out vec4 vertexColor;
void main(){ vec2 p=(aPosition/viewportSize)*2.0-1.0;
 gl_Position=vec4(p.x,-p.y,0.0,1.0); vertexColor=aColor; }
)GLSL";
        static const char* fragment = R"GLSL(#version 330 core
in vec4 vertexColor;
out vec4 FragColor;
void main(){ FragColor=vertexColor; }
)GLSL";
        GLuint vs = compileHudShader(GL_VERTEX_SHADER, vertex);
        GLuint fs = compileHudShader(GL_FRAGMENT_SHADER, fragment);
        if (!vs || !fs)
        {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return 0;
        }
        GLuint program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        GLint success = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (success != GL_TRUE)
        {
            char log[1024] = {};
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);
            std::cerr << "HUD shader linking failed:\n" << log << '\n';
            glDeleteProgram(program);
            program = 0;
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        return program;
    }

    void hudRect(std::vector<HudVertex>& out, float x, float y, float w, float h,
        const glm::vec4& color)
    {
        const float x2 = x + w, y2 = y + h;
        const auto v = [&](float px, float py) {
            out.push_back({ px, py, color.r, color.g, color.b, color.a });
            };
        v(x, y); v(x2, y); v(x2, y2); v(x, y); v(x2, y2); v(x, y2);
    }

    void hudText(FT_Face face, std::vector<HudVertex>& out, const std::string& text,
        float x, float y, float scale, const glm::vec4& color)
    {
        if (!face) return;
        const float baseline = y + static_cast<float>(face->size->metrics.ascender) / 64.0f * scale;
        float cursor = x;
        for (unsigned char c : text)
        {
            if (FT_Load_Char(face, c, FT_LOAD_RENDER) != 0)
                continue;

            const FT_GlyphSlot glyph = face->glyph;
            const FT_Bitmap& bitmap = glyph->bitmap;
            const float glyphX = cursor + static_cast<float>(glyph->bitmap_left) * scale;
            const float glyphY = baseline - static_cast<float>(glyph->bitmap_top) * scale;

            for (unsigned int row = 0; row < bitmap.rows; ++row)
            {
                const unsigned char* pixels = bitmap.buffer +
                    static_cast<ptrdiff_t>(row) * std::abs(bitmap.pitch);
                for (unsigned int col = 0; col < bitmap.width; ++col)
                {
                    float coverage = 0.0f;
                    if (bitmap.pixel_mode == FT_PIXEL_MODE_GRAY)
                        coverage = pixels[col] / 255.0f;
                    else if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
                        coverage = (pixels[col >> 3] & (0x80 >> (col & 7))) ? 1.0f : 0.0f;
                    if (coverage > 0.02f)
                    {
                        glm::vec4 pixelColor = color;
                        pixelColor.a *= coverage;
                        hudRect(out, glyphX + col * scale, glyphY + row * scale,
                            scale, scale, pixelColor);
                    }
                }
            }
            cursor += static_cast<float>(glyph->advance.x) / 64.0f * scale;
        }
    }
}

bool HUD::initialize()
{
    if (FT_Init_FreeType(&fontLibrary_) != 0)
    {
        std::cerr << "FreeType initialization failed; HUD text will be disabled.\n";
        return false;
    }

    const std::string bundledFont =
        AssetPaths::resolve("assets/fonts/DejaVuSans.ttf").string();
    const std::array<std::string, 5> candidates = {
        bundledFont,
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf"
    };
    for (const std::string& path : candidates)
    {
        if (FT_New_Face(fontLibrary_, path.c_str(), 0, &fontFace_) == 0)
        {
            FT_Set_Pixel_Sizes(fontFace_, 0, 19);
            std::cout << "HUD font loaded: " << path << '\n';
            break;
        }
    }
    if (!fontFace_)
        std::cerr << "No HUD font found. Place DejaVuSans.ttf in assets/fonts or install a system font.\n";

    program_ = createHudProgram();
    if (program_)
    {
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVertex),
            reinterpret_cast<void*>(offsetof(HudVertex, x)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(HudVertex),
            reinterpret_cast<void*>(offsetof(HudVertex, r)));
        glBindVertexArray(0);
    }
    return fontFace_ != nullptr && program_ != 0;
}

void HUD::render(const HUDData& data)
{
    const int width = data.width, height = data.height;
    const float fps = data.fps;
    const bool night = data.nightMode;
    const int phase = data.phase;
    const float phaseRemaining = data.phaseRemaining;
    const int horizontalQueue = data.horizontalQueue, verticalQueue = data.verticalQueue;
    const int vehicleCount = data.vehicleCount, completed = data.completed;
    const float averageWait = data.averageWait, queueDelay = data.queueDelay;
    const float speed = data.speed;
    const int density = data.density;
    FT_Face font = fontFace_;
    const GLuint program = program_, vao = vao_, vbo = vbo_;
    if (width <= 0 || height <= 0 || program == 0 || !font) return;

    const float scale = std::clamp(static_cast<float>(height) / 900.0f, 0.82f, 1.35f);
    const float margin = 18.0f * scale;
    const float topY = margin;
    const float topH = 88.0f * scale;
    const float bottomH = 92.0f * scale;
    const float bottomY = static_cast<float>(height) - margin - bottomH;
    const float fullW = static_cast<float>(width) - 2.0f * margin;
    const glm::vec4 panel(0.025f, 0.045f, 0.070f, 0.88f);
    const glm::vec4 border(0.16f, 0.39f, 0.55f, 0.92f);
    const glm::vec4 white(0.91f, 0.94f, 0.98f, 1.0f);
    const glm::vec4 muted(0.62f, 0.72f, 0.81f, 1.0f);
    const glm::vec4 cyan(0.25f, 0.82f, 0.94f, 1.0f);
    const glm::vec4 green(0.38f, 0.88f, 0.61f, 1.0f);
    std::vector<HudVertex> vertices;
    vertices.reserve(42000);

    auto panelAt = [&](float x, float y, float w, float h) {
        hudRect(vertices, x, y, w, h, border);
        hudRect(vertices, x + 1.0f * scale, y + 1.0f * scale,
            w - 2.0f * scale, h - 2.0f * scale, panel);
        };
    auto dividerAt = [&](float x, float y, float h) {
        hudRect(vertices, x, y, 1.0f * scale, h, glm::vec4(0.22f, 0.40f, 0.52f, 0.65f));
        };
    auto text = [&](const std::string& value, float x, float y, float size,
        const glm::vec4& color) {
            FT_Set_Pixel_Sizes(font, 0, static_cast<FT_UInt>(std::round(size * scale)));
            hudText(font, vertices, value, x, y, 1.0f, color);
        };

    // One continuous top bar, divided into four compact information groups.
    panelAt(margin, topY, fullW, topH);
    const float section1 = fullW * 0.22f;
    const float section2 = fullW * 0.25f;
    const float section3 = fullW * 0.29f;
    const float x1 = margin + section1;
    const float x2 = x1 + section2;
    const float x3 = x2 + section3;
    dividerAt(x1, topY + 10 * scale, topH - 20 * scale);
    dividerAt(x2, topY + 10 * scale, topH - 20 * scale);
    dividerAt(x3, topY + 10 * scale, topH - 20 * scale);

    text("SMART CITY TRAFFIC", margin + 15 * scale, topY + 12 * scale, 21, cyan);
    text("LIVE SIMULATION", margin + 15 * scale, topY + 48 * scale, 15, muted);

    text("RENDER STATUS", x1 + 16 * scale, topY + 10 * scale, 13, muted);
    text("FPS  " + std::to_string(static_cast<int>(std::round(fps))),
        x1 + 16 * scale, topY + 34 * scale, 20, white);
    text(night ? "NIGHT MODE" : "DAY MODE", x1 + 16 * scale,
        topY + 61 * scale, 14, night ? cyan : green);

    const char* phases[] = { "HORIZONTAL GREEN", "HORIZONTAL YELLOW", "ALL RED",
        "VERTICAL GREEN", "VERTICAL YELLOW", "ALL RED", "PEDESTRIAN WALK", "PEDESTRIAN CLEAR" };
    const int safePhase = std::clamp(phase, 0, 7);
    text("TRAFFIC SIGNAL", x2 + 16 * scale, topY + 10 * scale, 13, muted);
    text(phases[safePhase], x2 + 16 * scale, topY + 34 * scale, 18, white);
    text("TIME LEFT  " + std::to_string(static_cast<int>(std::ceil(std::max(0.0f, phaseRemaining)))) + " s",
        x2 + 16 * scale, topY + 61 * scale, 14, cyan);

    text("CONTROLS", x3 + 16 * scale, topY + 10 * scale, 13, muted);
    text("N  DAY/NIGHT     1-5  DENSITY", x3 + 16 * scale, topY + 34 * scale, 14, white);
    text("+/-  SPEED       DRAG  CAMERA", x3 + 16 * scale, topY + 61 * scale, 14, white);

    // One continuous bottom bar for traffic and performance metrics.
    panelAt(margin, bottomY, fullW, bottomH);
    const float bottomSplit = margin + fullW * 0.50f;
    dividerAt(bottomSplit, bottomY + 10 * scale, bottomH - 20 * scale);
    text("TRAFFIC ANALYTICS", margin + 15 * scale, bottomY + 9 * scale, 14, cyan);
    text("VEHICLES  " + std::to_string(vehicleCount) +
        "      QUEUE H  " + std::to_string(horizontalQueue) +
        "   V  " + std::to_string(verticalQueue),
        margin + 15 * scale, bottomY + 34 * scale, 16, white);
    text("COMPLETED  " + std::to_string(completed),
        margin + 15 * scale, bottomY + 62 * scale, 14, muted);

    text("PERFORMANCE", bottomSplit + 16 * scale, bottomY + 9 * scale, 14, cyan);
    text("AVG WAIT  " + std::to_string(static_cast<int>(std::round(averageWait))) + " s" +
        "      QUEUE DELAY  " + std::to_string(static_cast<int>(std::round(queueDelay))),
        bottomSplit + 16 * scale, bottomY + 34 * scale, 16, white);
    text("SPEED  " + std::to_string(speed).substr(0, 3) +
        "      DENSITY  " + std::to_string(density) + "/5",
        bottomSplit + 16 * scale, bottomY + 62 * scale, 14, muted);

    const GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean cullWasEnabled = glIsEnabled(GL_CULL_FACE);
    const GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);
    GLint previousBlendSrcRGB = GL_ONE, previousBlendDstRGB = GL_ZERO;
    GLint previousBlendSrcAlpha = GL_ONE, previousBlendDstAlpha = GL_ZERO;
    glGetIntegerv(GL_BLEND_SRC_RGB, &previousBlendSrcRGB);
    glGetIntegerv(GL_BLEND_DST_RGB, &previousBlendDstRGB);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &previousBlendSrcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &previousBlendDstAlpha);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program, "viewportSize"),
        static_cast<float>(width), static_cast<float>(height));
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(vertices.size() * sizeof(HudVertex)),
        vertices.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
    glBindVertexArray(0);
    glUseProgram(0);
    glBlendFuncSeparate(previousBlendSrcRGB, previousBlendDstRGB,
        previousBlendSrcAlpha, previousBlendDstAlpha);
    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (cullWasEnabled) glEnable(GL_CULL_FACE);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}

void HUD::shutdown()
{
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (program_) glDeleteProgram(program_);
    vbo_ = vao_ = program_ = 0;
    if (fontFace_) FT_Done_Face(fontFace_);
    if (fontLibrary_) FT_Done_FreeType(fontLibrary_);
    fontFace_ = nullptr;
    fontLibrary_ = nullptr;
}
