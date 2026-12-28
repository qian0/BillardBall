#pragma once

#include <array>
#include <glm/glm.hpp>

#include "Mesh.hpp"
#include "Physics.hpp"
#include "Shader.hpp"

// Owns all GPU resources for the table surface and four cushion walls.
struct TableScene
{
    Mesh surface;
    Mesh longCushion;  // shared by north and south cushions
    Mesh shortCushion; // shared by east and west cushions

    // Creates the table surface and cushion meshes from Table constants.
    static TableScene create();

    // Draws the table surface and four cushions using the flat shader.
    void draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
              const glm::vec3 &lightDir) const;

    // Draws the table with pockets and per-ball blob shadows (M8).
    void draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
              const glm::vec3 &lightDir, const std::array<BallState, 16> &balls) const;

    // Releases all GPU resources.
    void destroy();
};
