// M5.1 — Full scene with directional aim line.
// Tests that the aim line tracks the mouse cursor and Space fires the cue ball in that direction.
// Move the mouse to aim; scroll to adjust power; Space to shoot; balls re-enter aim mode when at rest.

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>

#include "Shader.hpp"
#include "Camera.hpp"
#include "BallScene.hpp"
#include "TableScene.hpp"
#include "Physics.hpp"
#include "AimLine.hpp"
#include "Table.hpp"
#include "util.hpp"

static const int WINDOW_W = 1280;
static const int WINDOW_H = 720;

enum class Mode { Aiming, InMotion };

struct AppContext
{
    Camera *camera;
    Physics *physics;
    const glm::mat4 *projection;
    int windowW = WINDOW_W;
    int windowH = WINDOW_H;
    bool mouseDown = false;
    bool rightMouseDown = false;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    Mode mode = Mode::Aiming;
    glm::vec2 aimDir = {1.0f, 0.0f};
    float power = 4.5f;
};

// GLFW keyboard callback — Escape quits; Space fires in aimed direction.
static void onKey(GLFWwindow *window, int key, int /*scancode*/, int action, int /*mods*/)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS && ctx->mode == Mode::Aiming) {
        ctx->physics->balls[0].vel = glm::vec3(ctx->aimDir.x, 0.0f, ctx->aimDir.y) * ctx->power;
        ctx->mode = Mode::InMotion;
        glfwSetWindowTitle(window, "M5.1 \xe2\x80\x94 Aim & Shoot  [balls in motion\xe2\x80\xa6]");
    }
}

// GLFW framebuffer-resize callback — keeps the GL viewport matched to the window size.
static void onFramebufferResize(GLFWwindow *window, int width, int height)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    ctx->windowW = width;
    ctx->windowH = height;
    glViewport(0, 0, width, height);
}

// GLFW mouse-button callback — left drag orbits, right drag pans.
static void onMouseButton(GLFWwindow *window, int button, int action, int /*mods*/)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        ctx->mouseDown = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &ctx->lastMouseX, &ctx->lastMouseY);
    }
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        ctx->rightMouseDown = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &ctx->lastMouseX, &ctx->lastMouseY);
    }
}

// Unprojects cursor position to a world-space point on the table surface (Y = kBallR).
static bool cursorToTablePoint(double cx, double cy, int W, int H,
                               const Camera &camera, const glm::mat4 &proj,
                               glm::vec3 &outPoint)
{
    float ndcX = (2.0f * static_cast<float>(cx) / W) - 1.0f;
    float ndcY = 1.0f - (2.0f * static_cast<float>(cy) / H);

    glm::mat4 invVP = glm::inverse(proj * camera.viewMatrix());

    glm::vec4 nearClip(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 nearWorld = invVP * nearClip;
    nearWorld /= nearWorld.w;

    glm::vec4 farClip(ndcX, ndcY, 1.0f, 1.0f);
    glm::vec4 farWorld = invVP * farClip;
    farWorld /= farWorld.w;

    glm::vec3 worldDir = glm::normalize(glm::vec3(farWorld - nearWorld));

    if (std::abs(worldDir.y) < 0.001f) { return false; }

    float t = (Table::kBallR - nearWorld.y) / worldDir.y;
    if (t <= 0.0f) { return false; }

    outPoint = glm::vec3(nearWorld) + t * worldDir;
    return true;
}

// GLFW cursor callback — orbit/pan + aim direction update.
static void onCursorPos(GLFWwindow *window, double x, double y)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    float dx = static_cast<float>(x - ctx->lastMouseX);
    float dy = static_cast<float>(y - ctx->lastMouseY);
    if (ctx->mouseDown) {
        ctx->camera->onMouseDrag(dx, dy);
    }
    if (ctx->rightMouseDown) {
        ctx->camera->onMousePan(dx, dy);
    }
    ctx->lastMouseX = x;
    ctx->lastMouseY = y;

    if (ctx->mode == Mode::Aiming) {
        glm::vec3 tablePoint;
        if (cursorToTablePoint(x, y, ctx->windowW, ctx->windowH,
                               *ctx->camera, *ctx->projection, tablePoint)) {
            glm::vec3 cbPos = ctx->physics->balls[0].pos;
            glm::vec2 toPoint(tablePoint.x - cbPos.x, tablePoint.z - cbPos.z);
            float len = glm::length(toPoint);
            if (len > 1e-4f) {
                ctx->aimDir = toPoint / len;
            }
        }
    }
}

// GLFW scroll callback — adjusts power while aiming; zooms camera while in motion.
static void onScroll(GLFWwindow *window, double /*xOffset*/, double yOffset)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (ctx->mode == Mode::Aiming) {
        ctx->power = glm::clamp(ctx->power + 0.5f * static_cast<float>(yOffset), 0.5f, 10.0f);
    } else {
        ctx->camera->onScroll(static_cast<float>(yOffset));
    }
}

// M5.1 entry point: aim line tracks mouse; Space fires; aim returns after rest.
int main()
{
    chdirToExe();

    if (!glfwInit()) {
        std::cerr << "glfwInit failed\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(WINDOW_W, WINDOW_H,
        "M5.1 \xe2\x80\x94 Aim & Shoot  [mouse=aim | scroll=power | Space=shoot]",
        nullptr, nullptr);
    if (!window) {
        std::cerr << "glfwCreateWindow failed\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "gladLoadGLLoader failed\n";
        glfwTerminate();
        return 1;
    }

    std::cout << "OpenGL " << glGetString(GL_VERSION)
              << "  renderer: " << glGetString(GL_RENDERER) << '\n';
    std::cout << "Move mouse to aim | scroll = power | Space = shoot\n";

    glViewport(0, 0, WINDOW_W, WINDOW_H);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    Camera camera(10.0f, 0.3f, 0.9f);

    BallScene ballScene   = BallScene::create("assets/fonts/DejaVuSans-Bold.ttf");
    TableScene tableScene = TableScene::create();
    AimLine aimLine       = AimLine::create();

    Physics physics;
    for (int i = 0; i < 16; ++i) {
        physics.balls[i] = {
            .pos      = ballScene.balls[i].pos,
            .vel      = glm::vec3(0.0f),
            .rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            .radius   = Table::kBallR,
            .invMass  = 1.0f,
            .pocketed = false,
        };
    }

    const glm::mat4 projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(WINDOW_W) / WINDOW_H,
        0.1f, 100.0f
    );

    AppContext ctx;
    ctx.camera     = &camera;
    ctx.physics    = &physics;
    ctx.projection = &projection;

    glfwSetWindowUserPointer(window, &ctx);
    glfwSetKeyCallback(window, onKey);
    glfwSetFramebufferSizeCallback(window, onFramebufferResize);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetCursorPosCallback(window, onCursorPos);
    glfwSetScrollCallback(window, onScroll);

    Shader phong("shaders/phong.vert", "shaders/phong.frag");
    Shader flat("shaders/flat.vert",   "shaders/flat.frag");
    Shader line("shaders/line.vert",   "shaders/line.frag");

    phong.use();
    phong.setInt("uTexture", 0);

    const glm::vec3 kLightDir = glm::normalize(glm::vec3(1.0f, 2.0f, 1.0f));

    double prevTime    = glfwGetTime();
    double accumulator = 0.0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double now = glfwGetTime();
        double dt  = std::min(now - prevTime, 0.25);
        prevTime   = now;
        accumulator += dt;
        while (accumulator >= Physics::kDt) {
            physics.step();
            accumulator -= Physics::kDt;
        }

        if (ctx.mode == Mode::InMotion && physics.allAtRest()) {
            ctx.mode = Mode::Aiming;
            glfwSetWindowTitle(window,
                "M5.1 \xe2\x80\x94 Aim & Shoot  [mouse=aim | scroll=power | Space=shoot]");
        }

        glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const glm::mat4 view   = camera.viewMatrix();
        const glm::vec3 camPos = camera.position();

        tableScene.draw(flat, view, projection, kLightDir);
        ballScene.draw(phong, view, projection, kLightDir, camPos, physics.balls);

        if (ctx.mode == Mode::Aiming) {
            glm::vec3 cbPos = physics.balls[0].pos;
            glm::vec3 lineEnd = cbPos
                + glm::vec3(ctx.aimDir.x, 0.0f, ctx.aimDir.y) * ctx.power * 0.4f;
            aimLine.update(cbPos, lineEnd);
            aimLine.draw(line, projection * view);
        }

        glfwSwapBuffers(window);
    }

    aimLine.destroy();
    ballScene.destroy();
    tableScene.destroy();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
