#include "CueHitOverlay.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <vector>

namespace {

struct OverlayVertex
{
    float x, y;
    float u, v;
};

static void pushQuad(std::vector<OverlayVertex> &verts,
                     float x0, float y0, float x1, float y1)
{
    verts.push_back({x0, y0, 0.0f, 0.0f});
    verts.push_back({x1, y0, 1.0f, 0.0f});
    verts.push_back({x1, y1, 1.0f, 1.0f});

    verts.push_back({x0, y0, 0.0f, 0.0f});
    verts.push_back({x1, y1, 1.0f, 1.0f});
    verts.push_back({x0, y1, 0.0f, 1.0f});
}

static void pushCircle(std::vector<OverlayVertex> &verts,
                       float cx, float cy, float radius, int segments)
{
    const float step = glm::two_pi<float>() / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        verts.push_back({cx, cy, 0.5f, 0.5f});
        verts.push_back({cx + std::cos(a0) * radius, cy + std::sin(a0) * radius, 0.0f, 0.0f});
        verts.push_back({cx + std::cos(a1) * radius, cy + std::sin(a1) * radius, 0.0f, 0.0f});
    }
}

static void pushRing(std::vector<OverlayVertex> &verts,
                     float cx, float cy, float innerR, float outerR, int segments)
{
    const float step = glm::two_pi<float>() / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = step * static_cast<float>(i);
        const float a1 = step * static_cast<float>(i + 1);
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);

        const float ix0 = cx + c0 * innerR, iy0 = cy + s0 * innerR;
        const float ox0 = cx + c0 * outerR, oy0 = cy + s0 * outerR;
        const float ix1 = cx + c1 * innerR, iy1 = cy + s1 * innerR;
        const float ox1 = cx + c1 * outerR, oy1 = cy + s1 * outerR;

        verts.push_back({ix0, iy0, 0.0f, 0.0f});
        verts.push_back({ox0, oy0, 0.0f, 0.0f});
        verts.push_back({ox1, oy1, 0.0f, 0.0f});

        verts.push_back({ix0, iy0, 0.0f, 0.0f});
        verts.push_back({ox1, oy1, 0.0f, 0.0f});
        verts.push_back({ix1, iy1, 0.0f, 0.0f});
    }
}

static void drawVertices(GLuint vbo, Shader &shader,
                         const std::vector<OverlayVertex> &verts,
                         const glm::vec3 &color, float alpha)
{
    if (verts.empty()) { return; }
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(verts.size() * sizeof(OverlayVertex)),
                 verts.data(), GL_DYNAMIC_DRAW);
    shader.setVec3("uColor", color);
    shader.setFloat("uAlpha", alpha);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
}

} // namespace

CueHitOverlay CueHitOverlay::create()
{
    CueHitOverlay ov;
    glGenVertexArrays(1, &ov.vao);
    glGenBuffers(1, &ov.vbo);
    glBindVertexArray(ov.vao);
    glBindBuffer(GL_ARRAY_BUFFER, ov.vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(2 * sizeof(float)));
    glBindVertexArray(0);
    ov.loaded = true;
    return ov;
}

void CueHitOverlay::draw(Shader &shader, int windowW, int windowH,
                         float spinSide, float spinTop) const
{
    if (!loaded || windowW <= 0 || windowH <= 0) {
        return;
    }

    // Clamp defensively to the unit disk so the dot never leaves the cue ball.
    float sx = spinSide;
    float sy = spinTop;
    const float spinLen = std::hypot(sx, sy);
    if (spinLen > 1.0f) {
        sx /= spinLen;
        sy /= spinLen;
    }

    constexpr float kMargin = 20.0f;
    constexpr float kCardPad = 12.0f;
    constexpr float kBallRadius = 52.0f;
    constexpr float kDotRadius = 6.5f;
    constexpr float kBorder = 1.5f;
    constexpr int kBallSegments = 64;
    constexpr int kDotSegments = 32;

    const float cardSize = (kBallRadius + kCardPad) * 2.0f;
    const float cardX = static_cast<float>(windowW) - kMargin - cardSize;
    const float cardY = kMargin;
    const float cx = cardX + cardSize * 0.5f;
    const float cy = cardY + cardSize * 0.5f;
    const float maxDotRadius = kBallRadius - kDotRadius - 2.0f;

    // Save GL state we modify.
    const GLboolean prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean prevCullFace  = glIsEnabled(GL_CULL_FACE);
    const GLboolean prevBlend     = glIsEnabled(GL_BLEND);
    GLint prevSrcRGB = GL_ONE, prevDstRGB = GL_ZERO;
    GLint prevSrcA = GL_ONE, prevDstA = GL_ZERO;
    glGetIntegerv(GL_BLEND_SRC_RGB, &prevSrcRGB);
    glGetIntegerv(GL_BLEND_DST_RGB, &prevDstRGB);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &prevSrcA);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &prevDstA);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const glm::mat4 proj = glm::ortho(
        0.0f, static_cast<float>(windowW),
        static_cast<float>(windowH), 0.0f
    );

    shader.use();
    shader.setMat4("uProj", proj);
    shader.setInt("uUseTexture", 0);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 1. Subtle gold card border.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cardX - kBorder, cardY - kBorder,
                 cardX + cardSize + kBorder, cardY + cardSize + kBorder);
        drawVertices(vbo, shader, verts, glm::vec3(0.95f, 0.85f, 0.25f), 0.55f);
    }

    // 2. Dark translucent card backing matching HelpOverlay.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cardX, cardY, cardX + cardSize, cardY + cardSize);
        drawVertices(vbo, shader, verts, glm::vec3(0.06f, 0.08f, 0.11f), 0.78f);
    }

    // 3. White cue ball disk.
    {
        std::vector<OverlayVertex> verts;
        pushCircle(verts, cx, cy, kBallRadius, kBallSegments);
        drawVertices(vbo, shader, verts, glm::vec3(0.96f, 0.96f, 0.95f), 1.0f);
    }

    // 4. Subtle dark gray outline ring around the cue ball.
    {
        std::vector<OverlayVertex> verts;
        pushRing(verts, cx, cy, kBallRadius - 1.5f, kBallRadius + 0.5f, kBallSegments);
        drawVertices(vbo, shader, verts, glm::vec3(0.25f, 0.28f, 0.32f), 0.85f);
    }

    // 5. Subtle thin center crosshairs (center = no spin).
    {
        constexpr float kHalfThick = 0.75f;
        const float span = kBallRadius - 6.0f;
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cx - span, cy - kHalfThick, cx + span, cy + kHalfThick);
        pushQuad(verts, cx - kHalfThick, cy - span, cx + kHalfThick, cy + span);
        drawVertices(vbo, shader, verts, glm::vec3(0.45f, 0.48f, 0.52f), 0.50f);
    }

    // 6. Red cue tip hit-point dot.
    {
        const float dotX = cx + sx * maxDotRadius;
        const float dotY = cy - sy * maxDotRadius;
        std::vector<OverlayVertex> verts;
        pushCircle(verts, dotX, dotY, kDotRadius, kDotSegments);
        drawVertices(vbo, shader, verts, glm::vec3(0.90f, 0.16f, 0.16f), 1.0f);
    }

    glBindVertexArray(0);

    // Restore GL state.
    glBlendFuncSeparate(prevSrcRGB, prevDstRGB, prevSrcA, prevDstA);
    if (prevBlend)     { glEnable(GL_BLEND); }     else { glDisable(GL_BLEND); }
    if (prevCullFace)  { glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); }
    if (prevDepthTest) { glEnable(GL_DEPTH_TEST); } else { glDisable(GL_DEPTH_TEST); }
}

void CueHitOverlay::drawPowerBar(Shader &shader, int windowW, int windowH,
                                 float power, float /*minPower*/, float maxPower) const
{
    if (!loaded || windowW <= 0 || windowH <= 0 || maxPower <= 0.0f) {
        return;
    }

    constexpr float kMargin = 20.0f;
    constexpr float kCardPad = 12.0f;
    constexpr float kBallRadius = 52.0f;
    constexpr float kCardSize = (kBallRadius + kCardPad) * 2.0f;
    constexpr float kBorder = 1.5f;
    constexpr float kBarGap = 14.0f;
    constexpr float kBarW = 28.0f;
    constexpr float kBarH = 190.0f;
    constexpr float kInnerPad = 3.0f;

    const float barX = static_cast<float>(windowW) - kMargin - kBarW;
    const float barY = kMargin + kCardSize + kBarGap;

    const float t = glm::clamp(power / maxPower, 0.0f, 1.0f);

    // Smooth color ramp: green -> yellow -> orange/red.
    glm::vec3 fillColor;
    if (t < 0.5f) {
        const float u = t * 2.0f;
        fillColor = glm::mix(glm::vec3(0.20f, 0.85f, 0.35f),
                             glm::vec3(0.95f, 0.85f, 0.20f), u);
    } else {
        const float u = (t - 0.5f) * 2.0f;
        fillColor = glm::mix(glm::vec3(0.95f, 0.85f, 0.20f),
                             glm::vec3(0.95f, 0.22f, 0.18f), u);
    }

    // Save GL state we modify.
    const GLboolean prevDepthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean prevCullFace  = glIsEnabled(GL_CULL_FACE);
    const GLboolean prevBlend     = glIsEnabled(GL_BLEND);
    GLint prevSrcRGB = GL_ONE, prevDstRGB = GL_ZERO;
    GLint prevSrcA = GL_ONE, prevDstA = GL_ZERO;
    glGetIntegerv(GL_BLEND_SRC_RGB, &prevSrcRGB);
    glGetIntegerv(GL_BLEND_DST_RGB, &prevDstRGB);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &prevSrcA);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &prevDstA);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const glm::mat4 proj = glm::ortho(
        0.0f, static_cast<float>(windowW),
        static_cast<float>(windowH), 0.0f
    );

    shader.use();
    shader.setMat4("uProj", proj);
    shader.setInt("uUseTexture", 0);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 1. Subtle gold border.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, barX - kBorder, barY - kBorder,
                 barX + kBarW + kBorder, barY + kBarH + kBorder);
        drawVertices(vbo, shader, verts, glm::vec3(0.95f, 0.85f, 0.25f), 0.55f);
    }

    // 2. Dark translucent backing matching HelpOverlay / CueHitOverlay.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, barX, barY, barX + kBarW, barY + kBarH);
        drawVertices(vbo, shader, verts, glm::vec3(0.06f, 0.08f, 0.11f), 0.78f);
    }

    // 3. Bottom-to-top power fill.
    const float innerW = kBarW - kInnerPad * 2.0f;
    const float innerH = kBarH - kInnerPad * 2.0f;
    const float fillH = innerH * t;
    if (fillH > 0.5f) {
        std::vector<OverlayVertex> verts;
        const float x0 = barX + kInnerPad;
        const float x1 = x0 + innerW;
        const float y1 = barY + kBarH - kInnerPad;
        const float y0 = y1 - fillH;
        pushQuad(verts, x0, y0, x1, y1);
        drawVertices(vbo, shader, verts, fillColor, 0.92f);
    }

    // 4. Subtle quarter tick marks.
    {
        std::vector<OverlayVertex> verts;
        for (int i = 1; i <= 3; ++i) {
            const float ty = barY + kInnerPad + innerH * (static_cast<float>(i) * 0.25f);
            pushQuad(verts, barX + kInnerPad, ty - 0.5f,
                     barX + kBarW - kInnerPad, ty + 0.5f);
        }
        drawVertices(vbo, shader, verts, glm::vec3(0.95f, 0.96f, 0.98f), 0.25f);
    }

    glBindVertexArray(0);

    // Restore GL state.
    glBlendFuncSeparate(prevSrcRGB, prevDstRGB, prevSrcA, prevDstA);
    if (prevBlend)     { glEnable(GL_BLEND); }     else { glDisable(GL_BLEND); }
    if (prevCullFace)  { glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); }
    if (prevDepthTest) { glEnable(GL_DEPTH_TEST); } else { glDisable(GL_DEPTH_TEST); }
}

void CueHitOverlay::destroy()
{
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }
    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }
    loaded = false;
}
