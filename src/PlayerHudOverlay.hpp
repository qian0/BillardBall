#pragma once

#include <glad/glad.h>
#include <string>

#include "GameState.hpp"
#include "Physics.hpp"
#include "Shader.hpp"

// Renders a 2D screen-space 2-row Player Turn & Score HUD overlay in the top-left
// corner using the shared overlay shader and a baked stb_truetype font atlas.
struct PlayerHudOverlay
{
    static constexpr int kAtlasW = 512;
    static constexpr int kAtlasH = 512;
    static constexpr int kFirstChar = 32; // ' '
    static constexpr int kCharCount = 96; // ASCII 32..127
    static constexpr float kFontPixelHeight = 24.0f;

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint fontTex = 0;
    bool loaded = false;

    // Baked glyph metrics storage (opaque stbtt_bakedchar array allocated at create).
    void *bakedChars = nullptr;

    static PlayerHudOverlay create(const std::string &fontPath);
    void draw(Shader &shader, int windowW, int windowH,
              const GameState &game, const Physics &physics) const;
    void destroy();
};
