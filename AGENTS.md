# AGENTS.md — BillardBall Working Contract

Canonical operating rules for every AI agent and human contributor working in `BillardBall`. Keep this file concise and authoritative.

## 1. Repository Layout

| Path | Purpose |
| :--- | :--- |
| `src/` | Core C++17 game engine and OpenGL 3.3 renderer (`main.cpp`, `Physics`, `BallScene`, `TableScene`, `Mesh`, `Camera`, `Shader`, `Texture`, `BallTexture`, `Table.hpp`, `util.hpp`). |
| `shaders/` | GLSL 330 core shader pairs (`phong`, `flat`, and feature shaders). |
| `unit_tests/` | Standalone per-milestone test executables (`m1`–`m4`, plus new milestones) with frozen shader copies. |
| `assets/`, `third_party/` | Font asset (`DejaVuSans-Bold.ttf`) and vendored dependencies (`glad`, `stb_truetype.h`). |
| `docs/architecture.md` | Living canonical technical design and contracts. |
| `docs/BACKLOG.md` | Active milestone and feature work queue. |
| `docs/decisions/` | Immutable ADR history (`NNNN-short-title.md`). |
| `plan/` | Historical milestone notes and detailed design scratch plans. |

## 2. Core Design Constraints

- **Stack:** C++17, CMake 3.20+, OpenGL 3.3 core, GLFW 3.3 (system), GLM 1.0.1 (CMake `FetchContent`), vendored GLAD and `stb_truetype`.
- **Minimal dependencies:** Do **not** add third-party libraries (e.g., Bullet, miniaudio, ImGui) without an approved ADR under `docs/decisions/`.
- **Build cleanliness:** Never commit `build/` artifacts, binaries, or local IDE caches.
- **Physics decoupling:** Keep physics internals behind `src/Physics.hpp` (`step(float dt)`, `allAtRest()`) so render/game code does not depend on solver internals.

## 3. Auto-Development & PR Protocol

1. **Branch from latest `main`:** `git switch main && git pull --ff-only`, then create `feat/<task>`, `fix/<task>`, or `system/<task>`.
2. **Human-only merge rule:** Agents only push branches and open PRs — never push directly to or merge into `main`.
3. **ADR Gate:** Adding dependencies, changing `CMakeLists.txt` build requirements, changing `src/Physics.hpp` or `src/Table.hpp` public contracts, or editing `AGENTS.md` requires an ADR under `docs/decisions/NNNN-*.md` with **Gate Questions**.
4. **Standardized review headers:**
   - Reviewer: `[REVIEW: LGTM]` | `[REVIEW: CHANGES_REQUESTED]` | `[REVIEW: NEEDS_HUMAN]` (round `R/5`, sha `<short-sha>`)
   - Author reply: `[FIXED: <short-sha>]`
5. **Bounded loop:** Maximum **5** review rounds per PR; escalate unresolved issues or blocked tooling to `needs-human`.
6. **Prefix-matchable commands:** Run `git add`, `git commit`, `git push`, and `gh pr create` separately; use `--body-file` for multi-line PR bodies.

## 4. Definition of Done

Before committing or opening a PR, verify the build succeeds with unit tests enabled:

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build -j4
```

State **scope**, **model**, **backlog/ADR ref**, **files changed**, and **verification output** in the PR description. Note explicitly if a visual OpenGL test could not be run interactively in a headless environment.
