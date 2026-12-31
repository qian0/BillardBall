#include "TableScene.hpp"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include "Table.hpp"

static const glm::vec3 kFeltColor      = {0.08f, 0.38f, 0.08f};
static const glm::vec3 kCushionColor   = {0.28f, 0.14f, 0.06f}; // matte hardwood rail
static const glm::vec3 kUnderSlabColor = {0.08f, 0.085f, 0.095f}; // dark slate bed backing
static const glm::vec3 kApronColor     = {0.22f, 0.105f, 0.045f}; // darker hardwood skirt
static const glm::vec3 kPocketBagColor = {0.14f, 0.085f, 0.055f}; // dark leather drop cup
static const glm::vec3 kCollarColor    = {0.42f, 0.30f, 0.14f};   // antique brass rim collar
static const glm::vec3 kLegColor       = {0.20f, 0.095f, 0.04f};  // rich walnut leg
static const glm::vec3 kFootPadColor   = {0.48f, 0.36f, 0.16f};   // brushed brass leveling foot

// Half-width of each pocket opening cut out of the cushion rails.
static constexpr float kPocketGap = Table::kPocketR * 1.05f;

// Underside structure dimensions relative to the felt plane (Y = 0).
// Every adjacent component is intentionally offset/inset to prevent z-fighting.
static constexpr float kUnderSlabTopY    = -0.03f;
static constexpr float kUnderSlabBottomY = -0.10f;

// Half-width of each pocket opening cut out of the apron skirt (clears both bag and brass collar).
static constexpr float kApronPocketGap = Table::kPocketR * 1.15f;

static constexpr float kApronTopY    = -0.006f;
static constexpr float kApronBottomY = -0.45f;
static constexpr float kApronT       =  0.16f;
static constexpr float kApronInset   =  0.01f; // slight rail overhang over the apron skirt

static constexpr float kPocketBagTopY    = -0.002f;
static constexpr float kPocketBagBottomY = -0.62f;
static constexpr float kPocketBagTopR    = Table::kPocketR * 1.02f;
static constexpr float kPocketBagBottomR = Table::kPocketR * 0.72f;
static constexpr int   kPocketSegments   = 24;

static constexpr float kCollarTopY    = -0.01f;
static constexpr float kCollarBottomY = -0.115f;
static constexpr float kCollarR       = Table::kPocketR * 1.10f;

static constexpr float kLegTopY    = -0.40f;
static constexpr float kLegBottomY = -2.30f;
static constexpr float kLegHalfW   =  0.19f;
static constexpr float kLegInsetX  =  0.65f;
static constexpr float kLegInsetZ  =  0.45f;

static constexpr float kFootPadTopY    = -2.295f;
static constexpr float kFootPadBottomY = -2.38f;
static constexpr float kFootPadHalfW   =  0.21f;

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

    // Six notched cushion rail segments leaving openings around all 6 pockets:
    //   north/south long rails: [-kLength/2 + gap, -gap] and [+gap, +kLength/2 - gap]
    //   west/east short rails:  [-kWidth/2 + gap, +kWidth/2 - gap]
    const float cushionY      = Table::kCushionH / 2.0f;
    const float longCushionZ  = Table::kWidth  / 2.0f + Table::kCushionT / 2.0f;
    const float longCushionX  = Table::kLength / 4.0f;
    const float shortCushionX = Table::kLength / 2.0f + Table::kCushionT / 2.0f;

    shader.setInt("uIsSurface", 0);
    shader.setVec3("uColor", kCushionColor);

    // North (-Z) rail segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longCushionX, cushionY, -longCushionZ)));
    s.longCushion.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longCushionX, cushionY, -longCushionZ)));
    s.longCushion.draw();

    // South (+Z) rail segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longCushionX, cushionY,  longCushionZ)));
    s.longCushion.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longCushionX, cushionY,  longCushionZ)));
    s.longCushion.draw();

    // West (-X) and East (+X) rail segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-shortCushionX, cushionY, 0.0f)));
    s.shortCushion.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( shortCushionX, cushionY, 0.0f)));
    s.shortCushion.draw();

    // Dark slate under-slab notched around all 6 pockets (zero intersection with bags/collars)
    const float underSlabY      = (kUnderSlabTopY + kUnderSlabBottomY) * 0.5f;
    const float apronOuterX     = Table::kLength * 0.5f + Table::kCushionT - kApronInset;
    const float apronOuterZ     = Table::kWidth  * 0.5f + Table::kCushionT - kApronInset;
    const float slabOuterX      = apronOuterX - kApronT * 0.5f;
    const float slabOuterZ      = apronOuterZ - kApronT * 0.5f;
    const float coreHalfX       = Table::kLength * 0.5f - kApronPocketGap;
    const float coreHalfZ       = Table::kWidth  * 0.5f - kApronPocketGap;
    const float longStripMidX   = (coreHalfX + kApronPocketGap) * 0.5f;
    const float longStripMidZ   = (slabOuterZ + coreHalfZ) * 0.5f;
    const float shortStripMidX  = (slabOuterX + coreHalfX) * 0.5f;

    shader.setVec3("uColor", kUnderSlabColor);
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, underSlabY, 0.0f)));
    s.underSlabCore.draw();

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longStripMidX, underSlabY, -longStripMidZ)));
    s.underSlabLongStrip.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longStripMidX, underSlabY, -longStripMidZ)));
    s.underSlabLongStrip.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longStripMidX, underSlabY,  longStripMidZ)));
    s.underSlabLongStrip.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longStripMidX, underSlabY,  longStripMidZ)));
    s.underSlabLongStrip.draw();

    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-shortStripMidX, underSlabY, 0.0f)));
    s.underSlabShortStrip.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( shortStripMidX, underSlabY, 0.0f)));
    s.underSlabShortStrip.draw();

    // Hardwood apron skirt notched around all 6 pockets so rails never slice into pocket bags/collars
    const float apronY      = (kApronTopY + kApronBottomY) * 0.5f;
    const float longApronX  = Table::kLength * 0.25f;
    shader.setVec3("uColor", kApronColor);

    // North (-Z) apron segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longApronX, apronY, -(apronOuterZ - kApronT * 0.5f))));
    s.longApron.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longApronX, apronY, -(apronOuterZ - kApronT * 0.5f))));
    s.longApron.draw();

    // South (+Z) apron segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-longApronX, apronY,  (apronOuterZ - kApronT * 0.5f))));
    s.longApron.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( longApronX, apronY,  (apronOuterZ - kApronT * 0.5f))));
    s.longApron.draw();

    // West (-X) and East (+X) apron segments
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(-(apronOuterX - kApronT * 0.5f), apronY, 0.0f)));
    s.shortApron.draw();
    shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3( (apronOuterX - kApronT * 0.5f), apronY, 0.0f)));
    s.shortApron.draw();

    // 6 tapered pocket drop bags and brass rim collars under every hole in Table::kPockets.
    // Disable face culling so the inside wall and bottom of each bag are visible through the holes.
    const float bagCenterY    = (kPocketBagTopY + kPocketBagBottomY) * 0.5f;
    const float collarCenterY = (kCollarTopY + kCollarBottomY) * 0.5f;
    const GLboolean wasCullEnabled = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);

    shader.setVec3("uColor", kPocketBagColor);
    for (const auto &p : Table::kPockets) {
        shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(p.x, bagCenterY, p.z)));
        s.pocketBag.draw();
    }

    shader.setVec3("uColor", kCollarColor);
    for (const auto &p : Table::kPockets) {
        shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(p.x, collarCenterY, p.z)));
        s.pocketCollar.draw();
    }

    if (wasCullEnabled) {
        glEnable(GL_CULL_FACE);
    }

    // 4 sturdy wooden corner legs with brushed brass leveling foot pads
    const float legX    = Table::kLength * 0.5f - kLegInsetX;
    const float legZ    = Table::kWidth  * 0.5f - kLegInsetZ;
    const float legY    = (kLegTopY + kLegBottomY) * 0.5f;
    const float footY   = (kFootPadTopY + kFootPadBottomY) * 0.5f;
    const glm::vec2 legPositions[4] = {
        {-legX, -legZ},
        { legX, -legZ},
        {-legX,  legZ},
        { legX,  legZ},
    };

    shader.setVec3("uColor", kLegColor);
    for (const auto &pos : legPositions) {
        shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(pos.x, legY, pos.y)));
        s.leg.draw();
    }

    shader.setVec3("uColor", kFootPadColor);
    for (const auto &pos : legPositions) {
        shader.setMat4("uModel", glm::translate(glm::mat4(1.0f), glm::vec3(pos.x, footY, pos.y)));
        s.footPad.draw();
    }
}

// Creates all table geometry meshes from Table constants.
TableScene TableScene::create()
{
    const float longHalfX  = (Table::kLength / 2.0f - 2.0f * kPocketGap) / 2.0f;
    const float shortHalfZ = Table::kWidth / 2.0f - kPocketGap;

    const float apronOuterHalfX = Table::kLength * 0.5f + Table::kCushionT - kApronInset;
    const float apronOuterHalfZ = Table::kWidth  * 0.5f + Table::kCushionT - kApronInset;
    // Embed under-slab outer edges mid-way into the apron thickness: no coplanar faces with
    // inner or outer apron walls, and notched around all 6 pockets so bags/collars stay clear.
    const float slabOuterX      = apronOuterHalfX - kApronT * 0.5f;
    const float slabOuterZ      = apronOuterHalfZ - kApronT * 0.5f;
    const float coreHalfX       = Table::kLength * 0.5f - kApronPocketGap;
    const float coreHalfZ       = Table::kWidth  * 0.5f - kApronPocketGap;
    const float longStripHalfX  = (coreHalfX - kApronPocketGap) * 0.5f;
    const float longStripHalfZ  = (slabOuterZ - coreHalfZ) * 0.5f;
    const float shortStripHalfX = (slabOuterX - coreHalfX) * 0.5f;
    const float underSlabHalfH  = (kUnderSlabTopY - kUnderSlabBottomY) * 0.5f;
    const float apronHalfH      = (kApronTopY - kApronBottomY) * 0.5f;
    const float bagHeight       = kPocketBagTopY - kPocketBagBottomY;
    const float collarHeight    = kCollarTopY - kCollarBottomY;
    const float legHalfH        = (kLegTopY - kLegBottomY) * 0.5f;
    const float footPadHalfH    = (kFootPadTopY - kFootPadBottomY) * 0.5f;

    const float longApronHalfX  = (Table::kLength * 0.5f - 2.0f * kApronPocketGap) * 0.5f;
    const float shortApronHalfZ = Table::kWidth * 0.5f - kApronPocketGap;

    TableScene s;
    s.surface             = Mesh::quad(Table::kLength / 2.0f, Table::kWidth / 2.0f);
    s.longCushion         = Mesh::box(longHalfX, Table::kCushionH / 2.0f, Table::kCushionT / 2.0f);
    s.shortCushion        = Mesh::box(Table::kCushionT / 2.0f, Table::kCushionH / 2.0f, shortHalfZ);
    s.underSlabCore       = Mesh::box(coreHalfX, underSlabHalfH, coreHalfZ);
    s.underSlabLongStrip  = Mesh::box(longStripHalfX, underSlabHalfH, longStripHalfZ);
    s.underSlabShortStrip = Mesh::box(shortStripHalfX, underSlabHalfH, coreHalfZ);
    s.longApron           = Mesh::box(longApronHalfX, apronHalfH, kApronT * 0.5f);
    s.shortApron          = Mesh::box(kApronT * 0.5f, apronHalfH, shortApronHalfZ);
    s.pocketBag    = Mesh::taperedCylinder(kPocketBagTopR, kPocketBagBottomR, bagHeight,
                                           kPocketSegments, false, true);
    s.pocketCollar = Mesh::taperedCylinder(kCollarR, kCollarR, collarHeight,
                                           kPocketSegments, false, true);
    s.leg          = Mesh::box(kLegHalfW, legHalfH, kLegHalfW);
    s.footPad      = Mesh::box(kFootPadHalfW, footPadHalfH, kFootPadHalfW);
    return s;
}

// Draws the table surface and six notched cushion rail segments using the flat shader.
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
    underSlabCore.destroy();
    underSlabLongStrip.destroy();
    underSlabShortStrip.destroy();
    longApron.destroy();
    shortApron.destroy();
    pocketBag.destroy();
    pocketCollar.destroy();
    leg.destroy();
    footPad.destroy();
}
