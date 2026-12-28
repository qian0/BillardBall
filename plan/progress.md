# BillardBall — Progress

_Last updated: 2026-12-28_

---

## Milestones

| # | Name | Status |
|---|------|--------|
| M1 | Window + Triangle | Done |
| M2 | Sphere Renderer + Numbered Ball Texture | Done |
| M3 | Table & Static Scene | Done |
| M4 | Basic Physics (linear only) | Done |
| M5 | Cue Stick Input | Done |
| M6 | Rolling Friction & Spin | Done |
| M7 | Basic Game Rules | Done |
| M8 | Visual Polish (shader) | Done |

---

## M1 — Window + Triangle (Done)

**What was built:**
- CMakeLists.txt: GLAD (vendored), GLFW (system), GLM (FetchContent 1.0.1)
- GLFW window with OpenGL 3.3 core context, vsync, Esc-to-quit
- Minimal vertex/fragment shader pair; hard-coded triangle
- `Shader` class: loads GLSL from disk, compiles, links, typed uniform setters
- `util.hpp`: `chdirToExe()` — changes working directory to binary location
- `unit_tests/m1/m1_triangle.cpp`: standalone regression test

---

## M2 — Sphere Renderer + Numbered Ball Texture (Done)

**What was built:**
- `Mesh`: VAO/VBO/EBO wrapper; `uvSphere(rings, sectors)` — position (loc 0), normal (loc 1), UV (loc 2)
- `Camera`: spherical-coordinate orbiting camera; left drag orbits (theta/phi), right drag pans (translates target), scroll zoom
- Phong shading: ambient + diffuse + specular, single directional light
- `Texture`: uploads RGBA bitmap to GPU, generates mipmaps
- `BallTexture`: runtime numbered ball texture via `stb_truetype`; disc + centred glyph
- `unit_tests/m2/m2_ball.cpp`: standalone regression test with frozen shaders

**Key decisions:**
- Switched from equirectangular UV to **decal projection** for the number disc — equirectangular distorts a circle into an oval.
- Number centering uses `stbtt_GetCodepointBitmapBox` (tight bounding box) rather than full line height — digits have no descenders so line-height centering pushed numbers up.
- Ball texture background is transparent (alpha=0); ball colour is supplied via `uBallColor` uniform.
- Cue ball (number=0) skips disc and glyph rendering entirely.

---

## M3 — Table & Static Scene (Done)

**What was built:**
- `Table.hpp`: scene constants — `kLength`, `kWidth`, `kCushionH`, `kCushionT`, `kBallR`
- `Mesh::quad(halfW, halfH)`: flat horizontal quad, position-only VBO, +Y normal (CCW from above)
- `Mesh::box(halfW, halfH, halfD)`: closed box, position-only VBO, face normals derived per-fragment via `dFdx`/`dFdy` in the flat shader — no duplicated vertices
- Two shader programs:
  - `phong.vert/frag` — balls: interpolated normals, Phong lighting, object-space decal projection
  - `flat.vert/frag` — table/cushions: position-only VBO, derivative face normals, no specular
- `BallScene`: owns sphere mesh, 16 textures, rack positions; `create()` / `draw()` / `destroy()`
- `TableScene`: owns table quad and two cushion meshes (long × 2, short × 2 reused); `create()` / `draw()` / `destroy()`
- `main.cpp` refactored: GLFW boilerplate + `BallScene::create()` + `TableScene::create()` + render loop
- `unit_tests/m3/m3_1_ballOnTable.cpp`: isolated test — single ball on flat surface with a "T" orientation marker
- `unit_tests/m3/m3_5_fullScene.cpp`: full-scene archive snapshot of M3 `main.cpp`; `BallScene.cpp/hpp` and `TableScene.cpp/hpp` frozen as local copies so M4 changes do not affect this test

**Key decisions:**
- Separate flat shader for table/cushions avoids storing normals in the VBO and eliminates accidental decal sampling on non-ball geometry.
- Box mesh uses 8 unique corner vertices; `dFdx`/`dFdy` computes per-triangle face normals in the fragment shader.
- `GL_CULL_FACE` enabled — all geometry is solid, viewed only from outside.
- Ball number decal projects from **object space** (`localN.xz + 0.5`, `facing = localN.y`) via `vLocalNormal = aNormal` varying — disc rotates with the ball and stays fixed as the camera orbits.
- `discRadius` increased from `size/4` to `size/2` for better readability.
- Unit tests reorganised into `unit_tests/m1/`, `unit_tests/m2/`, `unit_tests/m3/` subfolders; each has its own `shaders/` and outputs to `build/unit_tests/<mX>/`.

**Bugs fixed post-M3:**
- `Mesh::uvSphere` indices were wound CW from the outside; swapped to CCW so `GL_CULL_FACE` culls the correct (interior) faces.
- `phong.frag` decal was projected in camera/view space — decal rotated with camera at 2× speed. Fixed to world-space projection, then later to object-space projection.
- `BallScene::draw` used a shared identity `uNormalMatrix`; now computed per-ball as `transpose(inverse(mat3(model)))`.

---

## M4 — Basic Physics (linear only) (Done)

**What was built:**
- `src/Physics.hpp`: `BallState` struct (`pos`, `vel`, `rotation`, `radius`, `invMass`, `pocketed`) + `Physics` class
- `src/Physics.cpp`: fixed-timestep `step()` — Euler integration, cushion plane reflection, sphere-sphere impulse + positional correction, rolling rotation accumulation
- `Physics::allAtRest()`: speed threshold check for all active balls (used by M5)
- `BallScene::draw` second overload: accepts `const std::array<BallState,16>&` — renders balls at physics positions with rolling rotation applied to model matrix; original static overload preserved for M3 tests
- `main.cpp` updated: physics accumulator loop (120 Hz fixed timestep, 0.25 s cap), Space bar fires cue ball toward the rack, `AppContext` carries `Physics*` pointer
- `unit_tests/m4/m4_1_movingBalls.cpp`: single 8-ball bouncing off cushions — isolates cushion physics before adding ball-ball collisions; Space fires ball diagonally

**Key decisions:**
- 120 Hz fixed timestep, decoupled from vsync — stable at billiards speeds with no energy gain.
- Positional correction (push-apart symmetrically) prevents compounding penetration in the tight rack.
- Cushion planes resolved before sphere-sphere each step — prevents balls being pushed out of bounds by a collision impulse in the same step.
- `kDamping = 0.9975f` per-step — ball travels roughly the full table length before stopping.
- Y fixed at `kBallR` each step — no vertical physics needed until pockets (M7).
- Rolling rotation: `ω = cross(up, vel_dir) * speed / radius` accumulated as a quaternion each step; contact point is stationary (correct no-slip constraint). Wrong sign (`cross(vel_dir, up)`) would keep the world-top fixed instead.
- Decal projection switched from world-space to **object-space** normals (`vLocalNormal = aNormal` in vertex shader) so the number rolls visibly with the ball.
- Physics is isolated in `Physics.hpp/cpp`; rendering only calls `step()` and reads `BallState::pos` and `BallState::rotation`.

---

## M5 — Cue Stick Input & Aim Line (Done)

**What was built:**
- `src/AimLine.hpp/cpp` and `shaders/line.vert/frag`: ray-projected aim line along the cue shot direction on the table plane
- `main.cpp`: mouse aiming along the table plane, scroll-wheel shot power control while aiming, Space-to-shoot gated on `allAtRest()`
- `unit_tests/m5/m5_1_aimAndShoot.cpp`: standalone aiming, power, and shot state-machine test

---

## M6 — Rolling Friction & Spin (Done)

**What was built:**
- `src/Physics.hpp/cpp`: sliding-to-rolling transition, angular velocity (`ω`), partial spin transfer, and `applyCueStrike()` with top-spin / back-spin input (Up/Down arrows)
- `unit_tests/core/`: headless CTest suite (`test_physics`) verifying physics invariants without a GL context
- Documented in [ADR 0002](../docs/decisions/0002-m6-rolling-friction-and-spin.md)

---

## M7 — Basic Game Rules (Done)

**What was built:**
- `src/GameState.hpp/cpp`: pure C++ 8-ball rules engine — 6 pockets, group assignment (solids/stripes), turn switching, scratch/foul handling, win/loss detection, and HUD state formatting
- `unit_tests/core/`: headless CTest suite (`test_game_rules`) covering pockets and 8-ball rule transitions
- Documented in [ADR 0003](../docs/decisions/0003-m7-8ball-game-rules.md)

---

## M8 — Visual Polish, Cushions, Ball-in-Hand & Audio (Done)

**What was built:**
- Visual polish (PR #6, PR #7): procedural pockets, soft blob shadows, felt and wood grain shading, and distinct stripes for balls 9–15
- Notched pocket cushion rails (PR #8): cushion geometry notched cleanly around table pockets
- Ball-in-hand cue placement (PR #9): `TurnPhase::BallInHand` placement after scratches with left-click / Enter / Space confirmation (plus headless unit tests in PR #13)
- Procedural collision audio (PR #11, [ADR 0004](../docs/decisions/0004-audio-miniaudio.md)): `src/Audio.hpp/cpp` backed by vendored `third_party/miniaudio/miniaudio.h` (ball-ball click, cushion thud, pocket drop; graceful no-op without audio hardware)

---

## Source File Index

| File | Purpose |
|------|---------|
| `src/main.cpp` | Entry point, GLFW loop, camera + physics + audio callbacks |
| `src/BallScene.hpp/cpp` | 16 balls — mesh, textures, rack layout, static + physics draw |
| `src/TableScene.hpp/cpp` | Table surface + notched cushions, draw |
| `src/Physics.hpp/cpp` | BallState, fixed-timestep step(), spin/friction, sphere-sphere + cushion collisions |
| `src/AimLine.hpp/cpp` | Cue aim line rendering on the table plane |
| `src/GameState.hpp/cpp` | Pure C++ 8-ball rules engine (turns, pockets, `BallInHand`, HUD) |
| `src/Audio.hpp/cpp` | Procedural collision audio engine via vendored miniaudio |
| `src/Mesh.hpp/cpp` | VAO/VBO/EBO; `uvSphere`, `quad`, `box` |
| `src/Camera.hpp/cpp` | Spherical-coordinate orbiting camera |
| `src/Shader.hpp/cpp` | GLSL program wrapper + uniform setters |
| `src/Texture.hpp/cpp` | 2D GL texture upload and bind |
| `src/BallTexture.hpp/cpp` | Runtime numbered ball texture via stb_truetype |
| `src/Table.hpp` | Table dimension constants |
| `src/util.hpp` | `chdirToExe()` — portable asset path helper |
| `shaders/phong.vert/frag` | Phong lighting + object-space decal (balls) |
| `shaders/flat.vert/frag` | Derivative-normal flat shading (table, cushions) |
| `shaders/line.vert/frag` | Unlit line shader (aim line) |
| `unit_tests/m1/` | M1 triangle regression test + shaders |
| `unit_tests/m2/` | M2 single numbered ball regression test + shaders |
| `unit_tests/m3/` | M3 isolated scene tests + frozen BallScene/TableScene + shaders |
| `unit_tests/m4/` | M4 single-ball physics test + frozen shaders |
| `unit_tests/m5/` | M5 aim-and-shoot test + frozen shaders |
| `unit_tests/core/` | Headless CTest suites (`test_physics`, `test_game_rules`) |
| `third_party/stb/stb_truetype.h` | Vendored font rasterizer |
| `third_party/miniaudio/miniaudio.h` | Vendored single-header audio library |
| `assets/fonts/DejaVuSans-Bold.ttf` | Font for ball number labels |
| `.github/workflows/ci.yml` | GitHub Actions CI build, headless tests, and leak guard |
| `docs/architecture.md` | Living canonical architecture spec |
| `docs/BACKLOG.md` | Project backlog and PR tracking table |
| `docs/decisions/` | Architecture Decision Records (ADRs) |
| `plan/plan_v0.md` | Architecture doc and milestone definitions |
| `plan/plan_m3_details.md` | M3 detailed implementation plan |
| `plan/plan_m4_detail.md` | M4 detailed implementation plan |
