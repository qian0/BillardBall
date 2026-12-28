#include "TableScene.hpp"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Table.hpp"

static const glm::vec3 kFeltColor    = {0.08f, 0.38f, 0.08f};
static const glm::vec3 kCushionColor = {0.28f, 0.14f, 0.06f}; // matte hardwood rail

static void uploadPocketUniforms(const Shader &shader)
{
    shader.setFloat("uPocketR", Table::kPocketR);
    shader.setFloat("uBallR", Table::kBallR);
    float pockets[12];
    for (int i = 0; i < 6; ++i) {
        pockets[i * 2 + 0] = Table::kPockets[i].x;
        pockets[i * 2 + 1] = Table::kPockets[i].z;
    }
    GLint loc = glGetUniformLocation(shader.id, "uPockets");
    if (loc >= 0) {
        glUniform2fv(loc, 6, pockets);
    }
}

static void drawTableGeometry(const TableScene &s, Shader &shader,
                              const glm::mat4 &view, const glm::mat4 &projection,
                              const glm::vec3 &lightDir)
{
    shader.setMat4("uView", view);
    shader.setMat4("uProjection", projection);
    shader.setVec3("uLightDir", lightDir);

    // Felt surface
    shader.setInt("uIsSurface", 1);
    shader.setVec3("uColor", kFeltColor);
    shader.setMat4("uModel", glm::mat4(1.0f));
    s.surface.draw();

    // Four cushions: long ones run along X, short ones along Z
    const float cushionY      = Table::kCushionH / 2.0f;
    const float longCushionZ  = Table::kWidth  / 2.0f - Table::kCushionT / 2.0f;
    const float shortCushionX = Table::kLength / 2.0f - Table::kCushionT / 2.0f;

    shader.setInt("uIsSurface", 0);
    shader.setVec3("uColor", kCushionColor);

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, cushionY, -longCushionZ)));
    s.longCushion.draw();

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, cushionY,  longCushionZ)));
    s.longCushion.draw();

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-shortCushionX, cushionY, 0.0f)));
    s.shortCushion.draw();

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( shortCushionX, cushionY, 0.0f)));
    s.shortCushion.draw();
}

// Creates the table surface and cushion meshes from Table constants.
TableScene TableScene::create()
{
    TableScene s;
    s.surface      = Mesh::quad(Table::kLength / 2.0f, Table::kWidth / 2.0f);
    s.longCushion  = Mesh::box(Table::kLength / 2.0f, Table::kCushionH / 2.0f, Table::kCushionT / 2.0f);
    s.shortCushion = Mesh::box(Table::kCushionT / 2.0f, Table::kCushionH / 2.0f, Table::kWidth / 2.0f);
    return s;
}

// Draws the table surface and four cushions using the flat shader.
void TableScene::draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
                      const glm::vec3 &lightDir) const
{
    shader.use();
    shader.setInt("uHasBalls", 0);
    uploadPocketUniforms(shader);
    drawTableGeometry(*this, shader, view, projection, lightDir);
}

// Draws the table surface with pockets and soft blob shadows under active balls.
void TableScene::draw(Shader &shader, const glm::mat4 &view, const glm::mat4 &projection,
                      const glm::vec3 &lightDir, const std::array<BallState, 16> &balls) const
{
    shader.use();
    shader.setInt("uHasBalls", 1);
    uploadPocketUniforms(shader);

    float posData[16 * 3];
    for (int i = 0; i < 16; ++i) {
        posData[i * 3 + 0] = balls[i].pos.x;
        posData[i * 3 + 1] = balls[i].pocketed ? -1.0f : balls[i].pos.y;
        posData[i * 3 + 2] = balls[i].pos.z;
    }
    GLint loc = glGetUniformLocation(shader.id, "uBallPos");
    if (loc >= 0) {
        glUniform3fv(loc, 16, posData);
    }

    drawTableGeometry(*this, shader, view, projection, lightDir);
}

// Releases all GPU resources.
void TableScene::destroy()
{
    surface.destroy();
    longCushion.destroy();
    shortCushion.destroy();
}
