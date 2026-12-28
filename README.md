# BillardBall

A 3D billiard ball game built with OpenGL 3.3 + GLFW + GLM on Linux.
Currently at **M8 (Visual Polish)** — playable 8-ball game with sliding/rolling friction & spin (M6), 6 pockets & rules (M7), notched pocket cushions, `BallInHand` cue placement after scratches, procedural pockets, blob shadows, wood/felt grain, and procedural collision audio via vendored `miniaudio` (M8).

## Dependencies

```bash
sudo apt install libglfw3-dev libgl-dev
```

GLM is fetched automatically by CMake at configure time.

## Build

```bash
# Game only (default)
cmake -S . -B build
cmake --build build -j$(nproc)

# Game + unit tests
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build -j$(nproc)

# Single target
cmake --build build --target BillardBall
cmake --build build --target m1_triangle
cmake --build build --target m2_ball
cmake --build build --target m3_1_ballOnTable
```

## Run

```bash
# Game
./build/BillardBall

# Game with high-level debug logging enabled
./build/BillardBall --debug

# Unit tests (each milestone has its own subfolder)
./build/unit_tests/m1/m1_triangle
./build/unit_tests/m2/m2_ball
./build/unit_tests/m3/m3_1_ballOnTable
./build/unit_tests/m5/m5_1_aimAndShoot

# Headless core tests
ctest --test-dir build --output-on-failure
```

## Controls

| Input | Action |
|-------|--------|
| Mouse move | Aim cue line (`Aiming`) or preview cue-ball spot (`BallInHand`) |
| Scroll wheel | Zoom camera in/out (all modes) |
| Shift + Scroll / W / S | Adjust shot power (`[0.5, 10.0]`) while aiming |
| Right mouse drag | Orbit camera around table |
| Middle mouse drag / Shift + Right drag | Pan camera |
| Left click / Space | Fire cue ball (`Aiming`) |
| Left click / Enter / Space | Confirm cue-ball placement (`BallInHand`) |
| Up / Down | Adjust top-spin / back-spin (`[-1, 1]`) while aiming |
| R | Restart rack |
| D | Toggle `[DEBUG]` logging on/off at runtime |
| Esc | Quit |

## Project Layout

```
BillardBall/
├── src/
│   ├── main.cpp              # entry point, GLFW loop
│   ├── BallScene.hpp/cpp     # 16 balls: mesh, textures, rack positions, draw
│   ├── TableScene.hpp/cpp    # table surface + four cushions, draw
│   ├── Mesh.hpp/cpp          # VAO/VBO/EBO; uvSphere, quad, box generators
│   ├── Camera.hpp/cpp        # spherical-coordinate orbiting camera
│   ├── Shader.hpp/cpp        # GLSL program wrapper + uniform setters
│   ├── Texture.hpp/cpp       # 2D GL texture upload and bind
│   ├── BallTexture.hpp/cpp   # runtime numbered ball texture via stb_truetype
│   ├── GameState.hpp/cpp     # pure C++ 8-ball rules engine (turns, BallInHand, HUD)
│   ├── Audio.hpp/cpp         # procedural collision audio via vendored miniaudio
│   ├── Table.hpp             # table dimension constants (kLength, kWidth, kBallR …)
│   └── util.hpp              # chdirToExe() — portable asset path helper
├── shaders/
│   ├── phong.vert/frag       # Phong lighting + camera-space decal projection (balls)
│   └── flat.vert/frag        # derivative-normal flat shading (table, cushions)
├── unit_tests/
│   ├── m1/                   # M1 triangle regression test + shaders
│   ├── m2/                   # M2 single numbered ball regression test + shaders
│   └── m3/                   # M3 isolated tests + shaders
│       └── m3_1_ballOnTable  # one ball on a surface with orientation marker
├── assets/fonts/             # DejaVuSans-Bold.ttf (ball number labels)
├── third_party/
│   ├── miniaudio/            # miniaudio.h (vendored single-header audio)
│   └── stb/                  # stb_truetype.h (vendored)
└── plan/                     # architecture doc, milestone plan, progress log
```
