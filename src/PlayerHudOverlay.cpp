// Note: STB_TRUETYPE_IMPLEMENTATION is already defined in src/BallTexture.cpp.
// Do NOT redefine it here to avoid duplicate symbol linker errors.
#include "stb/stb_truetype.h"

#include "PlayerHudOverlay.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct OverlayVertex
{
    float x, y;
    float u, v;
};

static std::vector<unsigned char> readFontFile(const std::string &path)
{
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f.is_open()) {
        return {};
    }
    const auto size = f.tellg();
    if (size <= 0) {
        return {};
    }
    f.seekg(0);
    std::vector<unsigned char> buf(static_cast<size_t>(size));
    f.read(reinterpret_cast<char *>(buf.data()), size);
    return buf;
}

static void pushQuad(std::vector<OverlayVertex> &verts,
                     float x0, float y0, float x1, float y1,
                     float u0 = 0.0f, float v0 = 0.0f,
                     float u1 = 1.0f, float v1 = 1.0f)
{
    verts.push_back({x0, y0, u0, v0});
    verts.push_back({x1, y0, u1, v0});
    verts.push_back({x1, y1, u1, v1});

    verts.push_back({x0, y0, u0, v0});
    verts.push_back({x1, y1, u1, v1});
    verts.push_back({x0, y1, u0, v1});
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

// Pushes a horizontal band clipped strictly inside a circle of radius `radius`
// centered at (cx, cy). Uses exact chord endpoints along the circle perimeter.
static void pushCircleHorizontalBand(std::vector<OverlayVertex> &verts,
                                     float cx, float cy, float radius,
                                     float halfBandHeight, int arcSegments)
{
    const float clampedH = std::min(halfBandHeight, radius);
    const float theta = std::asin(clampedH / radius);

    // Build perimeter loop: right arc (-theta -> +theta), then left arc (pi - theta -> pi + theta).
    std::vector<glm::vec2> pts;
    pts.reserve(static_cast<size_t>(arcSegments + 1) * 2);

    for (int i = 0; i <= arcSegments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(arcSegments);
        const float a = -theta + t * (2.0f * theta);
        pts.emplace_back(cx + std::cos(a) * radius, cy + std::sin(a) * radius);
    }
    for (int i = 0; i <= arcSegments; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(arcSegments);
        const float a = (glm::pi<float>() - theta) + t * (2.0f * theta);
        pts.emplace_back(cx + std::cos(a) * radius, cy + std::sin(a) * radius);
    }

    const size_t n = pts.size();
    for (size_t i = 0; i < n; ++i) {
        const glm::vec2 &p0 = pts[i];
        const glm::vec2 &p1 = pts[(i + 1) % n];
        verts.push_back({cx, cy, 0.5f, 0.5f});
        verts.push_back({p0.x, p0.y, 0.0f, 0.0f});
        verts.push_back({p1.x, p1.y, 0.0f, 0.0f});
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

static float measureText(const stbtt_bakedchar *chars, const char *text, float scale)
{
    float w = 0.0f;
    for (const char *p = text; *p; ++p) {
        const int c = static_cast<unsigned char>(*p);
        if (c < PlayerHudOverlay::kFirstChar || c >= PlayerHudOverlay::kFirstChar + PlayerHudOverlay::kCharCount) {
            continue;
        }
        w += chars[c - PlayerHudOverlay::kFirstChar].xadvance * scale;
    }
    return w;
}

static void appendTextQuads(std::vector<OverlayVertex> &verts,
                            const stbtt_bakedchar *chars,
                            const char *text,
                            float startX, float baselineY, float scale)
{
    float penX = startX;
    for (const char *p = text; *p; ++p) {
        const int c = static_cast<unsigned char>(*p);
        if (c < PlayerHudOverlay::kFirstChar || c >= PlayerHudOverlay::kFirstChar + PlayerHudOverlay::kCharCount) {
            continue;
        }
        const stbtt_bakedchar &b = chars[c - PlayerHudOverlay::kFirstChar];

        const float x0 = penX + b.xoff * scale;
        const float y0 = baselineY + b.yoff * scale;
        const float x1 = x0 + static_cast<float>(b.x1 - b.x0) * scale;
        const float y1 = y0 + static_cast<float>(b.y1 - b.y0) * scale;

        const float u0 = static_cast<float>(b.x0) / PlayerHudOverlay::kAtlasW;
        const float v0 = static_cast<float>(b.y0) / PlayerHudOverlay::kAtlasH;
        const float u1 = static_cast<float>(b.x1) / PlayerHudOverlay::kAtlasW;
        const float v1 = static_cast<float>(b.y1) / PlayerHudOverlay::kAtlasH;

        pushQuad(verts, x0, y0, x1, y1, u0, v0, u1, v1);
        penX += b.xadvance * scale;
    }
}

// Appends a single glyph centered visually (using its baked bitmap bounding box)
// around (cx, cy).
static void appendCenteredGlyph(std::vector<OverlayVertex> &verts,
                                const stbtt_bakedchar *chars,
                                char ch, float cx, float cy, float scale)
{
    const int c = static_cast<unsigned char>(ch);
    if (c < PlayerHudOverlay::kFirstChar || c >= PlayerHudOverlay::kFirstChar + PlayerHudOverlay::kCharCount) {
        return;
    }
    const stbtt_bakedchar &b = chars[c - PlayerHudOverlay::kFirstChar];
    const float gw = static_cast<float>(b.x1 - b.x0) * scale;
    const float gh = static_cast<float>(b.y1 - b.y0) * scale;
    const float x0 = cx - gw * 0.5f;
    const float y0 = cy - gh * 0.5f;
    const float x1 = x0 + gw;
    const float y1 = y0 + gh;

    const float u0 = static_cast<float>(b.x0) / PlayerHudOverlay::kAtlasW;
    const float v0 = static_cast<float>(b.y0) / PlayerHudOverlay::kAtlasH;
    const float u1 = static_cast<float>(b.x1) / PlayerHudOverlay::kAtlasW;
    const float v1 = static_cast<float>(b.y1) / PlayerHudOverlay::kAtlasH;

    pushQuad(verts, x0, y0, x1, y1, u0, v0, u1, v1);
}

} // namespace

PlayerHudOverlay PlayerHudOverlay::create(const std::string &fontPath)
{
    PlayerHudOverlay ov;

    glGenVertexArrays(1, &ov.vao);
    glGenBuffers(1, &ov.vbo);
    glBindVertexArray(ov.vao);
    glBindBuffer(GL_ARRAY_BUFFER, ov.vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(2 * sizeof(float)));
    glBindVertexArray(0);

    auto fontData = readFontFile(fontPath);
    if (fontData.empty()) {
        std::cerr << "[PlayerHudOverlay] Warning: failed to open font: " << fontPath << '\n';
        return ov;
    }

    auto *chars = new stbtt_bakedchar[kCharCount];
    std::vector<unsigned char> bitmap(kAtlasW * kAtlasH, 0);

    const int res = stbtt_BakeFontBitmap(
        fontData.data(), 0,
        kFontPixelHeight,
        bitmap.data(), kAtlasW, kAtlasH,
        kFirstChar, kCharCount,
        chars
    );
    if (res <= 0) {
        std::cerr << "[PlayerHudOverlay] Warning: stbtt_BakeFontBitmap failed (returned " << res
                  << ") for font: " << fontPath << '\n';
        delete[] chars;
        return ov;
    }

    ov.bakedChars = chars;

    GLint prevUnpack = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpack);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glGenTextures(1, &ov.fontTex);
    glBindTexture(GL_TEXTURE_2D, ov.fontTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, kAtlasW, kAtlasH, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpack);

    ov.loaded = true;
    return ov;
}

void PlayerHudOverlay::draw(Shader &shader, int windowW, int windowH,
                            const GameState &game, const Physics &physics) const
{
    if (!loaded || !bakedChars || windowW <= 0 || windowH <= 0) {
        return;
    }

    const auto *chars = static_cast<const stbtt_bakedchar *>(bakedChars);

    // Base unscaled layout dimensions; uniformly scaled down for small viewports.
    constexpr float kRawMargin = 20.0f;
    constexpr float kRawCardW = 176.0f;
    constexpr float kRawPadX = 14.0f;
    constexpr float kRawPadY = 12.0f;
    constexpr float kRawRowH = 32.0f;
    constexpr float kRawRowGap = 4.0f;
    constexpr float kRawCardH = kRawPadY * 2.0f + kRawRowH * 2.0f + kRawRowGap;
    constexpr float kRawBorder = 1.5f;

    const float availW = std::max(1.0f, static_cast<float>(windowW) - kRawMargin * 2.0f);
    const float availH = std::max(1.0f, static_cast<float>(windowH) - kRawMargin * 2.0f);
    const float s = std::min(1.0f, std::min(availW / kRawCardW, availH / kRawCardH));

    const float margin = kRawMargin * s;
    const float cardX = margin;
    const float cardY = margin;
    const float cardW = kRawCardW * s;
    const float cardH = kRawCardH * s;
    const float border = std::max(1.0f, kRawBorder * s);

    const float padX = kRawPadX * s;
    const float padY = kRawPadY * s;
    const float rowH = kRawRowH * s;
    const float rowGap = kRawRowGap * s;

    const float turnCx = cardX + padX + 9.0f * s;
    const float turnR = 7.0f * s;
    const float nameX = turnCx + 19.0f * s;
    const float patternCx = nameX + 52.0f * s;
    const float patternR = 9.0f * s;
    const float countCx = cardX + cardW - padX - 13.0f * s;
    const float eightR = 9.5f * s;
    const float eightInnerR = 4.6f * s;

    const float textScale = 0.85f * s;
    const float countScale = 0.85f * s;
    const float eightTextScale = 0.40f * s;

    constexpr int kSegments = 32;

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
    shader.setInt("uTexture", 0);
    shader.setInt("uUseTexture", 0);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 1. Subtle gold card border.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cardX - border, cardY - border,
                 cardX + cardW + border, cardY + cardH + border);
        drawVertices(vbo, shader, verts, glm::vec3(0.95f, 0.85f, 0.25f), 0.55f);
    }

    // 2. Dark translucent card backing matching HelpOverlay / CueHitOverlay.
    {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cardX, cardY, cardX + cardW, cardY + cardH);
        drawVertices(vbo, shader, verts, glm::vec3(0.06f, 0.08f, 0.11f), 0.78f);
    }

    // 3. Subtle divider line between P1 and P2 rows.
    {
        const float divY = cardY + padY + rowH + rowGap * 0.5f;
        const float halfH = std::max(0.5f, 0.5f * s);
        std::vector<OverlayVertex> verts;
        pushQuad(verts, cardX + padX, divY - halfH, cardX + cardW - padX, divY + halfH);
        drawVertices(vbo, shader, verts, glm::vec3(0.95f, 0.85f, 0.25f), 0.22f);
    }

    // Draw vector geometry for each player row.
    const char *labels[2] = {"P1", "P2"};
    bool isHighlighted[2] = {false, false};
    int remaining[2] = {0, 0};

    for (int p = 0; p < 2; ++p) {
        const bool active = (game.phase != TurnPhase::GameOver && game.currentPlayer == p)
                         || (game.phase == TurnPhase::GameOver && game.winner == p);
        isHighlighted[p] = active;

        const float rowCy = cardY + padY + static_cast<float>(p) * (rowH + rowGap) + rowH * 0.5f;

        // Turn indicator (left white ball dot or faint hollow ring).
        if (active) {
            std::vector<OverlayVertex> dotVerts;
            pushCircle(dotVerts, turnCx, rowCy, turnR, kSegments);
            drawVertices(vbo, shader, dotVerts, glm::vec3(0.97f, 0.97f, 0.96f), 1.0f);

            std::vector<OverlayVertex> rimVerts;
            pushRing(rimVerts, turnCx, rowCy, turnR - 0.9f * s, turnR + 0.5f * s, kSegments);
            drawVertices(vbo, shader, rimVerts, glm::vec3(0.18f, 0.20f, 0.24f), 0.85f);
        } else {
            std::vector<OverlayVertex> ringVerts;
            pushRing(ringVerts, turnCx, rowCy, turnR - 1.1f * s, turnR, kSegments);
            drawVertices(vbo, shader, ringVerts, glm::vec3(0.55f, 0.58f, 0.64f), 0.28f);
        }

        const BallGroup group = game.groups[p];
        if (group == BallGroup::Unassigned) {
            continue;
        }

        // Ball pattern icon.
        if (group == BallGroup::Solids) {
            std::vector<OverlayVertex> diskVerts;
            pushCircle(diskVerts, patternCx, rowCy, patternR, kSegments);
            drawVertices(vbo, shader, diskVerts, glm::vec3(0.91f, 0.48f, 0.11f), 1.0f); // #e87a1c

            std::vector<OverlayVertex> rimVerts;
            pushRing(rimVerts, patternCx, rowCy, patternR - 0.8f * s, patternR + 0.5f * s, kSegments);
            drawVertices(vbo, shader, rimVerts, glm::vec3(0.30f, 0.14f, 0.04f), 0.85f);
        } else if (group == BallGroup::Stripes) {
            std::vector<OverlayVertex> baseVerts;
            pushCircle(baseVerts, patternCx, rowCy, patternR, kSegments);
            drawVertices(vbo, shader, baseVerts, glm::vec3(0.96f, 0.96f, 0.95f), 1.0f);

            std::vector<OverlayVertex> bandVerts;
            pushCircleHorizontalBand(bandVerts, patternCx, rowCy, patternR, patternR * 0.46f, 12);
            drawVertices(vbo, shader, bandVerts, glm::vec3(0.18f, 0.47f, 0.90f), 1.0f); // #2e78e6

            std::vector<OverlayVertex> rimVerts;
            pushRing(rimVerts, patternCx, rowCy, patternR - 0.8f * s, patternR + 0.5f * s, kSegments);
            drawVertices(vbo, shader, rimVerts, glm::vec3(0.20f, 0.24f, 0.30f), 0.85f);
        }

        // Remaining count or black 8-ball icon.
        remaining[p] = game.remainingInGroup(physics, group);
        if (remaining[p] == 0) {
            // Thin light outer outline so the black 8-ball pops on the dark card.
            std::vector<OverlayVertex> rimVerts;
            pushRing(rimVerts, countCx, rowCy, eightR - 0.5f * s, eightR + 1.0f * s, kSegments);
            drawVertices(vbo, shader, rimVerts, glm::vec3(0.86f, 0.88f, 0.92f), 0.90f);

            // Black 8-ball disk.
            std::vector<OverlayVertex> diskVerts;
            pushCircle(diskVerts, countCx, rowCy, eightR, kSegments);
            drawVertices(vbo, shader, diskVerts, glm::vec3(0.05f, 0.05f, 0.06f), 1.0f);

            // White inner circle for the "8".
            std::vector<OverlayVertex> innerVerts;
            pushCircle(innerVerts, countCx, rowCy, eightInnerR, kSegments);
            drawVertices(vbo, shader, innerVerts, glm::vec3(0.96f, 0.96f, 0.95f), 1.0f);
        }
    }

    // 4. Text quads.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    shader.setInt("uUseTexture", 1);

    for (int p = 0; p < 2; ++p) {
        const float rowCy = cardY + padY + static_cast<float>(p) * (rowH + rowGap) + rowH * 0.5f;
        const float baselineY = rowCy + (kFontPixelHeight * textScale) * 0.32f;
        const bool active = isHighlighted[p];

        const glm::vec3 nameColor = active
            ? glm::vec3(1.0f, 0.92f, 0.42f)
            : glm::vec3(0.68f, 0.72f, 0.78f);

        // Player label ("P1" / "P2").
        {
            std::vector<OverlayVertex> verts;
            appendTextQuads(verts, chars, labels[p], nameX, baselineY, textScale);
            drawVertices(vbo, shader, verts, nameColor, active ? 1.0f : 0.85f);
        }

        if (game.groups[p] == BallGroup::Unassigned) {
            continue;
        }

        if (remaining[p] > 0) {
            const std::string countStr = std::to_string(remaining[p]);
            const float countW = measureText(chars, countStr.c_str(), countScale);
            const float countBaselineY = rowCy + (kFontPixelHeight * countScale) * 0.32f;
            const glm::vec3 countColor = active
                ? glm::vec3(0.97f, 0.98f, 1.0f)
                : glm::vec3(0.70f, 0.74f, 0.80f);

            std::vector<OverlayVertex> verts;
            appendTextQuads(verts, chars, countStr.c_str(), countCx - countW * 0.5f, countBaselineY, countScale);
            drawVertices(vbo, shader, verts, countColor, active ? 1.0f : 0.88f);
        } else {
            // Centered dark "8" inside the black 8-ball icon's white inner circle.
            std::vector<OverlayVertex> verts;
            appendCenteredGlyph(verts, chars, '8', countCx, rowCy, eightTextScale);
            drawVertices(vbo, shader, verts, glm::vec3(0.06f, 0.06f, 0.08f), 1.0f);
        }
    }

    // 5. Centered top-middle winner banner on GameOver.
    if (game.phase == TurnPhase::GameOver && game.winner >= 0) {
        const std::string winText = "Player " + std::to_string(game.winner + 1) + " Wins!";
        const char *subText = "Press R to restart";

        constexpr float kRawWinTextScale = 1.15f;
        constexpr float kRawSubTextScale = 0.72f;
        constexpr float kRawWinPadX = 28.0f;
        constexpr float kRawWinPadY = 12.0f;
        constexpr float kRawWinGap = 6.0f;
        constexpr float kRawWinBorder = 2.0f;

        const float rawWinW = measureText(chars, winText.c_str(), kRawWinTextScale);
        const float rawSubW = measureText(chars, subText, kRawSubTextScale);
        const float rawWinH = kFontPixelHeight * kRawWinTextScale;
        const float rawSubH = kFontPixelHeight * kRawSubTextScale;

        const float rawBannerW = std::max(rawWinW, rawSubW) + kRawWinPadX * 2.0f;
        const float rawBannerH = kRawWinPadY * 2.0f + rawWinH * 0.82f + kRawWinGap + rawSubH * 0.82f;

        const float winAvailW = std::max(1.0f, static_cast<float>(windowW) - kRawMargin * 2.0f);
        const float winAvailH = std::max(1.0f, static_cast<float>(windowH) - kRawMargin * 2.0f);
        const float bs = std::min(1.0f, std::min(winAvailW / rawBannerW, winAvailH / rawBannerH));

        const float bannerW = rawBannerW * bs;
        const float bannerH = rawBannerH * bs;
        const float bannerX = (static_cast<float>(windowW) - bannerW) * 0.5f;
        const float bannerY = kRawMargin * bs;
        const float bBorder = std::max(1.0f, kRawWinBorder * bs);

        const float winTextScale = kRawWinTextScale * bs;
        const float subTextScale = kRawSubTextScale * bs;
        const float winW = rawWinW * bs;
        const float subW = rawSubW * bs;

        // Solid card geometry (bright gold border + dark translucent backing).
        shader.setInt("uUseTexture", 0);
        {
            std::vector<OverlayVertex> verts;
            pushQuad(verts, bannerX - bBorder, bannerY - bBorder,
                     bannerX + bannerW + bBorder, bannerY + bannerH + bBorder);
            drawVertices(vbo, shader, verts, glm::vec3(1.0f, 0.90f, 0.30f), 0.80f);
        }
        {
            std::vector<OverlayVertex> verts;
            pushQuad(verts, bannerX, bannerY, bannerX + bannerW, bannerY + bannerH);
            drawVertices(vbo, shader, verts, glm::vec3(0.06f, 0.08f, 0.11f), 0.86f);
        }

        // Banner text.
        shader.setInt("uUseTexture", 1);
        const float bannerCx = bannerX + bannerW * 0.5f;
        const float winBaselineY = bannerY + kRawWinPadY * bs + (rawWinH * 0.78f) * bs;
        const float subBaselineY = winBaselineY + (kRawWinGap + rawSubH * 0.82f) * bs;

        {
            std::vector<OverlayVertex> verts;
            appendTextQuads(verts, chars, winText.c_str(), bannerCx - winW * 0.5f, winBaselineY, winTextScale);
            drawVertices(vbo, shader, verts, glm::vec3(1.0f, 0.92f, 0.40f), 1.0f);
        }
        {
            std::vector<OverlayVertex> verts;
            appendTextQuads(verts, chars, subText, bannerCx - subW * 0.5f, subBaselineY, subTextScale);
            drawVertices(vbo, shader, verts, glm::vec3(0.76f, 0.80f, 0.86f), 0.92f);
        }
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);

    // Restore GL state.
    glBlendFuncSeparate(prevSrcRGB, prevDstRGB, prevSrcA, prevDstA);
    if (prevBlend)     { glEnable(GL_BLEND); }     else { glDisable(GL_BLEND); }
    if (prevCullFace)  { glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); }
    if (prevDepthTest) { glEnable(GL_DEPTH_TEST); } else { glDisable(GL_DEPTH_TEST); }
}

void PlayerHudOverlay::destroy()
{
    if (fontTex != 0) {
        glDeleteTextures(1, &fontTex);
        fontTex = 0;
    }
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }
    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }
    if (bakedChars != nullptr) {
        delete[] static_cast<stbtt_bakedchar *>(bakedChars);
        bakedChars = nullptr;
    }
    loaded = false;
}
