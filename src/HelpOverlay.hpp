#pragma once

#include <glad/glad.h>
#include <string>

#include "Shader.hpp"

// Renders a toggleable 2D screen-space controls help overlay using a baked
// stb_truetype font atlas from DejaVuSans-Bold.ttf.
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
    void destroy();
};
