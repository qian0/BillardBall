#pragma once

#include <array>
#include <glm/glm.hpp>

#include "Mesh.hpp"
#include "Physics.hpp"
#include "Shader.hpp"

// Owns all GPU resources for the table surface, cushions, apron, under-slab, pocket bags, and legs.
struct TableScene
{
    Mesh surface;
    Mesh longCushion;   // shared by the 4 long rail segments (2 north, 2 south)
    Mesh shortCushion;  // shared by the 2 short rail segments (west, east)
    Mesh underSlabCore;       // center slate backing inside all 6 pocket cutouts
    Mesh underSlabLongStrip;  // 4 north/south edge strips between corner and side pockets
    Mesh underSlabShortStrip; // 2 west/east edge strips between corner pockets
    Mesh longApron;     // north/south hardwood skirt panels
    Mesh shortApron;    // west/east hardwood skirt panels
    Mesh pocketBag;     // shared tapered drop cup under each of the 6 pockets
    Mesh pocketCollar;  // shared rim collar wrapping the lip of each pocket bag
    Mesh leg;           // shared sturdy wooden corner leg
    Mesh footPad;       // shared brass leveling foot pad beneath each leg

    // Creates all table geometry meshes from Table constants.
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
