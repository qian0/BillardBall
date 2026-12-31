# ADR 0006: Cue Hit-Point Widget & Side-Spin (English) Parameter

- **Status:** `proposed`
- **Date:** 2026-12-31
- **Scope:** `product`
- **Backlog Ref / Source:** `cue-hit-point-widget`
- **Conflicts / Supersedes:** `narrows ADR 0002` (extends `Physics::applyCueStrike` with a backward-compatible defaulted parameter)
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

`BillardBall` currently supports vertical follow/draw spin (`topSpin`) via `Up`/`Down` arrow keys and displays only the percentage in the window title. Real pool shots also allow hitting left or right of center ("english" / side-spin), and players benefit from an intuitive visual indicator of where the cue tip strikes the cue ball.

`Physics::step()` already decays vertical angular velocity (`angVel.y`) via `kSpinDrag` and couples angular velocity on ball-ball collisions via `kBallBallFriction`.

**Goal:**
1. Extend `Physics::applyCueStrike` with a backward-compatible defaulted 5th parameter `float sideSpin = 0.0f`.
2. Add a top-right screen-space cue ball hit-point widget (`CueHitOverlay`) showing the white cue ball, center crosshairs, and a red tip-contact dot, reusing the existing `shaders/overlay.vert` / `shaders/overlay.frag` shader.
3. Map all 4 arrow keys (`Up`/`Down`/`Left`/`Right`) to adjust `(spinSide, spinTop)` clamped to the unit disk so the hit-point dot never leaves the cue ball boundary.

**Non-goals:** Changing `GameState::windowTitle` signature, modifying cushion throw physics for side-spin, or adding new third-party dependencies/shaders.

## Proposed Design

- **`src/Physics.hpp` & `src/Physics.cpp`:**
  - Change signature to:
    ```cpp
    static void applyCueStrike(BallState &ball, glm::vec2 dirXZ, float speed,
                               float topSpin = 0.0f, float sideSpin = 0.0f);
    ```
  - Clamp both `topSpin` and `sideSpin` to `[-1.0f, 1.0f]`.
  - Keep `topSpin` axis calculation unchanged, boosted from `1.6f` to `maxSpinOmega = (speed / ball.radius) * 3.0f` so full draw (`topSpin = -1.0f`) visibly reverses on open felt.
  - Set vertical angular velocity: `float maxSideOmega = (speed / ball.radius) * 0.5f; ball.angVel.y = clampedSideSpin * maxSideOmega;` (right-of-center positive `sideSpin` induces counter-clockwise spin viewed from above, i.e., positive `angVel.y` in right-handed Y-up coordinates, so a straight-on cushion bounce rebounds to the shooter's right).
  - Add `applyCushionBounce` helper coupling `angVel.y` into tangential velocity during all 4 rail reflections using the exact 3D cross product (`kCushionFriction = 0.25f`).
  - Tune `kSpinDrag` from `1.20f` to `15.0f` rad/s² so even a max-power (`10.0`), max-sidespin (`1.0`) shot (`50 rad/s`) settles within `~3.3s` instead of stalling `TurnPhase::InMotion` for >2 minutes, and snap residual `angVel.y` to `0.0f` when below `kAngRestThreshold` in the rest-snap block.
- **`src/CueHitOverlay.hpp` & `src/CueHitOverlay.cpp`:**
  - Renders a compact dark translucent card with subtle gold border in the top-right corner, matching `HelpOverlay`'s visual style.
  - Draws a white filled cue ball circle with subtle outline ring, center crosshairs, and a red dot at `(centerX + spinSide * maxDotRadius, centerY - spinTop * maxDotRadius)`.
  - Adds `drawPowerBar` along the right edge directly below the cue hit-point card (slim bottom-to-top green→yellow→red fill bar), while `computeAimPath` receives `0.0f` so the entire reflected aim line is dashed.
  - Reuses `shaders/overlay.vert` / `shaders/overlay.frag` and cleanly saves/restores OpenGL state (`GL_DEPTH_TEST`, `GL_CULL_FACE`, `GL_BLEND`, blend func).
- **`src/main.cpp` & `src/HelpOverlay.cpp`:**
  - Replace `AppContext::spin` with `spinTop` and `spinSide`, clamped to the unit disk (`hypot(spinSide, spinTop) <= 1.0f`).
  - Pass `ctx.spinTop` to `game->windowTitle(ctx.power, ctx.spinTop)` to keep `GameState.hpp` unchanged.
  - Wire 4-way arrow keys, update `fireShot`, debug logging, startup stdout hint, and `HelpOverlay` controls row.
- **`unit_tests/core/test_physics.cpp`:**
  - Add headless checks for default `sideSpin`, sign convention of `angVel.y`, and decay under `Physics::step()`.

**Tradeoffs:**
- Keeping `GameState::windowTitle` unchanged avoids touching rules/state headers in this PR; the top-right widget serves as the canonical visual indicator for combined `(side, top)` spin.
- Clamping `(spinSide, spinTop)` to the unit disk prevents impossible off-ball strikes while preserving the full range of follow, draw, and english.

## Gate Questions (Human Sign-Off)

1. **`Physics::applyCueStrike` signature change:** Add a backward-compatible defaulted 5th parameter `float sideSpin = 0.0f`?
   - **Option A (Recommended):** Approve the defaulted 5th parameter; all existing 4-argument callers continue to compile and produce `angVel.y == 0.0f`.
   - **Option B:** Keep `applyCueStrike` at 4 arguments and introduce a separate `applySideSpin()` helper.
2. **Side-spin sign convention:** Map positive `sideSpin` (right of center) to negative `angVel.y` (clockwise viewed from above in Y-up coordinates)?
   - **Option A (Recommended):** Yes — matches physical cue-tip offset on the right side of the cue ball in a right-handed Y-up frame.
   - **Option B:** Invert the sign so positive `sideSpin` produces positive `angVel.y`.
3. **Widget visibility:** Keep `CueHitOverlay` visible during all turn phases (drawn beneath `HelpOverlay` when toggled)?
   - **Option A (Recommended):** Yes — players can see their selected hit point at all times in the top-right corner.
   - **Option B:** Render only during `TurnPhase::Aiming`.

## Verification Plan

```bash
cmake -S /dev/shm/billardball-wt-hitpoint -B /dev/shm/billardball-build-hitpoint -DBUILD_TESTS=ON -DFETCHCONTENT_SOURCE_DIR_GLM=/home/qp/project/BillardBall/build/_deps/glm-src
cmake --build /dev/shm/billardball-build-hitpoint -j4
ctest --test-dir /dev/shm/billardball-build-hitpoint --output-on-failure
```

- **Falsification check:** Calling `applyCueStrike(ball, {1, 0}, 4.0f, 0.0f, 1.0f)` must yield `ball.angVel.y < 0.0f`, calling with `sideSpin = -1.0f` must yield `ball.angVel.y > 0.0f`, and stepping `Physics::step()` must strictly decrease `std::abs(ball.angVel.y)` toward `0.0f`.
