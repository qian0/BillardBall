# ADR 0004: Collision Audio via Vendored `miniaudio`

- **Status:** `proposed`
- **Date:** 2026-12-28
- **Scope:** `product`
- **Backlog Ref / Source:** `0013` (follow-up to `0009` / PR #6)
- **Conflicts / Supersedes:** `none`
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

Ball-ball, ball-cushion, and pocket collision audio is the last deferred M8 polish item (see `0009` in `docs/BACKLOG.md`). Adding a third-party audio library requires human ADR approval under `AGENTS.md` §2 and §3.

**Goal:** Add lightweight, cross-platform collision audio for ball-ball impacts, cushion bounces, and pocket drops without bloating the repository, complicating CMake configuration, or introducing any audio dependency into headless tests.

**Non-goals:** Background music, ambient room audio, spatial/3D Doppler mixing, or external audio asset pipelines.

## Proposed Design

- **Dependency (`third_party/miniaudio/miniaudio.h`):** Vendor the single-header `miniaudio.h` (public domain / MIT-0) under `third_party/miniaudio/`. Because it is header-only and uses runtime backend loading, no CMake `FetchContent`, extra system packages, or build-time audio libraries are required.
- **Audio synthesis (`src/Audio.hpp`, `src/Audio.cpp`):** Synthesize short procedural click (ball-ball), thud (ball-cushion), and drop (pocket) tones scaled by impact speed. This keeps zero committed WAV/MP3 blobs in git.
- **Physics decoupling (`src/Physics.hpp`, `src/Physics.cpp`):** Emit collision events from `Physics` through an optional callback (e.g., `onCollision` / event listener). When unset (default), `Physics` has no audio calls or linkage, keeping `test_physics` and `test_game_rules` 100% headless with zero audio dependency.
- **Wiring (`src/main.cpp`):** Initialize the audio engine on startup (degrading gracefully with a log message if no audio device is available) and register the callback on the physics instance.
- **CMake (`CMakeLists.txt`):** On Linux, link `pthread` and `m` (and `dl`, already linked) for the `BillardBall` executable only — not for the headless test targets.

**Tradeoffs:**
- Vendoring `miniaudio.h` adds one large single-header file under `third_party/` (matching `glad` and `stb_truetype.h` conventions), in exchange for zero network/system-package requirements.
- Procedural synthesis sounds simpler than recorded foley, in exchange for zero binary audio assets and trivial velocity-to-volume/pitch scaling.

## Gate Questions (Human Sign-Off)

1. **Dependency approval:** Approve vendoring single-header `miniaudio.h` under `third_party/`?
   - **Option A (Recommended):** Yes — vendor `third_party/miniaudio/miniaudio.h` with no CMake `FetchContent` or system package requirements.
   - **Option B:** Defer collision audio and keep the repo strictly audio-free.
2. **Audio assets:** Procedural synthesis vs. committed WAV assets?
   - **Option A (Recommended):** Procedural synthesis for short click/thud/drop tones to keep the repository lean (zero committed WAV/MP3 blobs).
   - **Option B:** Commit small WAV files under `assets/audio/`.

## Verification Plan

- `cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build -j4`
- `ctest --test-dir build --output-on-failure` (verify `test_physics` and `test_game_rules` compile and pass cleanly).
- Run `BillardBall` interactively (if audio hardware is available) and confirm velocity-scaled click/thud/drop playback and clean shutdown.
- **Falsification check:** Headless `ctest` targets (`test_physics`, `test_game_rules`) must still compile and pass with no audio device present (and without linking `miniaudio` or opening an audio backend).
