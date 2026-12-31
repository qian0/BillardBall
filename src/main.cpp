#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

#include "Shader.hpp"
#include "Camera.hpp"
#include "BallScene.hpp"
#include "TableScene.hpp"
#include "Physics.hpp"
#include "Audio.hpp"
#include "AimLine.hpp"
#include "AimPath.hpp"
#include "CueHitOverlay.hpp"
#include "PlayerHudOverlay.hpp"
#include "HelpOverlay.hpp"
#include "GameState.hpp"
#include "Table.hpp"
#include "util.hpp"

static const int WINDOW_W = 1280;
static const int WINDOW_H = 720;

// Bundles mutable input state that GLFW callbacks need to share with the main loop.
struct AppContext
{
    Camera *camera;
    Physics *physics;
    GameState *game;
    const BallScene *ballScene;
    const HelpOverlay *helpOverlay = nullptr;
    glm::mat4 projection = glm::mat4(1.0f);
    int windowW = WINDOW_W;
    int windowH = WINDOW_H;
    bool mouseDown = false;
    bool rightMouseDown = false;
    bool middleMouseDown = false;
    bool leftDragged = false;
    bool debugMode = false;
    bool showHelp = false;
    bool showExitDialog = false;
    ExitDialogButton exitHover = ExitDialogButton::None;
    double pressMouseX = 0.0;
    double pressMouseY = 0.0;
    double lastMouseX = 0.0;
    double lastMouseY = 0.0;
    double shotStartTime = 0.0;
    double nextStuckWarningTime = 0.0;
    int shotBallBallHits = 0;
    int shotCushionHits = 0;
    int shotPocketEvents = 0;
    glm::vec2 aimDir = {1.0f, 0.0f}; // unit vector in XZ plane toward the aim target
    std::array<float, 2> playerPower = {4.5f, 4.5f}; // per-player impulse magnitude (m/s); Shift+Scroll or W/S adjusts
    float spinTop  = 0.0f;           // follow (+1) / draw (-1); Up/Down arrows adjust
    float spinSide = 0.0f;           // right (+1) / left (-1) english; Right/Left arrows adjust
    std::mt19937 rng{std::random_device{}()};
};

// Generates a uniformly distributed random unit quaternion (Shoemake method).
static glm::quat randomUnitQuat(std::mt19937 &rng)
{
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    const float u1 = dist(rng);
    const float u2 = dist(rng) * 2.0f * static_cast<float>(M_PI);
    const float u3 = dist(rng) * 2.0f * static_cast<float>(M_PI);
    const float s1 = std::sqrt(1.0f - u1);
    const float s2 = std::sqrt(u1);
    return glm::quat(s2 * std::cos(u3), s1 * std::sin(u2), s1 * std::cos(u2), s2 * std::sin(u3));
}

static float &activePower(AppContext &ctx)
{
    return ctx.playerPower[ctx.game->currentPlayer == 1 ? 1 : 0];
}

static float activePower(const AppContext &ctx)
{
    return ctx.playerPower[ctx.game->currentPlayer == 1 ? 1 : 0];
}

static const char *phaseName(TurnPhase phase)
{
    switch (phase) {
        case TurnPhase::Aiming:     return "Aiming";
        case TurnPhase::InMotion:   return "InMotion";
        case TurnPhase::BallInHand: return "BallInHand";
        case TurnPhase::GameOver:   return "GameOver";
    }
    return "Unknown";
}

static bool isShiftHeld(GLFWwindow *window)
{
    return glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS
        || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
}

// Returns the ball array index of the cue ball (number 0), defaulting to 0.
static int cueBallIndex(const GameState &game)
{
    for (int i = 0; i < 16; ++i) {
        if (game.ballNumbers[i] == 0) {
            return i;
        }
    }
    return 0;
}

static void adjustSpin(AppContext &ctx, float dSide, float dTop)
{
    ctx.spinSide += dSide;
    ctx.spinTop += dTop;
    const float len = std::hypot(ctx.spinSide, ctx.spinTop);
    if (len > 1.0f) {
        ctx.spinSide /= len;
        ctx.spinTop /= len;
    }
}

static void fireShot(AppContext &ctx, GLFWwindow *window)
{
    const float firedTop = ctx.spinTop;
    const float firedSide = ctx.spinSide;
    const float power = activePower(ctx);
    ctx.game->beginShot(*ctx.physics);
    Physics::applyCueStrike(ctx.physics->balls[cueBallIndex(*ctx.game)],
                            ctx.aimDir, power, firedTop, firedSide);
    ctx.spinTop = 0.0f;
    ctx.spinSide = 0.0f;
    ctx.shotStartTime = glfwGetTime();
    ctx.nextStuckWarningTime = ctx.shotStartTime + 10.0;
    ctx.shotBallBallHits = 0;
    ctx.shotCushionHits = 0;
    ctx.shotPocketEvents = 0;
    glfwSetWindowTitle(window, ctx.game->windowTitle(power, ctx.spinTop).c_str());
    if (ctx.debugMode) {
        std::cout << "[DEBUG] Shot fired: P" << (ctx.game->currentPlayer + 1)
                  << " power=" << power
                  << " spin=(" << firedTop << ", " << firedSide << ")"
                  << " aimDir=(" << ctx.aimDir.x << ", " << ctx.aimDir.y << ")\n";
    }
}

static void confirmCuePlacement(AppContext &ctx, GLFWwindow *window)
{
    const int cueIdx = cueBallIndex(*ctx.game);
    const glm::vec3 pos = ctx.physics->balls[cueIdx].pos;
    if (ctx.game->placeCueBall(*ctx.physics, pos)) {
        glfwSetWindowTitle(window, ctx.game->windowTitle(activePower(ctx), ctx.spinTop).c_str());
        if (ctx.debugMode) {
            std::cout << "[DEBUG] Cue ball placed at ("
                      << pos.x << ", " << pos.y << ", " << pos.z << ")\n";
        }
    } else if (ctx.debugMode) {
        std::cout << "[DEBUG] Invalid cue ball placement attempt at ("
                  << pos.x << ", " << pos.y << ", " << pos.z << ")\n";
    }
}

// GLFW keyboard callback — Esc closes overlays or opens Exit dialog; R restarts; D toggles debug; H toggles help; W/S power; Arrows spin; Space shoots.
static void onKey(GLFWwindow *window, int key, int /*scancode*/, int action, int /*mods*/)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        if (ctx->showHelp) {
            ctx->showHelp = false;
        } else if (ctx->showExitDialog) {
            ctx->showExitDialog = false;
            ctx->exitHover = ExitDialogButton::None;
        } else {
            ctx->showExitDialog = true;
            double mx = 0.0, my = 0.0;
            glfwGetCursorPos(window, &mx, &my);
            ctx->exitHover = ctx->helpOverlay
                ? ctx->helpOverlay->hitTestExitDialog(mx, my, ctx->windowW, ctx->windowH)
                : ExitDialogButton::None;
        }
        return;
    }
    if (key == GLFW_KEY_H && action == GLFW_PRESS) {
        if (ctx->showExitDialog) {
            ctx->showExitDialog = false;
            ctx->exitHover = ExitDialogButton::None;
        }
        ctx->showHelp = !ctx->showHelp;
        return;
    }
    if (ctx->showExitDialog) {
        return;
    }
    if (key == GLFW_KEY_D && action == GLFW_PRESS) {
        ctx->debugMode = !ctx->debugMode;
        std::cout << "[DEBUG] Debug logging " << (ctx->debugMode ? "ON" : "OFF") << '\n';
        if (ctx->debugMode && ctx->game->phase == TurnPhase::InMotion) {
            double now = glfwGetTime();
            ctx->nextStuckWarningTime = std::max(now, ctx->shotStartTime + 10.0);
        }
    }
    if (key == GLFW_KEY_R && action == GLFW_PRESS) {
        for (int i = 0; i < 16; ++i) {
            ctx->physics->balls[i] = {
                ctx->ballScene->balls[i].pos,
                glm::vec3(0.0f),
                randomUnitQuat(ctx->rng),
                Table::kBallR, 1.0f, false
            };
        }
        ctx->game->reset();
        ctx->shotBallBallHits = 0;
        ctx->shotCushionHits = 0;
        ctx->shotPocketEvents = 0;
        glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        if (ctx->debugMode) {
            std::cout << "[DEBUG] Restarted rack\n";
        }
    }
    if (ctx->game->phase == TurnPhase::Aiming && (action == GLFW_PRESS || action == GLFW_REPEAT)) {
        if (key == GLFW_KEY_W) {
            activePower(*ctx) = glm::clamp(activePower(*ctx) + 0.5f, 0.5f, 10.0f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
        if (key == GLFW_KEY_S) {
            activePower(*ctx) = glm::clamp(activePower(*ctx) - 0.5f, 0.5f, 10.0f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
        if (key == GLFW_KEY_UP) {
            adjustSpin(*ctx, 0.0f, 0.25f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
        if (key == GLFW_KEY_DOWN) {
            adjustSpin(*ctx, 0.0f, -0.25f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
        if (key == GLFW_KEY_RIGHT) {
            adjustSpin(*ctx, 0.25f, 0.0f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
        if (key == GLFW_KEY_LEFT) {
            adjustSpin(*ctx, -0.25f, 0.0f);
            glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
        }
    }
    if (ctx->game->phase == TurnPhase::BallInHand && action == GLFW_PRESS
        && (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER || key == GLFW_KEY_SPACE)) {
        confirmCuePlacement(*ctx, window);
        return;
    }
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS && ctx->game->phase == TurnPhase::Aiming) {
        fireShot(*ctx, window);
    }
}

// GLFW framebuffer-resize callback — keeps the GL viewport matched to the window size.
static void onFramebufferResize(GLFWwindow *window, int width, int height)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    ctx->windowW = width;
    ctx->windowH = height;
    if (width > 0 && height > 0) {
        ctx->projection = glm::perspective(
            glm::radians(45.0f),
            static_cast<float>(width) / height,
            0.1f, 100.0f
        );
    }
    glViewport(0, 0, width, height);
}

// GLFW mouse-button callback — left click fires/places; right drag orbits; middle drag pans.
static void onMouseButton(GLFWwindow *window, int button, int action, int /*mods*/)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (ctx->showExitDialog) {
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE && ctx->helpOverlay) {
            double mx = 0.0, my = 0.0;
            glfwGetCursorPos(window, &mx, &my);
            const ExitDialogButton hit = ctx->helpOverlay->hitTestExitDialog(mx, my, ctx->windowW, ctx->windowH);
            if (hit == ExitDialogButton::Yes) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            } else if (hit == ExitDialogButton::No) {
                ctx->showExitDialog = false;
                ctx->exitHover = ExitDialogButton::None;
            }
        }
        ctx->mouseDown = false;
        return;
    }
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            ctx->mouseDown = true;
            ctx->leftDragged = false;
            glfwGetCursorPos(window, &ctx->lastMouseX, &ctx->lastMouseY);
            ctx->pressMouseX = ctx->lastMouseX;
            ctx->pressMouseY = ctx->lastMouseY;
        } else if (action == GLFW_RELEASE) {
            ctx->mouseDown = false;
            if (!ctx->leftDragged) {
                if (ctx->game->phase == TurnPhase::BallInHand) {
                    confirmCuePlacement(*ctx, window);
                    return;
                }
                if (ctx->game->phase == TurnPhase::Aiming) {
                    fireShot(*ctx, window);
                }
            }
        }
    }
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        ctx->rightMouseDown = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &ctx->lastMouseX, &ctx->lastMouseY);
    }
    if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
        ctx->middleMouseDown = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &ctx->lastMouseX, &ctx->lastMouseY);
    }
}

// Unprojects a cursor position to a world-space point on the table surface (Y = kBallR).
// Returns false if the cursor points above the horizon or parallel to the table.
static bool cursorToTablePoint(double cx, double cy, int W, int H,
                               const Camera &camera, const glm::mat4 &proj,
                               glm::vec3 &outPoint)
{
    if (W <= 0 || H <= 0) { return false; }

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

// GLFW cursor-position callback — right drag orbits, middle/Shift+right drag pans, cursor aims/places.
static void onCursorPos(GLFWwindow *window, double x, double y)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (ctx->showExitDialog) {
        ctx->lastMouseX = x;
        ctx->lastMouseY = y;
        ctx->exitHover = ctx->helpOverlay
            ? ctx->helpOverlay->hitTestExitDialog(x, y, ctx->windowW, ctx->windowH)
            : ExitDialogButton::None;
        return;
    }
    float dx = static_cast<float>(x - ctx->lastMouseX);
    float dy = static_cast<float>(y - ctx->lastMouseY);
    if (ctx->mouseDown && std::hypot(x - ctx->pressMouseX, y - ctx->pressMouseY) > 4.0) {
        ctx->leftDragged = true;
    }
    const bool cameraDragging = ctx->rightMouseDown || ctx->middleMouseDown;
    if (ctx->middleMouseDown || (ctx->rightMouseDown && isShiftHeld(window))) {
        ctx->camera->onMousePan(dx, dy);
    } else if (ctx->rightMouseDown) {
        ctx->camera->onMouseDrag(dx, dy);
    }
    ctx->lastMouseX = x;
    ctx->lastMouseY = y;

    if (cameraDragging) {
        return;
    }

    // Preview cue ball placement while in BallInHand.
    if (ctx->game->phase == TurnPhase::BallInHand) {
        glm::vec3 tablePoint;
        if (cursorToTablePoint(x, y, ctx->windowW, ctx->windowH,
                               *ctx->camera, ctx->projection, tablePoint)) {
            const float maxX = Table::kLength * 0.5f - Table::kBallR;
            const float maxZ = Table::kWidth  * 0.5f - Table::kBallR;
            glm::vec3 candidate(
                glm::clamp(tablePoint.x, -maxX, maxX),
                Table::kBallR,
                glm::clamp(tablePoint.z, -maxZ, maxZ)
            );
            if (ctx->game->isValidCuePlacement(*ctx->physics, candidate)) {
                const int cueIdx = cueBallIndex(*ctx->game);
                ctx->physics->balls[cueIdx].pos = candidate;
                ctx->physics->balls[cueIdx].vel = glm::vec3(0.0f);
                ctx->physics->balls[cueIdx].angVel = glm::vec3(0.0f);
            }
        }
        return;
    }

    // Update aim direction from cursor while aiming.
    if (ctx->game->phase == TurnPhase::Aiming) {
        glm::vec3 tablePoint;
        if (cursorToTablePoint(x, y, ctx->windowW, ctx->windowH,
                               *ctx->camera, ctx->projection, tablePoint)) {
            glm::vec3 cbPos = ctx->physics->balls[cueBallIndex(*ctx->game)].pos;
            glm::vec2 toPoint(tablePoint.x - cbPos.x, tablePoint.z - cbPos.z);
            float len = glm::length(toPoint);
            if (len > 1e-4f) {
                ctx->aimDir = toPoint / len;
            }
        }
    }
}

// GLFW scroll callback — always zooms camera; Shift+Scroll adjusts power while aiming.
static void onScroll(GLFWwindow *window, double /*xOffset*/, double yOffset)
{
    auto *ctx = static_cast<AppContext *>(glfwGetWindowUserPointer(window));
    if (isShiftHeld(window) && ctx->game->phase == TurnPhase::Aiming) {
        activePower(*ctx) = glm::clamp(activePower(*ctx) + 0.5f * static_cast<float>(yOffset), 0.5f, 10.0f);
        glfwSetWindowTitle(window, ctx->game->windowTitle(activePower(*ctx), ctx->spinTop).c_str());
    } else {
        ctx->camera->onScroll(static_cast<float>(yOffset));
    }
}

// Entry point: full 8-ball game loop. Pass --debug to enable verbose [DEBUG] stdout logging.
int main(int argc, char **argv)
{
    bool debugMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--debug") == 0) {
            debugMode = true;
        }
    }

    chdirToExe();

    if (!glfwInit()) {
        std::cerr << "glfwInit failed\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(WINDOW_W, WINDOW_H,
        "BillardBall \xe2\x80\x94 P1 | Aim | Scroll=Zoom | Shift+Scroll/W/S=Power | LClick/Space=Shoot",
        nullptr, nullptr);
    if (!window) {
        std::cerr << "glfwCreateWindow failed\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // vsync

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "gladLoadGLLoader failed\n";
        glfwTerminate();
        return 1;
    }

    std::cout << "OpenGL " << glGetString(GL_VERSION)
              << "  renderer: " << glGetString(GL_RENDERER) << '\n';
    std::cout << "Mouse=aim | LClick/Space=shoot | Scroll=zoom | Shift+Scroll/W/S=power | "
                 "RDrag=orbit | MDrag/Shift+RDrag=pan | Arrows=spin | R=restart | D=debug | H=help | Esc=quit\n";
    if (debugMode) {
        std::cout << "[DEBUG] Debug logging ON\n";
    }

    glViewport(0, 0, WINDOW_W, WINDOW_H);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // Camera starting position: 3/4 overhead view showing the full table
    Camera camera(10.0f, 0.3f, 0.9f);

    // --- Scene ---
    BallScene ballScene     = BallScene::create("assets/fonts/DejaVuSans-Bold.ttf");
    TableScene tableScene   = TableScene::create();
    AimLine aimLine             = AimLine::create();
    CueHitOverlay cueHitOverlay = CueHitOverlay::create();
    PlayerHudOverlay playerHud  = PlayerHudOverlay::create("assets/fonts/DejaVuSans-Bold.ttf");
    HelpOverlay helpOverlay     = HelpOverlay::create("assets/fonts/DejaVuSans-Bold.ttf");

    // --- Physics — seed positions from the static rack layout ---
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

    // --- Audio (degrades silently if no playback device is available) ---
    Audio audio;
    audio.init();

    GameState game;
    for (int i = 0; i < 16; ++i) {
        game.ballNumbers[i] = ballScene.balls[i].number;
    }

    AppContext ctx;
    ctx.camera      = &camera;
    ctx.physics     = &physics;
    ctx.game        = &game;
    ctx.ballScene   = &ballScene;
    ctx.helpOverlay = &helpOverlay;
    ctx.debugMode   = debugMode;
    for (int i = 0; i < 16; ++i) {
        physics.balls[i].rotation = randomUnitQuat(ctx.rng);
    }
    ctx.projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(WINDOW_W) / WINDOW_H,
        0.1f, 100.0f
    );

    physics.onCollision = [&audio, &ctx](Physics::CollisionEvent event, float intensity) {
        audio.playCollision(event, intensity);
        if (event == Physics::CollisionEvent::BallBall) {
            ++ctx.shotBallBallHits;
        } else if (event == Physics::CollisionEvent::BallCushion) {
            ++ctx.shotCushionHits;
        } else if (event == Physics::CollisionEvent::Pocket) {
            ++ctx.shotPocketEvents;
            if (ctx.debugMode) {
                std::cout << "[DEBUG] Pocket event (intensity=" << intensity << ")\n";
            }
        }
    };

    glfwSetWindowUserPointer(window, &ctx);
    glfwSetKeyCallback(window, onKey);
    glfwSetFramebufferSizeCallback(window, onFramebufferResize);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetCursorPosCallback(window, onCursorPos);
    glfwSetScrollCallback(window, onScroll);

    // --- Shaders ---
    Shader phong("shaders/phong.vert", "shaders/phong.frag");
    Shader flat("shaders/flat.vert",   "shaders/flat.frag");
    Shader line("shaders/line.vert",   "shaders/line.frag");
    Shader overlay("shaders/overlay.vert", "shaders/overlay.frag");

    phong.use();
    phong.setInt("uTexture", 0);

    const glm::vec3 kLightDir = glm::normalize(glm::vec3(1.0f, 2.0f, 1.0f));

    double prevTime    = glfwGetTime();
    double accumulator = 0.0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        // Fixed-timestep physics accumulator — capped to avoid spiral-of-death on pauses
        double now = glfwGetTime();
        double dt  = std::min(now - prevTime, 0.25);
        prevTime   = now;
        accumulator += dt;
        while (accumulator >= Physics::kDt) {
            physics.step();
            accumulator -= Physics::kDt;
        }

        // Resolve shot once all balls have stopped, or emit stuck diagnostic if InMotion > 10s
        if (game.phase == TurnPhase::InMotion) {
            if (physics.allAtRest()) {
                const double duration = now - ctx.shotStartTime;
                const int ballBallHits = ctx.shotBallBallHits;
                const int cushionHits = ctx.shotCushionHits;
                const int pocketEvents = ctx.shotPocketEvents;
                physics.stopAll();
                game.resolveShot(physics);
                std::cout << game.statusMessage << '\n';
                if (ctx.debugMode) {
                    std::cout << std::fixed << std::setprecision(2)
                              << "[DEBUG] Shot ended (" << duration << "s)"
                              << " | hits: ball=" << ballBallHits
                              << " cushion=" << cushionHits
                              << " pocket=" << pocketEvents
                              << " | next=" << phaseName(game.phase)
                              << " P" << (game.currentPlayer + 1)
                              << " \"" << game.statusMessage << "\"\n"
                              << std::defaultfloat;
                }
                ctx.shotBallBallHits = 0;
                ctx.shotCushionHits = 0;
                ctx.shotPocketEvents = 0;
                glfwSetWindowTitle(window, game.windowTitle(activePower(ctx), ctx.spinTop).c_str());
            } else if (ctx.debugMode && now >= ctx.nextStuckWarningTime) {
                int fastestIdx = -1;
                float fastestSpeed = -1.0f;
                float fastestAngSpeed = -1.0f;
                for (int i = 0; i < 16; ++i) {
                    const BallState &b = physics.balls[i];
                    if (b.pocketed) { continue; }
                    const float speed = glm::length(b.vel);
                    const float angSpeed = glm::length(b.angVel);
                    if (speed > fastestSpeed || (speed == fastestSpeed && angSpeed > fastestAngSpeed)) {
                        fastestIdx = i;
                        fastestSpeed = speed;
                        fastestAngSpeed = angSpeed;
                    }
                }
                std::cout << std::fixed << std::setprecision(3)
                          << "[DEBUG] WARNING: shot InMotion for " << (now - ctx.shotStartTime) << "s";
                if (fastestIdx >= 0) {
                    const glm::vec3 &v = physics.balls[fastestIdx].vel;
                    std::cout << "; fastest ball idx=" << fastestIdx
                              << " |vel|=" << fastestSpeed
                              << " vel=(" << v.x << ", " << v.y << ", " << v.z << ")"
                              << " |angVel|=" << fastestAngSpeed;
                }
                std::cout << '\n' << std::defaultfloat;
                ctx.nextStuckWarningTime = now + 5.0;
            }
        }

        glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const glm::mat4 view   = camera.viewMatrix();
        const glm::vec3 camPos = camera.position();

        tableScene.draw(flat, view, ctx.projection, kLightDir, physics.balls);
        ballScene.draw(phong, view, ctx.projection, kLightDir, camPos, physics.balls);

        if (game.phase == TurnPhase::Aiming) {
            const int cueIdx = cueBallIndex(game);
            const glm::vec3 cbPos = physics.balls[cueIdx].pos;
            std::vector<AimObstacle> obstacles;
            obstacles.reserve(15);
            for (int i = 0; i < 16; ++i) {
                if (i == cueIdx || physics.balls[i].pocketed) {
                    continue;
                }
                obstacles.push_back({
                    glm::vec2(physics.balls[i].pos.x, physics.balls[i].pos.z),
                    physics.balls[i].radius
                });
            }
            const AimPathResult path = computeAimPath(cbPos, ctx.aimDir, 0.0f, AimPathConfig{}, obstacles);
            aimLine.updatePath(path.solidVerts, path.dashedVerts);
            aimLine.drawPath(line, ctx.projection * view);
        }

        cueHitOverlay.draw(overlay, ctx.windowW, ctx.windowH, ctx.spinSide, ctx.spinTop);
        cueHitOverlay.drawPowerBar(overlay, ctx.windowW, ctx.windowH, activePower(ctx), 0.5f, 10.0f);
        playerHud.draw(overlay, ctx.windowW, ctx.windowH, game, physics);

        if (ctx.showHelp) {
            helpOverlay.draw(overlay, ctx.windowW, ctx.windowH);
        } else if (ctx.showExitDialog) {
            helpOverlay.drawExitDialog(overlay, ctx.windowW, ctx.windowH, ctx.exitHover);
        }

        glfwSwapBuffers(window);
    }

    physics.onCollision = nullptr;
    audio.shutdown();
    helpOverlay.destroy();
    playerHud.destroy();
    cueHitOverlay.destroy();
    aimLine.destroy();
    ballScene.destroy();
    tableScene.destroy();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
