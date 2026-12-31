// Headless unit tests for BillardBall physics (no OpenGL/GLFW context required).
#include <cmath>
#include <iostream>

#include "Physics.hpp"
#include "Table.hpp"

static int gFailures = 0;

static void check(bool cond, const char *msg, int line)
{
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << msg << '\n';
        ++gFailures;
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

static Physics makeEmptyPhysics()
{
    Physics p;
    for (int i = 0; i < 16; ++i) {
        p.balls[i] = {
            glm::vec3(0.0f, Table::kBallR, 0.0f),
            glm::vec3(0.0f),
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            Table::kBallR,
            1.0f,
            true // pocketed by default so tests opt in only the balls they need
        };
    }
    return p;
}

static void testHeadOnCollision()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-0.25f, Table::kBallR, 0.0f);
    p.balls[0].vel = glm::vec3(3.0f, 0.0f, 0.0f);

    p.balls[1].pocketed = false;
    p.balls[1].pos = glm::vec3(0.0f, Table::kBallR, 0.0f);
    p.balls[1].vel = glm::vec3(0.0f);

    for (int i = 0; i < 30; ++i) { p.step(); }

    CHECK(p.balls[1].vel.x > 1.5f);
    CHECK(p.balls[0].vel.x < p.balls[1].vel.x);
    float dist = glm::length(p.balls[1].pos - p.balls[0].pos);
    CHECK(dist >= 2.0f * Table::kBallR - 1e-4f);
}

static void testCushionReflection()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(Table::kLength * 0.5f - Table::kBallR - 0.05f, Table::kBallR, 0.0f);
    p.balls[0].vel = glm::vec3(4.0f, 0.0f, 0.0f);

    for (int i = 0; i < 20; ++i) { p.step(); }

    CHECK(p.balls[0].vel.x < 0.0f);
    CHECK(p.balls[0].pos.x <= Table::kLength * 0.5f - Table::kBallR + 1e-4f);
}

static void testDeceleratesToRest()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-2.0f, Table::kBallR, 0.0f);
    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.5f, 0.0f);

    CHECK(!p.allAtRest());
    for (int i = 0; i < 120 * 20; ++i) {
        p.step();
        if (p.allAtRest()) { break; }
    }
    CHECK(p.allAtRest());
}

static void testSlidingToRollingTransition()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-3.0f, Table::kBallR, 0.0f);
    // Center-ball strike: initial angVel is zero, so ball slides first.
    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 3.0f, 0.0f);
    CHECK(glm::length(p.balls[0].angVel) < 1e-5f);

    // After ~0.5s the ball should have transitioned to pure rolling: v_x + w_z * R ~= 0.
    for (int i = 0; i < 60; ++i) { p.step(); }
    float slipX = p.balls[0].vel.x + p.balls[0].angVel.z * p.balls[0].radius;
    CHECK(p.balls[0].vel.x > 0.5f);
    CHECK(p.balls[0].angVel.z < 0.0f);
    CHECK(std::abs(slipX) <= Physics::kSlipThreshold + 1e-3f);
}

static float simulateFinalX(float topSpin)
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-3.5f, Table::kBallR, 0.0f);
    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 2.5f, topSpin);

    for (int i = 0; i < 120 * 15; ++i) {
        p.step();
        if (p.allAtRest()) { break; }
    }
    return p.balls[0].pos.x;
}

static void testFollowVsCenterVsDraw()
{
    float drawX   = simulateFinalX(-1.0f);
    float centerX = simulateFinalX( 0.0f);
    float followX = simulateFinalX( 1.0f);

    std::cout << "  stopping x: draw=" << drawX
              << " center=" << centerX
              << " follow=" << followX << '\n';

    CHECK(drawX < centerX);
    CHECK(centerX < followX);
}

static void testSideSpinStrikeAndDecay()
{
    // Default sideSpin (0.0f) produces angVel.y == 0.0f.
    {
        Physics p = makeEmptyPhysics();
        p.balls[0].pocketed = false;
        Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.0f, 0.0f);
        CHECK(p.balls[0].angVel.y == 0.0f);
    }

    // Right-handed Y-up: positive sideSpin (right of center) produces positive angVel.y;
    // negative sideSpin produces negative angVel.y.
    {
        Physics p = makeEmptyPhysics();
        p.balls[0].pocketed = false;
        Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.0f, 0.0f, 1.0f);
        const float posSideOmegaY = p.balls[0].angVel.y;
        CHECK(posSideOmegaY > 0.0f);

        Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.0f, 0.0f, -1.0f);
        const float negSideOmegaY = p.balls[0].angVel.y;
        CHECK(negSideOmegaY < 0.0f);
        CHECK(std::abs(posSideOmegaY + negSideOmegaY) < 1e-5f);
    }

    // angVel.y imparted by applyCueStrike decays toward 0 over Physics::step() ticks.
    {
        Physics p = makeEmptyPhysics();
        p.balls[0].pocketed = false;
        p.balls[0].pos = glm::vec3(-2.0f, Table::kBallR, 0.0f);
        Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.0f, 0.0f, 0.75f);
        const float initialAbsY = std::abs(p.balls[0].angVel.y);
        CHECK(initialAbsY > 0.0f);

        for (int i = 0; i < 60; ++i) { p.step(); }
        CHECK(std::abs(p.balls[0].angVel.y) < initialAbsY);

        for (int i = 0; i < 120 * 40; ++i) {
            p.step();
            if (std::abs(p.balls[0].angVel.y) == 0.0f) { break; }
        }
        CHECK(std::abs(p.balls[0].angVel.y) == 0.0f);
    }
}

static void testMaxSideSpinReachesRestQuickly()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-2.0f, Table::kBallR, 0.0f);
    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 10.0f, 0.0f, 1.0f);

    CHECK(!p.allAtRest());
    int spinRestStep = -1;
    int fullRestStep = -1;
    for (int step = 1; step <= 120 * 15; ++step) {
        p.step();
        if (spinRestStep < 0 && std::abs(p.balls[0].angVel.y) <= Physics::kAngRestThreshold) {
            spinRestStep = step;
        }
        if (p.allAtRest()) {
            fullRestStep = step;
            break;
        }
    }
    std::cout << "  max-power max-sidespin: angVel.y settled at step=" << spinRestStep
              << " (" << (spinRestStep >= 0 ? spinRestStep * Physics::kDt : -1.0f) << "s)"
              << ", full rest at step=" << fullRestStep
              << " (" << (fullRestStep >= 0 ? fullRestStep * Physics::kDt : -1.0f) << "s)\n";
    CHECK(spinRestStep >= 0 && spinRestStep <= 600);
    CHECK(fullRestStep >= 0);
    CHECK(p.allAtRest());
}

static void testCushionEnglishChangesReboundAngle()
{
    auto reboundVel = [](float sideSpin) {
        Physics p = makeEmptyPhysics();
        p.balls[0].pocketed = false;
        // Start slightly off-center from the side pocket (z = 0 is a side pocket at x = 0).
        p.balls[0].pos = glm::vec3(1.5f, Table::kBallR, Table::kWidth * 0.5f - Table::kBallR - 0.08f);
        Physics::applyCueStrike(p.balls[0], glm::vec2(0.0f, 1.0f), 5.0f, 0.0f, sideSpin);
        for (int i = 0; i < 15; ++i) {
            p.step();
            if (p.balls[0].vel.z < 0.0f) { break; }
        }
        return p.balls[0].vel;
    };

    const glm::vec3 rightEng = reboundVel(1.0f);
    const glm::vec3 noEng    = reboundVel(0.0f);
    const glm::vec3 leftEng  = reboundVel(-1.0f);

    const float rightAngleDeg = glm::degrees(std::atan2(rightEng.x, -rightEng.z));
    const float leftAngleDeg  = glm::degrees(std::atan2(leftEng.x, -leftEng.z));
    std::cout << "  cushion english rebound (+Z rail): right(vx=" << rightEng.x
              << ", angle=" << rightAngleDeg << "deg), left(vx=" << leftEng.x
              << ", angle=" << leftAngleDeg << "deg)\n";

    CHECK(std::abs(noEng.x) < 1e-3f);
    // Facing +Z, shooter's right is -X; right english rebounds toward -X, left toward +X.
    CHECK(rightEng.x < -0.2f);
    CHECK(leftEng.x > 0.2f);
}

static void testOpenTableDrawReversesVelocity()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(0.0f, Table::kBallR, 0.0f);
    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.0f, -1.0f, 0.0f);

    float minVelX = p.balls[0].vel.x;
    for (int i = 0; i < 120 * 3; ++i) {
        p.step();
        minVelX = std::min(minVelX, p.balls[0].vel.x);
    }
    std::cout << "  open-table full draw min vel.x=" << minVelX << '\n';
    CHECK(minVelX < 0.0f);
}

static void testSideSpinDecaysToRest()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(0.0f, Table::kBallR, 0.0f);
    p.balls[0].angVel = glm::vec3(0.0f, 5.0f, 0.0f);

    CHECK(!p.allAtRest());
    for (int i = 0; i < 120 * 10; ++i) {
        p.step();
        if (p.allAtRest()) { break; }
    }
    CHECK(p.allAtRest());
}

static void testPocketedBallIgnored()
{
    Physics p = makeEmptyPhysics();
    p.balls[0].pocketed = true;
    p.balls[0].pos = glm::vec3(0.0f, Table::kBallR, 0.0f);
    p.balls[0].vel = glm::vec3(5.0f, 0.0f, 0.0f);

    CHECK(p.allAtRest());
    p.step();
    CHECK(p.balls[0].pos.x == 0.0f);
}

static void testCollisionEvents()
{
    int ballBallCount = 0;
    int cushionCount  = 0;
    int pocketCount   = 0;
    bool allValidIntensity = true;

    auto attach = [&](Physics &p) {
        p.onCollision = [&](Physics::CollisionEvent ev, float intensity) {
            if (!(intensity > 0.0f && intensity <= 1.0f)) {
                allValidIntensity = false;
            }
            if (ev == Physics::CollisionEvent::BallBall)    { ++ballBallCount; }
            if (ev == Physics::CollisionEvent::BallCushion) { ++cushionCount; }
            if (ev == Physics::CollisionEvent::Pocket)      { ++pocketCount; }
        };
    };

    // Ball-ball event
    {
        Physics p = makeEmptyPhysics();
        attach(p);
        p.balls[0].pocketed = false;
        p.balls[0].pos = glm::vec3(-0.25f, Table::kBallR, 0.0f);
        p.balls[0].vel = glm::vec3(3.0f, 0.0f, 0.0f);
        p.balls[1].pocketed = false;
        p.balls[1].pos = glm::vec3(0.0f, Table::kBallR, 0.0f);
        p.balls[1].vel = glm::vec3(0.0f);
        for (int i = 0; i < 30; ++i) { p.step(); }
    }

    // Cushion event
    {
        Physics p = makeEmptyPhysics();
        attach(p);
        p.balls[0].pocketed = false;
        p.balls[0].pos = glm::vec3(Table::kLength * 0.5f - Table::kBallR - 0.05f, Table::kBallR, 0.0f);
        p.balls[0].vel = glm::vec3(4.0f, 0.0f, 0.0f);
        for (int i = 0; i < 20; ++i) { p.step(); }
    }

    // Pocket event
    {
        Physics p = makeEmptyPhysics();
        attach(p);
        p.balls[0].pocketed = false;
        p.balls[0].pos = glm::vec3(Table::kPockets[0].x, Table::kBallR, Table::kPockets[0].z);
        p.balls[0].vel = glm::vec3(2.0f, 0.0f, 0.0f);
        p.step();
    }

    CHECK(ballBallCount >= 1);
    CHECK(cushionCount >= 1);
    CHECK(pocketCount == 1);
    CHECK(allValidIntensity);
}

static void testFullBreakShotReachesRest()
{
    Physics p = makeEmptyPhysics();
    // Cue ball at head spot.
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-Table::kLength * 0.25f, Table::kBallR, 0.0f);
    p.balls[0].vel = glm::vec3(0.0f);
    p.balls[0].angVel = glm::vec3(0.0f);

    // 5-row triangle rack at foot spot.
    const float footX = Table::kLength * 0.25f;
    const float dRow = Table::kBallR * std::sqrt(3.0f);
    int idx = 1;
    for (int row = 0; row < 5; ++row) {
        float x = footX + row * dRow;
        float zStart = -row * Table::kBallR;
        for (int col = 0; col <= row; ++col) {
            float z = zStart + col * 2.0f * Table::kBallR;
            p.balls[idx].pocketed = false;
            p.balls[idx].pos = glm::vec3(x, Table::kBallR, z);
            p.balls[idx].vel = glm::vec3(0.0f);
            p.balls[idx].angVel = glm::vec3(0.0f);
            ++idx;
        }
    }
    CHECK(idx == 16);

    Physics::applyCueStrike(p.balls[0], glm::vec2(1.0f, 0.0f), 4.5f, 0.0f);
    CHECK(!p.allAtRest());

    const int maxSteps = 120 * 30;
    int restStep = -1;
    bool allVelYZero = true;
    for (int step = 1; step <= maxSteps; ++step) {
        p.step();
        for (const auto &b : p.balls) {
            if (!b.pocketed && std::abs(b.vel.y) >= 1e-6f) {
                allVelYZero = false;
            }
        }
        if (p.allAtRest()) {
            restStep = step;
            break;
        }
    }

    std::cout << "  full break rest step=" << restStep
              << " (" << (restStep >= 0 ? restStep * Physics::kDt : -1.0f) << "s)\n";
    CHECK(restStep >= 0);
    CHECK(p.allAtRest());
    CHECK(allVelYZero);
}

int main()
{
    testHeadOnCollision();
    testCushionReflection();
    testDeceleratesToRest();
    testSlidingToRollingTransition();
    testFollowVsCenterVsDraw();
    testSideSpinStrikeAndDecay();
    testMaxSideSpinReachesRestQuickly();
    testCushionEnglishChangesReboundAngle();
    testOpenTableDrawReversesVelocity();
    testSideSpinDecaysToRest();
    testPocketedBallIgnored();
    testCollisionEvents();
    testFullBreakShotReachesRest();

    if (gFailures == 0) {
        std::cout << "[PASS] All headless physics tests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] " << gFailures << " check(s) failed.\n";
    return 1;
}
