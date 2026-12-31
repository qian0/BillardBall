#include "Physics.hpp"

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "Table.hpp"

// Applies a cue strike with optional follow (+1) / draw (-1) and side-spin/english (+1 right, -1 left).
void Physics::applyCueStrike(BallState &ball, glm::vec2 dirXZ, float speed,
                             float topSpin, float sideSpin)
{
    float len = glm::length(dirXZ);
    if (len < 1e-6f) { return; }
    glm::vec2 dir = dirXZ / len;

    float clampedTopSpin = glm::clamp(topSpin, -1.0f, 1.0f);
    float clampedSideSpin = glm::clamp(sideSpin, -1.0f, 1.0f);
    ball.vel = glm::vec3(dir.x, 0.0f, dir.y) * speed;

    // Hitting right of center (+sideSpin) imparts counter-clockwise spin viewed from above
    // (+angVel.y in right-handed Y-up coordinates), so a straight-on cushion bounce rebounds right.
    float maxSpinOmega = (speed / ball.radius) * 3.0f;
    glm::vec3 rollAxis(dir.y, 0.0f, -dir.x);
    ball.angVel = rollAxis * (clampedTopSpin * maxSpinOmega);

    float maxSideOmega = (speed / ball.radius) * 0.5f;
    ball.angVel.y = clampedSideSpin * maxSideOmega;
}

// Advances one fixed timestep: friction/integrate -> cushions -> sphere-sphere pairs.
void Physics::step()
{
    // Friction, sliding->rolling transition, integration, and orientation update.
    for (auto &b : balls) {
        if (b.pocketed || b.invMass == 0.0f) { continue; }

        // Contact-point velocity at the bottom of the ball: r_c = (0, -R, 0)
        // v_c = v_xz + omega x (0, -R, 0) = (v_x + w_z * R, 0, v_z - w_x * R)
        glm::vec3 velXZ(b.vel.x, 0.0f, b.vel.z);
        glm::vec3 slipVel(
            b.vel.x + b.angVel.z * b.radius,
            0.0f,
            b.vel.z - b.angVel.x * b.radius
        );
        float slipSpeed = glm::length(slipVel);

        if (slipSpeed > kSlipThreshold) {
            // Sliding: Coulomb friction opposes contact slip velocity.
            // Effective mass at the contact point is (2/7)m for a solid sphere,
            // so clamping the impulse to (2/7)*slipSpeed prevents overshoot/jitter.
            glm::vec3 slipDir = slipVel / slipSpeed;
            float maxDeltaV = (2.0f / 7.0f) * slipSpeed;
            float deltaV = std::min(kSlidingFriction * kGravity * kDt, maxDeltaV);
            glm::vec3 impulseXZ = -slipDir * deltaV;

            b.vel.x += impulseXZ.x;
            b.vel.z += impulseXZ.z;

            // Delta omega = (5 / (2*R)) * (r_c_hat x impulseXZ) = (5 / (2*R)) * (-iz, 0, +ix)
            float spinScale = 2.5f / b.radius;
            b.angVel.x += -impulseXZ.z * spinScale;
            b.angVel.z +=  impulseXZ.x * spinScale;
        } else {
            // Pure rolling: apply rolling resistance and enforce exact rolling constraint.
            float speed = glm::length(velXZ);
            if (speed > 0.0f) {
                float decel = kRollingFriction * kGravity * kDt;
                float newSpeed = std::max(0.0f, speed - decel);
                float ratio = newSpeed / speed;
                b.vel.x *= ratio;
                b.vel.z *= ratio;
            }
            b.angVel.x =  b.vel.z / b.radius;
            b.angVel.z = -b.vel.x / b.radius;
        }

        // Decay vertical spin (english / sidespin) toward zero.
        if (std::abs(b.angVel.y) > 0.0f) {
            float spinDecel = kSpinDrag * kDt;
            if (std::abs(b.angVel.y) <= spinDecel) {
                b.angVel.y = 0.0f;
            } else {
                b.angVel.y -= (b.angVel.y > 0.0f ? 1.0f : -1.0f) * spinDecel;
            }
        }

        // Snap tiny residual motion to zero cleanly.
        if (glm::length(glm::vec2(b.vel.x, b.vel.z)) < kRestThreshold && slipSpeed <= kSlipThreshold) {
            b.vel.x = 0.0f;
            b.vel.y = 0.0f;
            b.vel.z = 0.0f;
            b.angVel.x = 0.0f;
            b.angVel.z = 0.0f;
            if (std::abs(b.angVel.y) < kAngRestThreshold) {
                b.angVel.y = 0.0f;
            }
        }

        // Position integration.
        b.vel.y = 0.0f;
        b.pos += b.vel * kDt;
        b.pos.y = Table::kBallR;

        // Orientation integration directly from angular velocity.
        float omega = glm::length(b.angVel);
        if (omega > 1e-6f) {
            glm::vec3 axis = b.angVel / omega;
            b.rotation = glm::normalize(glm::angleAxis(omega * kDt, axis) * b.rotation);
        }
    }

    // Pocket capture check (4 corners + 2 side pockets) before cushion bounce.
    for (auto &b : balls) {
        if (b.pocketed || b.invMass == 0.0f) { continue; }
        for (const auto &pocket : Table::kPockets) {
            float dx = b.pos.x - pocket.x;
            float dz = b.pos.z - pocket.z;
            if (dx * dx + dz * dz <= Table::kPocketR * Table::kPocketR) {
                float speed = glm::length(glm::vec2(b.vel.x, b.vel.z));
                b.pocketed = true;
                b.vel = glm::vec3(0.0f);
                b.angVel = glm::vec3(0.0f);
                if (onCollision) {
                    float intensity = glm::clamp(speed / 5.0f, 0.2f, 1.0f);
                    onCollision(CollisionEvent::Pocket, intensity);
                }
                break;
            }
        }
    }

    // Cushion plane reflections with tangential spin (english) coupling — resolved before
    // sphere-sphere so balls cannot be pushed out of bounds by a collision impulse in the same step.
    constexpr float kCushionFriction = 0.25f;
    auto applyCushionBounce = [&](BallState &b, const glm::vec3 &inwardNormal, float &normalVel) {
        const float incomingSpeed = std::max(0.0f, -glm::dot(b.vel, inwardNormal));
        const float normalSign = (inwardNormal.x != 0.0f ? inwardNormal.x : inwardNormal.z);
        const float impactSpeed = incomingSpeed * kRestitution;
        normalVel = normalSign * impactSpeed;

        if (incomingSpeed > 1e-5f) {
            const float jn = (1.0f + kRestitution) * incomingSpeed;
            const glm::vec3 rc = -inwardNormal * b.radius;
            const glm::vec3 vc = b.vel + glm::cross(b.angVel, rc);
            glm::vec3 vt = vc - glm::dot(vc, inwardNormal) * inwardNormal;
            vt.y = 0.0f;
            const float tangSpeed = glm::length(vt);
            if (tangSpeed > 1e-5f) {
                const float jt = std::min(kCushionFriction * jn, tangSpeed / 3.5f);
                glm::vec3 tImp = -(vt / tangSpeed) * jt;
                tImp.y = 0.0f;
                b.vel += tImp;
                b.vel.y = 0.0f;
                const float invInertia = 2.5f / (b.radius * b.radius);
                b.angVel += glm::cross(rc, tImp) * invInertia;
            }
        }

        if (onCollision && impactSpeed > kRestThreshold) {
            onCollision(CollisionEvent::BallCushion, glm::clamp(impactSpeed / 6.0f, 0.0f, 1.0f));
        }
    };

    for (auto &b : balls) {
        if (b.pocketed || b.invMass == 0.0f) { continue; }

        const float xMin = -Table::kLength * 0.5f + b.radius;
        const float xMax =  Table::kLength * 0.5f - b.radius;
        if (b.pos.x < xMin) {
            b.pos.x = xMin;
            applyCushionBounce(b, glm::vec3(1.0f, 0.0f, 0.0f), b.vel.x);
        }
        if (b.pos.x > xMax) {
            b.pos.x = xMax;
            applyCushionBounce(b, glm::vec3(-1.0f, 0.0f, 0.0f), b.vel.x);
        }

        const float zMin = -Table::kWidth * 0.5f + b.radius;
        const float zMax =  Table::kWidth * 0.5f - b.radius;
        if (b.pos.z < zMin) {
            b.pos.z = zMin;
            applyCushionBounce(b, glm::vec3(0.0f, 0.0f, 1.0f), b.vel.z);
        }
        if (b.pos.z > zMax) {
            b.pos.z = zMax;
            applyCushionBounce(b, glm::vec3(0.0f, 0.0f, -1.0f), b.vel.z);
        }
    }

    // Sphere-sphere impulse + positional correction + partial tangential spin transfer.
    for (int i = 0; i < 16; ++i) {
        if (balls[i].pocketed || balls[i].invMass == 0.0f) { continue; }
        for (int j = i + 1; j < 16; ++j) {
            if (balls[j].pocketed || balls[j].invMass == 0.0f) { continue; }

            glm::vec3 delta = balls[j].pos - balls[i].pos;
            float dist      = glm::length(delta);
            float minDist   = balls[i].radius + balls[j].radius;

            if (dist >= minDist || dist < 1e-6f) { continue; }

            glm::vec3 n   = delta / dist;
            float overlap = minDist - dist;

            // Push apart symmetrically to prevent compounding penetration.
            balls[i].pos -= n * overlap * 0.5f;
            balls[j].pos += n * overlap * 0.5f;

            glm::vec3 relVelVec = balls[j].vel - balls[i].vel;
            float relVel = glm::dot(relVelVec, n);
            if (relVel >= 0.0f) { continue; } // already separating

            float invMassSum = balls[i].invMass + balls[j].invMass;
            float j_imp = -(1.0f + kRestitution) * relVel / invMassSum;
            balls[i].vel -= n * j_imp * balls[i].invMass;
            balls[j].vel += n * j_imp * balls[j].invMass;

            if (onCollision) {
                float intensity = glm::clamp(-relVel / 6.0f, 0.0f, 1.0f);
                if (intensity > 0.0f) {
                    onCollision(CollisionEvent::BallBall, intensity);
                }
            }

            // Partial tangential friction transfer (throw + english/roll coupling).
            glm::vec3 relContactVel =
                (balls[j].vel + glm::cross(balls[j].angVel, -n * balls[j].radius)) -
                (balls[i].vel + glm::cross(balls[i].angVel,  n * balls[i].radius));
            glm::vec3 tangent = relContactVel - glm::dot(relContactVel, n) * n;
            tangent.y = 0.0f;
            float tangSpeed = glm::length(tangent);
            if (tangSpeed > 1e-5f) {
                glm::vec3 t = tangent / tangSpeed;
                float jt = std::min(kBallBallFriction * j_imp, tangSpeed / (invMassSum * 3.5f));
                glm::vec3 tImp = -t * jt;
                tImp.y = 0.0f;

                balls[i].vel -= tImp * balls[i].invMass;
                balls[j].vel += tImp * balls[j].invMass;
                balls[i].vel.y = 0.0f;
                balls[j].vel.y = 0.0f;

                float invInertiaI = 2.5f * balls[i].invMass / (balls[i].radius * balls[i].radius);
                float invInertiaJ = 2.5f * balls[j].invMass / (balls[j].radius * balls[j].radius);
                balls[i].angVel -= glm::cross( n * balls[i].radius, tImp) * invInertiaI;
                balls[j].angVel += glm::cross(-n * balls[j].radius, tImp) * invInertiaJ;
            }
            balls[i].vel.y = 0.0f;
            balls[j].vel.y = 0.0f;
        }
    }
}

// Returns true when every active ball's linear and angular speeds are below rest thresholds.
bool Physics::allAtRest() const
{
    for (const auto &b : balls) {
        if (b.pocketed) { continue; }
        if (glm::length(b.vel) > kRestThreshold) { return false; }
        if (glm::length(b.angVel) > kAngRestThreshold) { return false; }
    }
    return true;
}

void Physics::stopAll()
{
    for (auto &b : balls) {
        if (!b.pocketed) {
            b.vel = glm::vec3(0.0f);
            b.angVel = glm::vec3(0.0f);
        }
    }
}
