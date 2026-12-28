# ADR 0005: GitHub Actions CI Workflow & Artifact Guardrails

- **Status:** `approved`
- **Date:** 2026-12-28
- **Scope:** `factory`
- **Backlog Ref / Source:** `0014`
- **Conflicts / Supersedes:** `none`
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

`BillardBall` currently relies on contributors and agents running local CMake builds and headless `ctest` checks manually before opening PRs. Without automated CI on `pull_request` and `push` to `main`, regressions in compilation, headless physics/rules tests, or accidentally committed build artifacts (`build/`, `*.o`, `*.a`, `.env`) can slip through review.

**Goal:** Add a minimal, zero-trust GitHub Actions CI workflow (`.github/workflows/ci.yml`) that enforces:
1. No forbidden build artifacts or `.env` files are tracked in git.
2. Clean CMake configure and build with `-DBUILD_TESTS=ON` on `ubuntu-latest`.
3. Passing headless `ctest` suite (`test_physics`, `test_game_rules`).

**Non-goals:** Headless GL/Xvfb rendering tests, release packaging, or automatic merging.

## Proposed Design

- **`.github/workflows/ci.yml`:**
  - Triggers on `pull_request` and `push` targeting `main`.
  - Uses explicit least-privilege `permissions: contents: read`.
  - Runs on `ubuntu-latest`:
    1. `actions/checkout@v4`.
    2. Fails fast if `git ls-files` matches `build/`, `*.o`, `*.a`, or `.env` / `.env.*`.
    3. Installs `libglfw3-dev`, `libgl-dev`, and `libasound2-dev`.
    4. Configures with `cmake -S . -B build -DBUILD_TESTS=ON`.
    5. Builds with `cmake --build build -j$(nproc)`.
    6. Runs `ctest --test-dir build --output-on-failure`.
- **Docs sync (`docs/BACKLOG.md`, `docs/architecture.md`, `README.md`):**
  - Brings living docs in line with `main` (`c790099`).

**Tradeoffs:**
- Installing `libasound2-dev` in CI ensures ALSA headers are available alongside `miniaudio.h`'s Linux backend support, even though `ctest` targets remain headless.
- Fetching GLM 1.0.1 via `FetchContent` at configure time requires outbound network access on the runner (already available on GitHub-hosted `ubuntu-latest`).

## Gate Questions (Human Sign-Off)

1. **CI workflow & permissions:** Add `.github/workflows/ci.yml` with `permissions: contents: read` on `ubuntu-latest`?
   - **Option A (Recommended):** Yes — enforce tracked-artifact guard, full build with `-DBUILD_TESTS=ON`, and `ctest`.
   - **Option B:** Defer automated CI and continue relying on local verification only.
2. **Forbidden artifact patterns:** Fail CI on tracked `build/`, `*.o`, `*.a`, and `.env` / `.env.*` files?
   - **Option A (Recommended):** Yes — fail immediately before spending runner time installing packages or compiling.
   - **Option B:** Warn only without failing the workflow.

## Verification Plan

- Validate YAML syntax:
  ```bash
  python3 -c "import yaml, pathlib; yaml.safe_load(pathlib.Path('.github/workflows/ci.yml').read_text())"
  ```
- Run the exact forbidden-artifact regex check locally against `git ls-files`.
- On GitHub, verify the `CI / Build & Headless Tests` check passes on this PR.
- **Falsification check:** Staging a dummy `build/tmp.o` or `.env` file and running the guard step must exit non-zero and print the offending path.
