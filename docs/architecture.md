# BillardBall Architecture (Living Canonical Spec)

> Product-scoped spec for **BillardBall**. For active operating rules and constraints, see [AGENTS.md](../AGENTS.md).

## Overview

A 3D billiard ball game built with C++17, OpenGL 3.3 core, GLFW, and GLM on Linux.

- **Current `main`:** M8 (Visual polish: procedural pockets, soft blob shadows, felt/wood grain, notched pocket cushions, `TurnPhase::BallInHand` cue placement, and procedural `miniaudio` collision audio via `src/Audio.hpp/.cpp` on top of M7 8-ball rules).

## Stack & Dependencies

- **Compiler / Build:** C++17, CMake 3.20+.
- **Graphics / Window:** OpenGL 3.3 core, GLFW 3.3 (`find_package(glfw3 3.3 REQUIRED)`), GLAD (vendored under `third_party/glad/`).
- **Math:** GLM 1.0.1 (`FetchContent` from GitHub at configure time).
- **Text / Fonts:** `third_party/stb/stb_truetype.h` + `assets/fonts/DejaVuSans-Bold.ttf` for runtime numbered ball decals.
- **Audio:** `third_party/miniaudio/miniaudio.h` (vendored single-header) for procedural collision audio in the `BillardBall` executable only (headless tests have zero audio dependency).

## Source Modules (`src/`)

- `main.cpp` — GLFW window, OpenGL context, input callbacks, fixed-timestep physics loop (120 Hz), render loop.
- `Table.hpp` — Table dimensions and ball radius constants (`kLength`, `kWidth`, `kBallR`, cushion bounds).
- `Physics.hpp/.cpp` — Fixed-timestep rigid-body physics (`step()`, `allAtRest()`, `stopAll()`, `applyCueStrike()`, sliding/rolling friction, angular velocity & partial spin transfer).
- `GameState.hpp/.cpp` — Pure C++ 8-ball rules engine (turns, group assignment, pockets, `TurnPhase::BallInHand` cue placement, win/loss detection, HUD formatting).
- `Audio.hpp/.cpp` — Procedural collision audio engine backed by vendored `third_party/miniaudio/miniaudio.h` (ball-ball click, cushion thud, pocket drop; graceful no-op without audio hardware).
- `BallScene.hpp/.cpp` — 16 balls in rack formation, textures, draw calls.
- `TableScene.hpp/.cpp` — Felt surface and four cushion boxes, draw calls.
- `Mesh.hpp/.cpp` — VAO/VBO/EBO wrapper and procedural `uvSphere`, `quad`, `box` generators.
- `Camera.hpp/.cpp` — Spherical-coordinate orbiting camera (left drag orbit, right drag pan, scroll zoom).
- `Shader.hpp/.cpp` — GLSL 330 core program loader, compiler, linker, and uniform setters.
- `Texture.hpp/.cpp` — 2D OpenGL texture upload and mipmap generation.
- `BallTexture.hpp/.cpp` — Runtime numbered ball decal texture generation via `stb_truetype`.
- `util.hpp` — `chdirToExe()` portable asset/shader working-directory helper.

## Shaders (`shaders/`)

- `phong.vert/.frag` — Phong lighting with camera-space decal projection (balls).
- `flat.vert/.frag` — Derivative-normal flat shading via `dFdx`/`dFdy` (table and cushions).

## Milestone Tests (`unit_tests/`)

Enabled via `-DBUILD_TESTS=ON`. Each milestone keeps its own directory and frozen shader copies:
- `m1/m1_triangle` — window + triangle baseline
- `m2/m2_ball` — single lit numbered ball
- `m3/m3_1_ballOnTable`, `m3/m3_5_fullScene` — static table and full rack
- `m4/m4_1_movingBalls` — linear physics simulation
- `m5/m5_1_aimAndShoot` — aiming, power, and shot state machine
- `core/test_physics` — headless CTest suite for physics invariants (no GL context required)
- `core/test_game_rules` — headless CTest suite for pockets and 8-ball rules

## Invariants

- All physics updates run on a fixed 120 Hz timestep decoupled from render FPS.
- `CMakeLists.txt` copies `shaders/` and `assets/` next to the built executable so relative paths work via `chdirToExe()`.
- No external physics/audio/UI dependencies are added without an approved ADR.
