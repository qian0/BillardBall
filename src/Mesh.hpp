#pragma once

#include <glad/glad.h>

// Holds GPU buffers (VAO/VBO/EBO) for a piece of geometry and issues draw calls.
struct Mesh
{
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    int indexCount;

    // Generates a UV sphere with the given number of latitude rings and longitude sectors.
    // Each vertex carries a position (location 0), a surface normal (location 1),
    // and a texture coordinate (location 2) in equirectangular UV space.
    static Mesh uvSphere(int rings, int sectors);

    // Generates a flat quad in the XZ plane (Y=0), normal pointing up (+Y).
    // halfW extends along X, halfH extends along Z.
    static Mesh quad(float halfW, float halfH);

    // Generates an axis-aligned box centered at the origin.
    // halfW along X, halfH along Y, halfD along Z.
    static Mesh box(float halfW, float halfH, float halfD);

    // Generates a tapered cylinder (frustum) centered at the origin along the Y axis.
    // Winding is outward-facing CCW for use with GL_CULL_FACE and the flat shader.
    static Mesh taperedCylinder(float topR, float bottomR, float height, int segments,
                                bool capTop = false, bool capBottom = true);

    // Draws the mesh using the currently bound shader program.
    void draw() const;

    // Releases all GPU buffer objects.
    void destroy();
};
