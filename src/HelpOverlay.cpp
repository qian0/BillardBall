// Note: STB_TRUETYPE_IMPLEMENTATION is already defined in src/BallTexture.cpp.
// Do NOT redefine it here to avoid duplicate symbol linker errors.
#include "stb/stb_truetype.h"

#include "HelpOverlay.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

struct OverlayVertex
{
    float x, y;
    float u, v;
};

struct HelpRow
{
    const char *key;
    const char *desc;
};

static constexpr HelpRow kHelpRows[] = {
    { "Mouse",                    "Aim cue ball" },
    { "LClick / Space",           "Shoot (or place cue ball)" },
    { "W / S  or  Shift+Scroll",  "Adjust power (0.5 - 10.0)" },
    { "Up / Down",                "Adjust spin (draw / follow, -100% to +100%)" },
    { "Right Drag",               "Orbit camera" },
    { "Middle / Shift+Right Drag","Pan camera" },
    { "Scroll",                   "Zoom camera" },
    { "R",                        "Restart rack" },
    { "D",                        "Toggle debug logging" },
    { "H",                        "Toggle help overlay" },
    { "Esc",                      "Quit" },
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
                     float u0, float v0, float u1, float v1)
{
    verts.push_back({x0, y0, u0, v0});
    verts.push_back({x1, y0, u1, v0});
    verts.push_back({x1, y1, u1, v1});

    verts.push_back({x0, y0, u0, v0});
    verts.push_back({x1, y1, u1, v1});
    verts.push_back({x0, y1, u0, v1});
}

static float measureText(const stbtt_bakedchar *chars, const char *text, float scale)
{
    float w = 0.0f;
    for (const char *p = text; *p; ++p) {
        const int c = static_cast<unsigned char>(*p);
        if (c < HelpOverlay::kFirstChar || c >= HelpOverlay::kFirstChar + HelpOverlay::kCharCount) {
            continue;
        }
        w += chars[c - HelpOverlay::kFirstChar].xadvance * scale;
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
        if (c < HelpOverlay::kFirstChar || c >= HelpOverlay::kFirstChar + HelpOverlay::kCharCount) {
            continue;
        }
        const stbtt_bakedchar &b = chars[c - HelpOverlay::kFirstChar];

        const float x0 = penX + b.xoff * scale;
        const float y0 = baselineY + b.yoff * scale;
        const float x1 = x0 + static_cast<float>(b.x1 - b.x0) * scale;
        const float y1 = y0 + static_cast<float>(b.y1 - b.y0) * scale;

        const float u0 = static_cast<float>(b.x0) / HelpOverlay::kAtlasW;
        const float v0 = static_cast<float>(b.y0) / HelpOverlay::kAtlasH;
        const float u1 = static_cast<float>(b.x1) / HelpOverlay::kAtlasW;
        const float v1 = static_cast<float>(b.y1) / HelpOverlay::kAtlasH;

        pushQuad(verts, x0, y0, x1, y1, u0, v0, u1, v1);
        penX += b.xadvance * scale;
    }
}

} // namespace

HelpOverlay HelpOverlay::create(const std::string &fontPath)
{
    HelpOverlay ov;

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
        std::cerr << "[HelpOverlay] Warning: failed to open font: " << fontPath << '\n';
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
        std::cerr << "[HelpOverlay] Warning: stbtt_BakeFontBitmap failed (returned " << res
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

void HelpOverlay::draw(Shader &shader, int windowW, int windowH) const
{
    if (!loaded || !bakedChars || windowW <= 0 || windowH <= 0) {
        return;
    }

    const auto *chars = static_cast<const stbtt_bakedchar *>(bakedChars);

    // Measure layout at unscaled size, then uniformly scale down if needed so the
    // panel and text always fit cleanly inside the viewport (even when very small).
    constexpr size_t kRowCount = sizeof(kHelpRows) / sizeof(kHelpRows[0]);
    const float rawTextScale = 0.90f;
    float rawMaxKeyW = 0.0f;
    float rawMaxDescW = 0.0f;
    for (size_t i = 0; i < kRowCount; ++i) {
        rawMaxKeyW = std::max(rawMaxKeyW, measureText(chars, kHelpRows[i].key, rawTextScale));
        rawMaxDescW = std::max(rawMaxDescW, measureText(chars, kHelpRows[i].desc, rawTextScale));
    }

    const float rawPadX = 28.0f;
    const float rawPadY = 22.0f;
    const float rawColGap = 32.0f;
    const float rawRowH = 26.0f * rawTextScale;
    const float rawHeaderH = 38.0f;
    const float rawFooterH = 28.0f;

    const float rawPanelW = rawPadX * 2.0f + rawMaxKeyW + rawColGap + rawMaxDescW;
    const float rawPanelH = rawPadY * 2.0f + rawHeaderH + kRowCount * rawRowH + rawFooterH;

    const float availW = std::max(1.0f, static_cast<float>(windowW) - 16.0f);
    const float availH = std::max(1.0f, static_cast<float>(windowH) - 16.0f);
    const float baseScale = std::min(1.0f, std::min(availW / rawPanelW, availH / rawPanelH));
    const float textScale = rawTextScale * baseScale;
    const float titleScale = textScale * 1.30f;

    const float maxKeyW = rawMaxKeyW * baseScale;
    const float padX = rawPadX * baseScale;
    const float padY = rawPadY * baseScale;
    const float colGap = rawColGap * baseScale;
    const float rowH = rawRowH * baseScale;
    const float headerH = rawHeaderH * baseScale;

    const float panelW = rawPanelW * baseScale;
    const float panelH = rawPanelH * baseScale;
    const float panelX = (windowW - panelW) * 0.5f;
    const float panelY = (windowH - panelH) * 0.5f;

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

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // 1. Subtle outer border (gold accent).
    {
        const float b = 2.0f;
        std::vector<OverlayVertex> borderVerts;
        pushQuad(borderVerts, panelX - b, panelY - b, panelX + panelW + b, panelY + panelH + b, 0, 0, 1, 1);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(borderVerts.size() * sizeof(OverlayVertex)),
                     borderVerts.data(), GL_DYNAMIC_DRAW);
        shader.setInt("uUseTexture", 0);
        shader.setVec3("uColor", glm::vec3(0.95f, 0.85f, 0.25f));
        shader.setFloat("uAlpha", 0.55f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(borderVerts.size()));
    }

    // 2. Semi-transparent dark panel background.
    {
        std::vector<OverlayVertex> bgVerts;
        pushQuad(bgVerts, panelX, panelY, panelX + panelW, panelY + panelH, 0, 0, 1, 1);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(bgVerts.size() * sizeof(OverlayVertex)),
                     bgVerts.data(), GL_DYNAMIC_DRAW);
        shader.setInt("uUseTexture", 0);
        shader.setVec3("uColor", glm::vec3(0.06f, 0.08f, 0.11f));
        shader.setFloat("uAlpha", 0.86f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(bgVerts.size()));
    }

    // 3. Divider line under title.
    {
        const float divY = panelY + padY + headerH - 8.0f * baseScale;
        std::vector<OverlayVertex> divVerts;
        pushQuad(divVerts, panelX + padX, divY, panelX + panelW - padX, divY + 1.5f, 0, 0, 1, 1);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(divVerts.size() * sizeof(OverlayVertex)),
                     divVerts.data(), GL_DYNAMIC_DRAW);
        shader.setInt("uUseTexture", 0);
        shader.setVec3("uColor", glm::vec3(0.95f, 0.85f, 0.25f));
        shader.setFloat("uAlpha", 0.45f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(divVerts.size()));
    }

    // 4. Text quads batched by color.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    shader.setInt("uUseTexture", 1);

    // 4a. Title & key bindings (warm light gold).
    {
        std::vector<OverlayVertex> keyVerts;
        const char *title = "CONTROLS";
        const float titleW = measureText(chars, title, titleScale);
        appendTextQuads(keyVerts, chars, title,
                        panelX + (panelW - titleW) * 0.5f,
                        panelY + padY + 20.0f * baseScale,
                        titleScale);

        const float firstRowY = panelY + padY + headerH + 18.0f * baseScale;
        for (size_t i = 0; i < kRowCount; ++i) {
            appendTextQuads(keyVerts, chars, kHelpRows[i].key,
                            panelX + padX,
                            firstRowY + i * rowH,
                            textScale);
        }

        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(keyVerts.size() * sizeof(OverlayVertex)),
                     keyVerts.data(), GL_DYNAMIC_DRAW);
        shader.setVec3("uColor", glm::vec3(1.0f, 0.90f, 0.35f));
        shader.setFloat("uAlpha", 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(keyVerts.size()));
    }

    // 4b. Descriptions (crisp off-white).
    {
        std::vector<OverlayVertex> descVerts;
        const float descX = panelX + padX + maxKeyW + colGap;
        const float firstRowY = panelY + padY + headerH + 18.0f * baseScale;
        for (size_t i = 0; i < kRowCount; ++i) {
            appendTextQuads(descVerts, chars, kHelpRows[i].desc,
                            descX,
                            firstRowY + i * rowH,
                            textScale);
        }

        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(descVerts.size() * sizeof(OverlayVertex)),
                     descVerts.data(), GL_DYNAMIC_DRAW);
        shader.setVec3("uColor", glm::vec3(0.95f, 0.96f, 0.98f));
        shader.setFloat("uAlpha", 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(descVerts.size()));
    }

    // 4c. Footer hint (muted gray-white).
    {
        std::vector<OverlayVertex> footVerts;
        const char *hint = "Press H to close";
        const float hintScale = textScale * 0.85f;
        const float hintW = measureText(chars, hint, hintScale);
        const float footY = panelY + panelH - padY + 2.0f * baseScale;
        appendTextQuads(footVerts, chars, hint,
                        panelX + (panelW - hintW) * 0.5f,
                        footY,
                        hintScale);

        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(footVerts.size() * sizeof(OverlayVertex)),
                     footVerts.data(), GL_DYNAMIC_DRAW);
        shader.setVec3("uColor", glm::vec3(0.72f, 0.76f, 0.82f));
        shader.setFloat("uAlpha", 0.95f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(footVerts.size()));
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);

    // Restore GL state.
    glBlendFuncSeparate(prevSrcRGB, prevDstRGB, prevSrcA, prevDstA);
    if (prevBlend)     { glEnable(GL_BLEND); }     else { glDisable(GL_BLEND); }
    if (prevCullFace)  { glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); }
    if (prevDepthTest) { glEnable(GL_DEPTH_TEST); } else { glDisable(GL_DEPTH_TEST); }
}

ExitDialogLayout HelpOverlay::exitDialogLayout(int windowW, int windowH) const
{
    ExitDialogLayout lay;
    if (windowW <= 0 || windowH <= 0) {
        return lay;
    }

    const float rawTextScale = 0.95f;
    const float rawTitleScale = rawTextScale * 1.25f;

    float rawTitleW = 140.0f;
    if (bakedChars) {
        const auto *chars = static_cast<const stbtt_bakedchar *>(bakedChars);
        rawTitleW = std::max(rawTitleW, measureText(chars, "Exit game?", rawTitleScale));
    }

    const float rawPadX = 36.0f;
    const float rawPadY = 26.0f;
    const float rawBtnW = 104.0f;
    const float rawBtnH = 38.0f;
    const float rawBtnGap = 24.0f;
    const float rawTitleH = 36.0f;
    const float rawRowGap = 22.0f;

    const float rawBtnRowW = rawBtnW * 2.0f + rawBtnGap;
    const float rawPanelW = rawPadX * 2.0f + std::max(rawTitleW, rawBtnRowW);
    const float rawPanelH = rawPadY * 2.0f + rawTitleH + rawRowGap + rawBtnH;

    const float availW = std::max(1.0f, static_cast<float>(windowW) - 16.0f);
    const float availH = std::max(1.0f, static_cast<float>(windowH) - 16.0f);
    const float s = std::min(1.0f, std::min(availW / rawPanelW, availH / rawPanelH));

    lay.baseScale = s;
    lay.textScale = rawTextScale * s;
    lay.titleScale = rawTitleScale * s;
    lay.panelW = rawPanelW * s;
    lay.panelH = rawPanelH * s;
    lay.panelX = (windowW - lay.panelW) * 0.5f;
    lay.panelY = (windowH - lay.panelH) * 0.5f;

    const float btnW = rawBtnW * s;
    const float btnH = rawBtnH * s;
    const float btnGap = rawBtnGap * s;
    const float btnRowW = rawBtnRowW * s;
    const float btnStartX = lay.panelX + (lay.panelW - btnRowW) * 0.5f;
    const float btnY0 = lay.panelY + lay.panelH - rawPadY * s - btnH;

    lay.yesX0 = btnStartX;
    lay.yesY0 = btnY0;
    lay.yesX1 = btnStartX + btnW;
    lay.yesY1 = btnY0 + btnH;

    lay.noX0 = btnStartX + btnW + btnGap;
    lay.noY0 = btnY0;
    lay.noX1 = lay.noX0 + btnW;
    lay.noY1 = btnY0 + btnH;

    return lay;
}

ExitDialogButton HelpOverlay::hitTestExitDialog(double mouseX, double mouseY, int windowW, int windowH) const
{
    const ExitDialogLayout lay = exitDialogLayout(windowW, windowH);
    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);

    if (mx >= lay.yesX0 && mx <= lay.yesX1 && my >= lay.yesY0 && my <= lay.yesY1) {
        return ExitDialogButton::Yes;
    }
    if (mx >= lay.noX0 && mx <= lay.noX1 && my >= lay.noY0 && my <= lay.noY1) {
        return ExitDialogButton::No;
    }
    return ExitDialogButton::None;
}

void HelpOverlay::drawExitDialog(Shader &shader, int windowW, int windowH, ExitDialogButton hovered) const
{
    if (!loaded || !bakedChars || windowW <= 0 || windowH <= 0) {
        return;
    }

    const auto *chars = static_cast<const stbtt_bakedchar *>(bakedChars);
    const ExitDialogLayout lay = exitDialogLayout(windowW, windowH);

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

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    auto drawSolidRect = [&](float x0, float y0, float x1, float y1, glm::vec3 color, float alpha) {
        std::vector<OverlayVertex> verts;
        pushQuad(verts, x0, y0, x1, y1, 0, 0, 1, 1);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(verts.size() * sizeof(OverlayVertex)),
                     verts.data(), GL_DYNAMIC_DRAW);
        shader.setInt("uUseTexture", 0);
        shader.setVec3("uColor", color);
        shader.setFloat("uAlpha", alpha);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
    };

    // Subtle full-screen dim backdrop so modal focus is unmistakable.
    drawSolidRect(0.0f, 0.0f, static_cast<float>(windowW), static_cast<float>(windowH),
                  glm::vec3(0.0f, 0.0f, 0.0f), 0.35f);

    // Gold border & dark translucent card matching HelpOverlay style.
    const float b = 2.0f;
    drawSolidRect(lay.panelX - b, lay.panelY - b, lay.panelX + lay.panelW + b, lay.panelY + lay.panelH + b,
                  glm::vec3(0.95f, 0.85f, 0.25f), 0.65f);
    drawSolidRect(lay.panelX, lay.panelY, lay.panelX + lay.panelW, lay.panelY + lay.panelH,
                  glm::vec3(0.06f, 0.08f, 0.11f), 0.92f);

    // Yes button border + fill.
    const bool yesHover = (hovered == ExitDialogButton::Yes);
    const float bb = 1.5f;
    drawSolidRect(lay.yesX0 - bb, lay.yesY0 - bb, lay.yesX1 + bb, lay.yesY1 + bb,
                  yesHover ? glm::vec3(1.0f, 0.92f, 0.35f) : glm::vec3(0.95f, 0.85f, 0.25f),
                  yesHover ? 0.95f : 0.55f);
    drawSolidRect(lay.yesX0, lay.yesY0, lay.yesX1, lay.yesY1,
                  yesHover ? glm::vec3(0.32f, 0.26f, 0.10f) : glm::vec3(0.12f, 0.14f, 0.18f),
                  0.95f);

    // No button border + fill.
    const bool noHover = (hovered == ExitDialogButton::No);
    drawSolidRect(lay.noX0 - bb, lay.noY0 - bb, lay.noX1 + bb, lay.noY1 + bb,
                  noHover ? glm::vec3(1.0f, 0.92f, 0.35f) : glm::vec3(0.75f, 0.78f, 0.82f),
                  noHover ? 0.95f : 0.45f);
    drawSolidRect(lay.noX0, lay.noY0, lay.noX1, lay.noY1,
                  noHover ? glm::vec3(0.24f, 0.26f, 0.30f) : glm::vec3(0.12f, 0.14f, 0.18f),
                  0.95f);

    // Text labels.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    shader.setInt("uUseTexture", 1);

    auto drawCenteredText = [&](const char *text, float cx, float cy, float scale, glm::vec3 color) {
        std::vector<OverlayVertex> verts;
        const float w = measureText(chars, text, scale);
        const float baselineY = cy + (kFontPixelHeight * scale) * 0.32f;
        appendTextQuads(verts, chars, text, cx - w * 0.5f, baselineY, scale);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(verts.size() * sizeof(OverlayVertex)),
                     verts.data(), GL_DYNAMIC_DRAW);
        shader.setVec3("uColor", color);
        shader.setFloat("uAlpha", 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
    };

    drawCenteredText("Exit game?",
                     lay.panelX + lay.panelW * 0.5f,
                     lay.panelY + (26.0f + 18.0f) * lay.baseScale,
                     lay.titleScale,
                     glm::vec3(1.0f, 0.90f, 0.35f));

    drawCenteredText("Yes",
                     (lay.yesX0 + lay.yesX1) * 0.5f,
                     (lay.yesY0 + lay.yesY1) * 0.5f,
                     lay.textScale,
                     yesHover ? glm::vec3(1.0f, 0.95f, 0.55f) : glm::vec3(0.95f, 0.96f, 0.98f));

    drawCenteredText("No",
                     (lay.noX0 + lay.noX1) * 0.5f,
                     (lay.noY0 + lay.noY1) * 0.5f,
                     lay.textScale,
                     noHover ? glm::vec3(1.0f, 0.95f, 0.55f) : glm::vec3(0.95f, 0.96f, 0.98f));

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindVertexArray(0);

    // Restore GL state.
    glBlendFuncSeparate(prevSrcRGB, prevDstRGB, prevSrcA, prevDstA);
    if (prevBlend)     { glEnable(GL_BLEND); }     else { glDisable(GL_BLEND); }
    if (prevCullFace)  { glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); }
    if (prevDepthTest) { glEnable(GL_DEPTH_TEST); } else { glDisable(GL_DEPTH_TEST); }
}

void HelpOverlay::destroy()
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
