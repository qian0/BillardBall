#include "AimLine.hpp"

namespace {

void uploadDynamicVec3(GLuint vbo, const std::vector<glm::vec3> &verts,
                       GLsizei &outCount, size_t &capFloats)
{
    outCount = static_cast<GLsizei>(verts.size());
    if (verts.empty()) {
        return;
    }

    const size_t neededFloats = verts.size() * 3;
    const GLsizeiptr neededBytes = static_cast<GLsizeiptr>(neededFloats * sizeof(float));

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    if (neededFloats > capFloats) {
        capFloats = neededFloats * 2;
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(capFloats * sizeof(float)),
                     nullptr, GL_DYNAMIC_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, neededBytes, verts.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

} // namespace

// Allocates the VAO/VBO objects on the GPU.
AimLine AimLine::create()
{
    AimLine al;

    // Legacy two-point line buffer (6 floats, dynamic).
    glGenVertexArrays(1, &al.vao);
    glGenBuffers(1, &al.vbo);
    glBindVertexArray(al.vao);
    glBindBuffer(GL_ARRAY_BUFFER, al.vbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    // Extended path solid segments buffer.
    al.solidCapFloats = 64 * 3;
    glGenVertexArrays(1, &al.solidVao);
    glGenBuffers(1, &al.solidVbo);
    glBindVertexArray(al.solidVao);
    glBindBuffer(GL_ARRAY_BUFFER, al.solidVbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(al.solidCapFloats * sizeof(float)),
                 nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    // Extended path dashed segments buffer.
    al.dashedCapFloats = 128 * 3;
    glGenVertexArrays(1, &al.dashedVao);
    glGenBuffers(1, &al.dashedVbo);
    glBindVertexArray(al.dashedVao);
    glBindBuffer(GL_ARRAY_BUFFER, al.dashedVbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(al.dashedCapFloats * sizeof(float)),
                 nullptr, GL_DYNAMIC_DRAW);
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

// Uploads solid and dashed aim-path segment vertex pairs (for GL_LINES).
void AimLine::updatePath(const std::vector<glm::vec3> &solidVerts,
                         const std::vector<glm::vec3> &dashedVerts)
{
    uploadDynamicVec3(solidVbo, solidVerts, solidVertCount, solidCapFloats);
    uploadDynamicVec3(dashedVbo, dashedVerts, dashedVertCount, dashedCapFloats);
}

// Draws the solid (bright gold/yellow) and dashed (softer yellow-white) aim path.
void AimLine::drawPath(Shader &shader, glm::mat4 vp) const
{
    shader.use();
    shader.setMat4("uMVP", vp);

    if (solidVertCount > 0) {
        shader.setVec3("uColor", glm::vec3(1.0f, 0.90f, 0.20f));
        glBindVertexArray(solidVao);
        glDrawArrays(GL_LINES, 0, solidVertCount);
    }

    if (dashedVertCount > 0) {
        shader.setVec3("uColor", glm::vec3(0.95f, 0.92f, 0.65f));
        glBindVertexArray(dashedVao);
        glDrawArrays(GL_LINES, 0, dashedVertCount);
    }

    glBindVertexArray(0);
}

// Releases GPU buffer objects.
void AimLine::destroy()
{
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &solidVao);
    glDeleteBuffers(1, &solidVbo);
    glDeleteVertexArrays(1, &dashedVao);
    glDeleteBuffers(1, &dashedVbo);
    solidVertCount = 0;
    dashedVertCount = 0;
    solidCapFloats = 0;
    dashedCapFloats = 0;
}
