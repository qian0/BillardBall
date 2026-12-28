#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "Shader.hpp"

// Renders a two-point line from the cue ball toward the aim target.
// The VBO is DYNAMIC_DRAW and is overwritten every frame while aiming.
struct AimLine
{
    GLuint vao = 0;
    GLuint vbo = 0;

    // Allocates the VAO/VBO on the GPU (6 floats, dynamic).
    static AimLine create();

    // Uploads new start/end positions to the GPU.
    void update(glm::vec3 start, glm::vec3 end);

    // Draws the line using the given combined view-projection matrix.
    void draw(Shader &shader, glm::mat4 vp) const;

    // Releases GPU buffer objects.
    void destroy();
};
