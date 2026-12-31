#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

#include "Shader.hpp"

// Renders a two-point line from the cue ball toward the aim target, as well as
// an extended multi-segment aim path with solid and dashed portions.
// VBOs are DYNAMIC_DRAW and updated every frame while aiming.
struct AimLine
{
    GLuint vao = 0;
    GLuint vbo = 0;

    GLuint solidVao = 0;
    GLuint solidVbo = 0;
    GLsizei solidVertCount = 0;
    size_t solidCapFloats = 0;

    GLuint dashedVao = 0;
    GLuint dashedVbo = 0;
    GLsizei dashedVertCount = 0;
    size_t dashedCapFloats = 0;

    // Allocates the VAO/VBO objects on the GPU.
    static AimLine create();

    // Uploads new start/end positions to the GPU (legacy two-point line).
    void update(glm::vec3 start, glm::vec3 end);

    // Draws the legacy two-point line using the given combined view-projection matrix.
    void draw(Shader &shader, glm::mat4 vp) const;

    // Uploads solid and dashed aim-path segment vertex pairs (for GL_LINES).
    void updatePath(const std::vector<glm::vec3> &solidVerts,
                    const std::vector<glm::vec3> &dashedVerts);

    // Draws the solid (bright gold/yellow) and dashed (softer yellow-white) aim path.
    void drawPath(Shader &shader, glm::mat4 vp) const;

    // Releases GPU buffer objects.
    void destroy();
};
