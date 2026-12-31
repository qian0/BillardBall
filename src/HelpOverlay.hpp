#pragma once

#include <glad/glad.h>
#include <string>

#include "Shader.hpp"

enum class ExitDialogButton
{
    None,
    Yes,
    No,
};

struct ExitDialogLayout
{
    float panelX = 0.0f, panelY = 0.0f, panelW = 0.0f, panelH = 0.0f;
    float yesX0 = 0.0f, yesY0 = 0.0f, yesX1 = 0.0f, yesY1 = 0.0f;
    float noX0 = 0.0f,  noY0 = 0.0f,  noX1 = 0.0f,  noY1 = 0.0f;
    float baseScale = 1.0f;
    float textScale = 0.90f;
    float titleScale = 1.17f;
};

// Renders a toggleable 2D screen-space controls help overlay and an Exit Yes/No
// confirmation dialog using a baked stb_truetype font atlas from DejaVuSans-Bold.ttf.
struct HelpOverlay
{
    static constexpr int kAtlasW = 512;
    static constexpr int kAtlasH = 512;
    static constexpr int kFirstChar = 32; // ' '
    static constexpr int kCharCount = 96; // ASCII 32..127
    static constexpr float kFontPixelHeight = 20.0f;

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint fontTex = 0;
    bool loaded = false;

    // Baked glyph metrics storage (opaque stbtt_bakedchar array allocated at create).
    void *bakedChars = nullptr;

    static HelpOverlay create(const std::string &fontPath);
    void draw(Shader &shader, int windowW, int windowH) const;

    ExitDialogLayout exitDialogLayout(int windowW, int windowH) const;
    ExitDialogButton hitTestExitDialog(double mouseX, double mouseY, int windowW, int windowH) const;
    void drawExitDialog(Shader &shader, int windowW, int windowH, ExitDialogButton hovered) const;

    void destroy();
};
