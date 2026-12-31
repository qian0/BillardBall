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

    // Exact corner hit: from (maxX - 1, maxZ - 1) aiming (+1, +1) must reflect back (-1, -1).
    const float maxX = Table::kLength * 0.5f - Table::kBallR;
    AimPathResult corner = computeAimPath(
        glm::vec3(maxX - 1.0f, Table::kBallR, maxZ - 1.0f),
        glm::vec2(1.0f, 1.0f),
        10.0f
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

int main()
{
    testTotalLengthStraightAndAngled();
    testCushionReflectionAccuracy();
    testPowerSolidDashedSplit();
    testDegenerateAimDir();
    testCustomLineY();

    if (gFailures > 0) {
        std::cerr << gFailures << " aim path test(s) failed\n";
        return 1;
    }
    std::cout << "All aim path tests passed\n";
    return 0;
}
