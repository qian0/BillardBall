# ADR 0002: M6 Rolling Friction, Spin State, and Cue Strike API

- **Status:** `approved` (authorized in autonomous session)
- **Date:** 2026-12-28
- **Scope:** `product`
- **Backlog Ref / Source:** `0007`
- **Conflicts / Supersedes:** `none`
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

M4/M5 physics use pure linear velocity damping (`kDamping = 0.9975f`) and synthesize rolling rotation from linear speed. M6 replaces that stub with physically grounded sliding friction, rolling friction, exact sliding→rolling transition, angular velocity state, partial spin transfer on ball-ball collisions, and top-spin/back-spin cue strikes.

## Proposed Design

- `src/Physics.hpp`:
  - Add `glm::vec3 angVel = glm::vec3(0.0f);` to `BallState` (default-initialized so existing aggregate initializers remain valid).
  - Add `static void applyCueStrike(BallState &ball, glm::vec2 dirXZ, float speed, float topSpin = 0.0f);` to apply linear shot velocity plus optional follow/draw spin (`topSpin` clamped to `[-1, 1]`).
  - Add physics constants tuned for the 9.0-unit table (`kGravity`, `kSlidingFriction`, `kRollingFriction`, `kSpinDrag`, `kSlipThreshold`, `kBallBallFriction`).
- `src/Physics.cpp`:
  - Contact-point slip velocity `v_c = (v_x + w_z * R, 0, v_z - w_x * R)`.
  - Exact effective-mass friction clamp (`2/7 * |v_c|`) so sliding transitions cleanly to rolling without oscillation.
  - Orientation quaternion integrated directly from `angVel`.
  - Subtle tangential spin transfer on ball-ball collisions.
  - Side-spin (`angVel.y`) damped smoothly toward 0.
- `src/main.cpp`:
  - `Up`/`Down` arrow keys adjust `spin` (`[-1, 1]`) while aiming; Space invokes `Physics::applyCueStrike`.
  - Window title displays current power & spin percentage.
- `unit_tests/core/test_physics.cpp`:
  - Add headless tests verifying sliding→rolling transition, follow vs. draw final position difference, spin transfer/conservation sanity, and `allAtRest()` checking angular velocity decay.

## Gate Questions (Human Sign-Off)

1. **Public contract change (`src/Physics.hpp`):** Add `angVel` (defaulted) and `applyCueStrike()` to `Physics`?
   - **Option A (Recommended):** Approve default-initialized `angVel` + `applyCueStrike()` to preserve full backward compatibility with M4/M5 initializers.
   - **Option B:** Keep spin internal to `Physics.cpp` via a parallel array.

## Verification Plan

- `cmake --build build -j4` (all targets `BillardBall`, `m1`–`m5`, `test_physics`).
- `ctest --test-dir build --output-on-failure` (all M6 + M4 physics checks pass).
- **Falsification check:** A draw shot (`topSpin = -1`) and follow shot (`topSpin = +1`) with identical speed and direction must produce distinctly different final cue-ball positions, with follow travelling strictly further than center-ball and draw strictly shorter (or reversing after impact).
