#include "AimPath.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

inline glm::vec3 toPoint3D(const glm::vec2 &p, float y, float minX, float maxX, float minZ, float maxZ)
{
    return glm::vec3(
        glm::clamp(p.x, minX, maxX),
        y,
        glm::clamp(p.y, minZ, maxZ)
    );
}

void appendDashedSegment(
    std::vector<glm::vec3> &outVerts,
    const glm::vec2 &segStart,
    const glm::vec2 &dir,
    float segStartDist,
    float segEndDist,
    float solidLength,
    float dashLen,
    float gapLen,
    float lineY,
    float minX, float maxX, float minZ, float maxZ)
{
    const float dashStart = std::max(segStartDist, solidLength);
    const float dashEnd   = segEndDist;
    if (dashEnd <= dashStart + 1e-6f || dashLen <= 0.0f) {
        return;
    }

    const float period = dashLen + std::max(0.0f, gapLen);
    if (period <= 1e-6f) {
        return;
    }

    if (gapLen <= 0.0f) {
        const glm::vec2 p0 = segStart + dir * (dashStart - segStartDist);
        const glm::vec2 p1 = segStart + dir * (dashEnd - segStartDist);
        outVerts.push_back(toPoint3D(p0, lineY, minX, maxX, minZ, maxZ));
        outVerts.push_back(toPoint3D(p1, lineY, minX, maxX, minZ, maxZ));
        return;
    }

    // Continuous phase measured from solidLength so dashes wrap cleanly across bounces.
    const float uStart = dashStart - solidLength;
    const float uEnd   = dashEnd - solidLength;
    float k = std::floor(uStart / period);

    while (k * period < uEnd - 1e-6f) {
        const float onStart = std::max(uStart, k * period);
        const float onEnd   = std::min(uEnd,   k * period + dashLen);
        if (onEnd > onStart + 1e-6f) {
            const float d0 = (onStart + solidLength) - segStartDist;
            const float d1 = (onEnd   + solidLength) - segStartDist;
            const glm::vec2 p0 = segStart + dir * d0;
            const glm::vec2 p1 = segStart + dir * d1;
            outVerts.push_back(toPoint3D(p0, lineY, minX, maxX, minZ, maxZ));
            outVerts.push_back(toPoint3D(p1, lineY, minX, maxX, minZ, maxZ));
        }
        k += 1.0f;
    }
}

void reflectOnCushion(glm::vec2 &pos, glm::vec2 &dir,
                      float tX, float tZ, float tieEps,
                      float minX, float maxX, float minZ, float maxZ,
                      int &bounces)
{
    const bool hitX = (tX <= tZ + tieEps);
    const bool hitZ = (tZ <= tX + tieEps);
    if (hitX) {
        dir.x = -dir.x;
        pos.x = (dir.x < 0.0f) ? maxX : minX;
    }
    if (hitZ) {
        dir.y = -dir.y;
        pos.y = (dir.y < 0.0f) ? maxZ : minZ;
    }
    ++bounces;
}

// Returns smallest non-negative t where |(origin + t*dir) - center| == radius,
// or +inf if no forward intersection exists. If already strictly inside, returns 0.
// If on boundary moving away or tangentially, returns +inf.
float rayCircleHit(const glm::vec2 &origin, const glm::vec2 &dir,
                   const glm::vec2 &center, float radius)
{
    const float kInf = std::numeric_limits<float>::infinity();
    const glm::vec2 oc = origin - center;
    const float b = glm::dot(oc, dir);
    const float c = glm::dot(oc, oc) - radius * radius;

    if (c < -1e-6f) {
        return 0.0f;
    }
    if (c <= 1e-6f && b >= -1e-6f) {
        return kInf;
    }
    if (b > 0.0f && c > 0.0f) {
        return kInf;
    }

    const float disc = b * b - c;
    if (disc < 0.0f) {
        return kInf;
    }
    const float t = -b - std::sqrt(disc);
    if (t < 0.0f) {
        return (c <= 1e-6f) ? 0.0f : kInf;
    }
    return t;
}

} // namespace

AimPathResult computeAimPath(
    const glm::vec3 &startPos,
    const glm::vec2 &aimDir,
    float power,
    const AimPathConfig &config,
    const std::vector<AimObstacle> &obstacles)
{
    AimPathResult result;

    const float dirLen = glm::length(aimDir);
    if (!std::isfinite(dirLen) || dirLen < 1e-6f || config.totalLength <= 0.0f) {
        return result;
    }

    const float minX = -Table::kLength * 0.5f + Table::kBallR;
    const float maxX =  Table::kLength * 0.5f - Table::kBallR;
    const float minZ = -Table::kWidth  * 0.5f + Table::kBallR;
    const float maxZ =  Table::kWidth  * 0.5f - Table::kBallR;

    glm::vec2 pos(
        glm::clamp(startPos.x, minX, maxX),
        glm::clamp(startPos.z, minZ, maxZ)
    );
    glm::vec2 dir = aimDir / dirLen;

    const float powerFrac = (config.maxPower > 0.0f)
        ? glm::clamp(power / config.maxPower, 0.0f, 1.0f)
        : 0.0f;
    const float solidLength = config.totalLength * powerFrac;
    result.solidLength = solidLength;

    const float kEps = 1e-6f;
    const float kTieEps = 1e-5f;
    const float kInf = std::numeric_limits<float>::infinity();

    float remaining = config.totalLength;
    float traveled  = 0.0f;
    int bounces     = 0;

    while (remaining > 1e-5f) {
        float tX = kInf;
        if (dir.x > kEps) {
            tX = (maxX - pos.x) / dir.x;
        } else if (dir.x < -kEps) {
            tX = (minX - pos.x) / dir.x;
        }

        float tZ = kInf;
        if (dir.y > kEps) {
            tZ = (maxZ - pos.y) / dir.y;
        } else if (dir.y < -kEps) {
            tZ = (minZ - pos.y) / dir.y;
        }

        tX = std::max(0.0f, tX);
        tZ = std::max(0.0f, tZ);

        const float tCushion = std::min(tX, tZ);

        // Earliest pocket entry along this ray segment.
        float tPocket = kInf;
        if (config.stopAtPockets) {
            for (const Table::Pocket &pk : Table::kPockets) {
                const float t = rayCircleHit(pos, dir, glm::vec2(pk.x, pk.z), Table::kPocketR);
                if (t < tPocket) {
                    tPocket = t;
                }
            }
        }

        // Earliest obstacle ball contact along this ray segment.
        float tBall = kInf;
        for (const AimObstacle &ob : obstacles) {
            const float t = rayCircleHit(pos, dir, ob.posXZ, ob.radius + Table::kBallR);
            if (t < tBall) {
                tBall = t;
            }
        }

        const float tStop = std::min(tPocket, tBall);
        const float tHit  = std::min(tCushion, tStop);
        if (!std::isfinite(tHit)) {
            break;
        }

        // Stop immediately if we are already touching/inside a pocket or obstacle ball.
        // Still enforce minLength (2 ball diameters by default) so the aim line stays visible.
        const float minTarget = (config.minLength > 0.0f)
            ? std::min(config.minLength, config.totalLength)
            : 0.0f;

        if (tStop <= kEps && tStop <= tCushion + kEps) {
            const float segLen = (traveled < minTarget) ? (minTarget - traveled) : 0.0f;
            if (segLen > kEps) {
                const float segEndDist = traveled + segLen;
                if (solidLength > traveled + kEps) {
                    const float sEnd = std::min(segEndDist, solidLength);
                    if (sEnd > traveled + kEps) {
                        const glm::vec2 p1 = pos + dir * (sEnd - traveled);
                        result.solidVerts.push_back(toPoint3D(pos, config.lineY, minX, maxX, minZ, maxZ));
                        result.solidVerts.push_back(toPoint3D(p1,  config.lineY, minX, maxX, minZ, maxZ));
                    }
                }
                if (segEndDist > solidLength + kEps) {
                    appendDashedSegment(
                        result.dashedVerts,
                        pos, dir,
                        traveled, segEndDist,
                        solidLength,
                        config.dashLen, config.gapLen,
                        config.lineY,
                        minX, maxX, minZ, maxZ
                    );
                }
                traveled = segEndDist;
            }
            break;
        }

        // Handle immediate boundary reflection (e.g., ball already resting on a cushion
        // aiming outward) without emitting a zero-length segment.
        if (tCushion <= kEps) {
            if (bounces >= config.maxBounces) {
                break;
            }
            reflectOnCushion(pos, dir, tX, tZ, kTieEps, minX, maxX, minZ, maxZ, bounces);
            continue;
        }

        const bool hitTerminal = (tStop <= remaining + kEps && tStop <= tCushion + kTieEps);
        float segLen = std::min(tHit, remaining);
        if (hitTerminal && traveled + segLen < minTarget) {
            segLen = minTarget - traveled;
        }
        const float segEndDist = traveled + segLen;

        // Solid portion: overlap of [traveled, segEndDist] with [0, solidLength].
        if (solidLength > traveled + kEps) {
            const float sEnd = std::min(segEndDist, solidLength);
            if (sEnd > traveled + kEps) {
                const glm::vec2 p1 = pos + dir * (sEnd - traveled);
                result.solidVerts.push_back(toPoint3D(pos, config.lineY, minX, maxX, minZ, maxZ));
                result.solidVerts.push_back(toPoint3D(p1,  config.lineY, minX, maxX, minZ, maxZ));
            }
        }

        // Dashed portion: overlap of [traveled, segEndDist] with [solidLength, totalLength].
        if (segEndDist > solidLength + kEps) {
            appendDashedSegment(
                result.dashedVerts,
                pos, dir,
                traveled, segEndDist,
                solidLength,
                config.dashLen, config.gapLen,
                config.lineY,
                minX, maxX, minZ, maxZ
            );
        }

        pos = pos + dir * segLen;
        pos.x = glm::clamp(pos.x, minX, maxX);
        pos.y = glm::clamp(pos.y, minZ, maxZ);
        traveled  = segEndDist;
        remaining = config.totalLength - traveled;

        if (hitTerminal || remaining <= 1e-5f || bounces >= config.maxBounces) {
            break;
        }

        // Reflect off whichever cushion(s) were hit (both for corner hits).
        reflectOnCushion(pos, dir, tX, tZ, kTieEps, minX, maxX, minZ, maxZ, bounces);
    }

    result.totalLength = traveled;
    result.bounceCount = bounces;
    return result;
}
