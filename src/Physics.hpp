#pragma once

#include <array>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// State for a single billiard ball tracked by the physics engine.
struct BallState
{
    glm::vec3 pos;
    glm::vec3 vel;
    glm::quat rotation; // accumulated rolling rotation — identity at rest
    float radius;
    float invMass; // 1/mass; 0 for static or pocketed balls
    bool pocketed;
    glm::vec3 angVel = glm::vec3(0.0f); // angular velocity in rad/s (world space)
};

// Fixed-timestep rigid-body physics for the 16 billiard balls.
// Includes sliding friction, rolling friction, sliding->rolling transition,
// vertical spin decay, and partial spin transfer on ball-ball collisions (M6).
class Physics
{
public:
    static constexpr float kDt               = 1.0f / 120.0f;
    static constexpr float kGravity          = 9.81f;
    static constexpr float kSlidingFriction  = 0.25f;  // kinetic Coulomb friction while slipping
    static constexpr float kRollingFriction  = 0.06f;  // tuned for 9.0-unit table scale
    static constexpr float kSpinDrag         = 15.0f;  // vertical spin (english) decay rate (rad/s^2)
    static constexpr float kBallBallFriction = 0.06f;  // tangential friction for partial spin transfer
    static constexpr float kRestitution      = 0.85f;  // ball-ball and ball-cushion
    static constexpr float kSlipThreshold    = 0.01f;  // contact-point slip speed below which ball rolls
    static constexpr float kRestThreshold    = 0.005f; // linear speed threshold for rest
    static constexpr float kAngRestThreshold = 0.05f;  // angular speed threshold for rest

    enum class CollisionEvent { BallBall, BallCushion, Pocket };

    std::array<BallState, 16> balls;
    std::function<void(CollisionEvent, float intensity)> onCollision;

    // Applies a cue strike in horizontal direction dirXZ with linear speed (m/s),
    // optional follow/draw spin in [-1, 1] (+1 = top-spin, -1 = back-spin),
    // and optional side-spin/english in [-1, 1] (+1 = right of center, -1 = left of center).
    static void applyCueStrike(BallState &ball, glm::vec2 dirXZ, float speed,
                               float topSpin = 0.0f, float sideSpin = 0.0f);

    // Advances one fixed timestep: friction/integration -> cushions -> ball-ball pairs.
    void step();

    // Returns true when every active ball's linear and angular speeds are below rest thresholds.
    bool allAtRest() const;

    // Zeros residual linear and angular velocities for all active balls.
    void stopAll();
};
