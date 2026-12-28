#include "AimLine.hpp"

#include <glm/gtc/type_ptr.hpp>

// Allocates the VAO/VBO on the GPU (6 floats, dynamic).
AimLine AimLine::create()
{
    AimLine al;
    glGenVertexArrays(1, &al.vao);
    glGenBuffers(1, &al.vbo);

    glBindVertexArray(al.vao);
    glBindBuffer(GL_ARRAY_BUFFER, al.vbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    return al;
}

// Uploads new start/end positions to the GPU.
void AimLine::update(glm::vec3 start, glm::vec3 end)
{
    float verts[6] = {start.x, start.y, start.z, end.x, end.y, end.z};
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Draws the line using the given combined view-projection matrix.
void AimLine::draw(Shader &shader, glm::mat4 vp) const
{
    shader.use();
    shader.setMat4("uMVP",   vp);
    shader.setVec3("uColor", glm::vec3(1.0f, 0.9f, 0.2f));
    glBindVertexArray(vao);
    glDrawArrays(GL_LINES, 0, 2);
    glBindVertexArray(0);
}

// Releases GPU buffer objects.
void AimLine::destroy()
{
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
}
