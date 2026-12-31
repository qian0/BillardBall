// Headless unit tests for AimPath (no OpenGL/GLFW context required).
#include <cmath>
#include <iostream>
#include <vector>

#include "AimPath.hpp"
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

static float sumSegmentLengths(const std::vector<glm::vec3> &verts)
{
    float total = 0.0f;
    for (size_t i = 0; i + 1 < verts.size(); i += 2) {
        total += glm::length(verts[i + 1] - verts[i]);
    }
    return total;
}

static bool allWithinBounds(const std::vector<glm::vec3> &verts, float expectedY)
{
    const float minX = -Table::kLength * 0.5f + Table::kBallR - 1e-4f;
    const float maxX =  Table::kLength * 0.5f - Table::kBallR + 1e-4f;
    const float minZ = -Table::kWidth  * 0.5f + Table::kBallR - 1e-4f;
    const float maxZ =  Table::kWidth  * 0.5f - Table::kBallR + 1e-4f;

    for (const glm::vec3 &v : verts) {
        if (v.x < minX || v.x > maxX || v.z < minZ || v.z > maxZ) {
            return false;
        }
        if (std::abs(v.y - expectedY) > 1e-4f) {
            return false;
        }
    }
    return true;
}

static void testTotalLengthStraightAndAngled()
{
    // Straight along +X from center: hits +X cushion and bounces back.
    {
        AimPathResult r = computeAimPath(
            glm::vec3(0.0f, Table::kBallR, 0.0f),
            glm::vec2(1.0f, 0.0f),
            10.0f
        );
        CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
        CHECK(r.bounceCount >= 1);
        CHECK(r.solidVerts.size() % 2 == 0);
        CHECK(std::abs(sumSegmentLengths(r.solidVerts) - Table::kLength) < 1e-3f);
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }

    // Angled shot producing multiple cushion bounces.
    {
        AimPathResult r = computeAimPath(
            glm::vec3(-2.0f, Table::kBallR, 0.5f),
            glm::vec2(1.0f, 1.3f),
            10.0f
        );
        CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
        CHECK(r.bounceCount >= 2);
        CHECK(std::abs(sumSegmentLengths(r.solidVerts) - Table::kLength) < 1e-3f);
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }
}

static void testCushionReflectionAccuracy()
{
    const float maxZ = Table::kWidth * 0.5f - Table::kBallR;

    // Aim at 45 degrees toward the +Z cushion from (0, 0).
    // Hit point must be (maxZ, maxZ), and reflected segment must head toward (+X, -Z) at 45 degrees.
    AimPathResult r = computeAimPath(
        glm::vec3(0.0f, Table::kBallR, 0.0f),
        glm::vec2(1.0f, 1.0f),
        10.0f
    );
    CHECK(r.solidVerts.size() >= 4);
    if (r.solidVerts.size() >= 4) {
        const glm::vec3 bouncePt = r.solidVerts[1];
        CHECK(std::abs(bouncePt.x - maxZ) < 1e-3f);
        CHECK(std::abs(bouncePt.z - maxZ) < 1e-3f);

        const glm::vec3 inDir  = glm::normalize(r.solidVerts[1] - r.solidVerts[0]);
        const glm::vec3 outDir = glm::normalize(r.solidVerts[3] - r.solidVerts[2]);
        CHECK(std::abs(outDir.x - inDir.x) < 1e-3f);
        CHECK(std::abs(outDir.z + inDir.z) < 1e-3f);
    }

    // Exact corner hit: from (maxX - 1, maxZ - 1) aiming (+1, +1) must reflect back (-1, -1)
    // when pocket stopping is disabled.
    const float maxX = Table::kLength * 0.5f - Table::kBallR;
    AimPathConfig noPocketCfg;
    noPocketCfg.stopAtPockets = false;
    AimPathResult corner = computeAimPath(
        glm::vec3(maxX - 1.0f, Table::kBallR, maxZ - 1.0f),
        glm::vec2(1.0f, 1.0f),
        10.0f,
        noPocketCfg
    );
    CHECK(corner.solidVerts.size() >= 4);
    if (corner.solidVerts.size() >= 4) {
        const glm::vec3 bouncePt = corner.solidVerts[1];
        CHECK(std::abs(bouncePt.x - maxX) < 1e-3f);
        CHECK(std::abs(bouncePt.z - maxZ) < 1e-3f);

        const glm::vec3 outDir = glm::normalize(corner.solidVerts[3] - corner.solidVerts[2]);
        CHECK(outDir.x < -0.7f);
        CHECK(outDir.z < -0.7f);
    }
}

static void testPowerSolidDashedSplit()
{
    const glm::vec3 start(-1.0f, Table::kBallR, 0.2f);
    const glm::vec2 dir(0.8f, 0.6f);

    // power = 0 -> zero solid length, all dashed.
    {
        AimPathResult r = computeAimPath(start, dir, 0.0f);
        CHECK(r.solidLength == 0.0f);
        CHECK(r.solidVerts.empty());
        CHECK(!r.dashedVerts.empty());
        CHECK(r.dashedVerts.size() % 2 == 0);
        CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
        CHECK(allWithinBounds(r.dashedVerts, Table::kBallR));
    }

    // power = 5 -> half table length solid, remaining half dashed.
    {
        AimPathResult r = computeAimPath(start, dir, 5.0f);
        const float expectedSolid = Table::kLength * 0.5f;
        CHECK(std::abs(r.solidLength - expectedSolid) < 1e-3f);
        CHECK(std::abs(sumSegmentLengths(r.solidVerts) - expectedSolid) < 1e-3f);
        CHECK(!r.dashedVerts.empty());
        CHECK(r.dashedVerts.size() % 2 == 0);
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
        CHECK(allWithinBounds(r.dashedVerts, Table::kBallR));
    }

    // power = 10 -> full table length solid, zero dashed segments.
    {
        AimPathResult r = computeAimPath(start, dir, 10.0f);
        CHECK(std::abs(r.solidLength - Table::kLength) < 1e-3f);
        CHECK(std::abs(sumSegmentLengths(r.solidVerts) - Table::kLength) < 1e-3f);
        CHECK(r.dashedVerts.empty());
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }
}

static void testDegenerateAimDir()
{
    AimPathResult r = computeAimPath(
        glm::vec3(0.0f, Table::kBallR, 0.0f),
        glm::vec2(0.0f, 0.0f),
        5.0f
    );
    CHECK(r.solidVerts.empty());
    CHECK(r.dashedVerts.empty());
    CHECK(r.totalLength == 0.0f);
    CHECK(r.solidLength == 0.0f);
    CHECK(r.bounceCount == 0);
}

static void testCustomLineY()
{
    AimPathConfig cfg;
    cfg.lineY = Table::kBallR + 0.01f;
    AimPathResult r = computeAimPath(
        glm::vec3(0.0f, Table::kBallR, 0.0f),
        glm::vec2(1.0f, 0.5f),
        5.0f,
        cfg
    );
    CHECK(allWithinBounds(r.solidVerts, cfg.lineY));
    CHECK(allWithinBounds(r.dashedVerts, cfg.lineY));
}

static void testMaxBouncesCap()
{
    const float maxX = Table::kLength * 0.5f - Table::kBallR;

    // maxBounces = 0: straight shot from center stops at the +X cushion without bouncing.
    {
        AimPathConfig cfg;
        cfg.maxBounces = 0;
        AimPathResult r = computeAimPath(
            glm::vec3(0.0f, Table::kBallR, 0.0f),
            glm::vec2(1.0f, 0.0f),
            10.0f,
            cfg
        );
        CHECK(r.bounceCount == 0);
        CHECK(std::abs(r.totalLength - maxX) < 1e-3f);
        CHECK(r.solidVerts.size() == 2);
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }

    // maxBounces = 2: angled shot that would otherwise bounce many times stops after 2 bounces.
    {
        AimPathConfig cfg;
        cfg.totalLength = 40.0f;
        cfg.maxBounces = 2;
        AimPathResult r = computeAimPath(
            glm::vec3(0.0f, Table::kBallR, 0.0f),
            glm::vec2(0.3f, 1.0f),
            10.0f,
            cfg
        );
        CHECK(r.bounceCount == 2);
        CHECK(r.solidVerts.size() == 6); // 3 segments = 2 bounces
        CHECK(r.totalLength < cfg.totalLength);
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }
}

static void testContinuousDashPhaseAcrossBounce()
{
    // Start 0.10m from +X cushion aiming straight +X with power=0 (all dashed).
    // With dashLen=0.20, gapLen=0.15:
    // - Before bounce (dist [0, 0.10]): partial dash of length 0.10 ending at +X cushion.
    // - After bounce (dist [0.10, 0.20]): continuation dash of length 0.10 starting at +X cushion.
    // Their sum must equal dashLen (0.20), proving phase does not reset at the cushion.
    const float maxX = Table::kLength * 0.5f - Table::kBallR;
    AimPathConfig cfg;
    cfg.dashLen = 0.20f;
    cfg.gapLen = 0.15f;
    AimPathResult r = computeAimPath(
        glm::vec3(maxX - 0.10f, Table::kBallR, 0.0f),
        glm::vec2(1.0f, 0.0f),
        0.0f,
        cfg
    );
    CHECK(r.dashedVerts.size() >= 4);
    if (r.dashedVerts.size() >= 4) {
        const float preLen = glm::length(r.dashedVerts[1] - r.dashedVerts[0]);
        const float postLen = glm::length(r.dashedVerts[3] - r.dashedVerts[2]);
        CHECK(std::abs(r.dashedVerts[1].x - maxX) < 1e-4f);
        CHECK(std::abs(r.dashedVerts[2].x - maxX) < 1e-4f);
        CHECK(std::abs(preLen - 0.10f) < 1e-3f);
        CHECK(std::abs(postLen - 0.10f) < 1e-3f);
        CHECK(std::abs((preLen + postLen) - cfg.dashLen) < 1e-3f);
    }
}

static void testStartOnCushionAimingOutward()
{
    const float maxX = Table::kLength * 0.5f - Table::kBallR;

    // Default maxBounces: reflects immediately inward and produces full path length.
    {
        AimPathResult r = computeAimPath(
            glm::vec3(maxX, Table::kBallR, 0.0f),
            glm::vec2(1.0f, 0.0f),
            10.0f
        );
        CHECK(r.bounceCount >= 1);
        CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
        CHECK(r.solidVerts.size() >= 2);
        if (r.solidVerts.size() >= 2) {
            CHECK(r.solidVerts[1].x < r.solidVerts[0].x);
        }
        CHECK(allWithinBounds(r.solidVerts, Table::kBallR));
    }

    // maxBounces = 0: cannot perform the immediate boundary reflection.
    {
        AimPathConfig cfg;
        cfg.maxBounces = 0;
        AimPathResult r = computeAimPath(
            glm::vec3(maxX, Table::kBallR, 0.0f),
            glm::vec2(1.0f, 0.0f),
            10.0f,
            cfg
        );
        CHECK(r.bounceCount == 0);
        CHECK(r.totalLength == 0.0f);
        CHECK(r.solidVerts.empty());
        CHECK(r.dashedVerts.empty());
    }
}

static void testOutOfRangePowerClamping()
{
    const glm::vec3 start(0.0f, Table::kBallR, 0.0f);
    const glm::vec2 dir(1.0f, 0.3f);

    // Negative power clamps to 0.
    {
        AimPathResult r = computeAimPath(start, dir, -5.0f);
        CHECK(r.solidLength == 0.0f);
        CHECK(r.solidVerts.empty());
        CHECK(!r.dashedVerts.empty());
        CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
    }

    // Power above maxPower clamps to full totalLength.
    {
        AimPathResult r = computeAimPath(start, dir, 25.0f);
        CHECK(std::abs(r.solidLength - Table::kLength) < 1e-3f);
        CHECK(std::abs(sumSegmentLengths(r.solidVerts) - Table::kLength) < 1e-3f);
        CHECK(r.dashedVerts.empty());
    }
}

static void testStopsAtObstacleBallHeadOn()
{
    const glm::vec3 start(0.0f, Table::kBallR, 0.0f);
    const std::vector<AimObstacle> obs = {
        { glm::vec2(1.5f, 0.0f), Table::kBallR }
    };
    AimPathResult r = computeAimPath(start, glm::vec2(1.0f, 0.0f), 10.0f, AimPathConfig{}, obs);
    const float expectedDist = 1.5f - 2.0f * Table::kBallR;
    CHECK(r.bounceCount == 0);
    CHECK(std::abs(r.totalLength - expectedDist) < 1e-3f);
    CHECK(std::abs(sumSegmentLengths(r.solidVerts) - expectedDist) < 1e-3f);
    CHECK(r.dashedVerts.empty());
    CHECK(r.solidVerts.size() == 2);
}

static void testStopsAtPocketEntry()
{
    // Aim straight into the top side pocket at (0, -kWidth/2).
    const float sidePocketZ = -Table::kWidth * 0.5f;
    const glm::vec3 start(0.0f, Table::kBallR, 0.0f);
    AimPathResult side = computeAimPath(start, glm::vec2(0.0f, -1.0f), 10.0f);
    const float expectedSideDist = std::abs(sidePocketZ) - Table::kPocketR;
    CHECK(side.bounceCount == 0);
    CHECK(std::abs(side.totalLength - expectedSideDist) < 1e-3f);
    CHECK(side.solidVerts.size() == 2);

    // Aim straight into the (+X, +Z) corner pocket.
    const float cornerX = Table::kLength * 0.5f;
    const float cornerZ = Table::kWidth  * 0.5f;
    const glm::vec3 cornerStart(cornerX - 1.5f, Table::kBallR, cornerZ - 1.5f);
    AimPathResult corner = computeAimPath(cornerStart, glm::vec2(1.0f, 1.0f), 10.0f);
    const float expectedCornerDist = std::hypot(1.5f, 1.5f) - Table::kPocketR;
    CHECK(corner.bounceCount == 0);
    CHECK(std::abs(corner.totalLength - expectedCornerDist) < 1e-3f);
    CHECK(corner.solidVerts.size() == 2);
}

static void testMissesOffAxisObstacleBall()
{
    const glm::vec3 start(0.0f, Table::kBallR, 0.0f);
    // Offset laterally by 0.25m (> 2 * kBallR = 0.20m) so the ray passes cleanly beside it.
    const std::vector<AimObstacle> obs = {
        { glm::vec2(1.5f, 0.25f), Table::kBallR }
    };
    AimPathResult r = computeAimPath(start, glm::vec2(1.0f, 0.0f), 10.0f, AimPathConfig{}, obs);
    CHECK(std::abs(r.totalLength - Table::kLength) < 1e-3f);
    CHECK(r.bounceCount >= 1);
}

static void testCloseTargetEnforcesMinLength()
{
    const glm::vec3 start(0.0f, Table::kBallR, 0.0f);
    // Obstacle ball center-to-center distance = 0.25f -> contact distance = 0.05f (< 4 * kBallR = 0.40f).
    const std::vector<AimObstacle> obs = {
        { glm::vec2(0.25f, 0.0f), Table::kBallR }
    };
    const float expectedMin = 4.0f * Table::kBallR;
    AimPathResult r = computeAimPath(start, glm::vec2(1.0f, 0.0f), 10.0f, AimPathConfig{}, obs);
    CHECK(r.bounceCount == 0);
    CHECK(std::abs(r.totalLength - expectedMin) < 1e-3f);
    CHECK(std::abs(sumSegmentLengths(r.solidVerts) - expectedMin) < 1e-3f);
    CHECK(r.dashedVerts.empty());
    CHECK(r.solidVerts.size() == 2);
}

int main()
{
    testTotalLengthStraightAndAngled();
    testCushionReflectionAccuracy();
    testPowerSolidDashedSplit();
    testDegenerateAimDir();
    testCustomLineY();
    testMaxBouncesCap();
    testContinuousDashPhaseAcrossBounce();
    testStartOnCushionAimingOutward();
    testOutOfRangePowerClamping();
    testStopsAtObstacleBallHeadOn();
    testStopsAtPocketEntry();
    testMissesOffAxisObstacleBall();
    testCloseTargetEnforcesMinLength();

    if (gFailures > 0) {
        std::cerr << gFailures << " aim path test(s) failed\n";
        return 1;
    }
    std::cout << "All aim path tests passed\n";
    return 0;
}
