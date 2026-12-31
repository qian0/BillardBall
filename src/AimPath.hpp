#pragma once

#include <glm/glm.hpp>
#include <vector>

#include "Table.hpp"

// Result of computing an extended cue-ball aim path with cushion reflections.
struct AimPathResult
{
    std::vector<glm::vec3> solidVerts;  // pairs of vertices for GL_LINES, arc length [0, solidLength]
    std::vector<glm::vec3> dashedVerts; // pairs of vertices for GL_LINES, arc length [solidLength, totalLength]
    float totalLength = 0.0f;
    float solidLength = 0.0f;
    int bounceCount   = 0;
};

// Minimal obstacle representation (e.g., an active non-cue ball on the table).
struct AimObstacle
{
    glm::vec2 posXZ;
    float radius;
};

struct AimPathConfig
{
    float totalLength = Table::kLength;
    float minLength   = 4.0f * Table::kBallR; // 2 ball diameters minimum when stopping at a close target
    float maxPower    = 10.0f;
    float dashLen     = 0.20f;
    float gapLen      = 0.15f;
    float lineY       = Table::kBallR;
    int maxBounces    = 16;
    bool stopAtPockets = true;
};

// Computes a cue-ball aim path inside the playing surface center-of-ball bounds,
// stopping immediately on the first ball contact or pocket entry (when enabled),
// or reflecting off cushions up to config.maxBounces times until config.totalLength.
// Splits arc length into solid [0, solidLength] and dashed [solidLength, totalLength]
// segments where solidLength = totalLength * clamp(power / maxPower, 0, 1).
AimPathResult computeAimPath(
    const glm::vec3 &startPos,
    const glm::vec2 &aimDir,
    float power,
    const AimPathConfig &config = AimPathConfig{},
    const std::vector<AimObstacle> &obstacles = {});
