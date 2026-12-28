#pragma once

#include <array>
#include <glm/glm.hpp>

#include "Mesh.hpp"
#include "Physics.hpp"
#include "Shader.hpp"

// Owns all GPU resources for the table surface and six notched cushion rail segments.
struct TableScene
{
    Mesh surface;
    Mesh longCushion;  // shared by the 4 long rail segments (2 north, 2 south)
    Mesh shortCushion; // shared by the 2 short rail segments (west, east)

    // Creates the table surface and notched cushion meshes from Table constants.
    static TableScene create();

    // Draws the table surface and six notched cushion rail segments using the flat shader.
    void draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
              const glm::vec3 &lightDir) const;

    // Draws the table with pockets and per-ball blob shadows (M8).
    void draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
              const glm::vec3 &lightDir, const std::array<BallState, 16> &balls) const;

    // Releases all GPU resources.
    void destroy();
};
