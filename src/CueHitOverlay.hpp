#pragma once

#include <glad/glad.h>

#include "Shader.hpp"

// Renders a 2D screen-space cue-ball hit-point (spin / english) indicator
// in the top-right corner using the shared overlay shader.
struct CueHitOverlay
{
    GLuint vao = 0;
    GLuint vbo = 0;
    bool loaded = false;

    static CueHitOverlay create();
    // spinSide in [-1, 1] (+1 right), spinTop in [-1, 1] (+1 follow/top).
    void draw(Shader &shader, int windowW, int windowH,
              float spinSide, float spinTop) const;
    void destroy();
};
