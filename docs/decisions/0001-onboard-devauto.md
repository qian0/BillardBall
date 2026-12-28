# ADR 0001: Onboard BillardBall to DevAuto External-Repo Workflow

- **Status:** `proposed`
- **Date:** 2026-12-28
- **Scope:** `factory`
- **Backlog Ref / Source:** `0006`
- **Conflicts / Supersedes:** `none`
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

`BillardBall` is an existing standalone C++17 / OpenGL 3.3 repository with completed milestones M1–M4 and M5 in review (PR #1). We want to run it through the DevAuto zero-token PR orchestrator (`pr_orchestrator.py --repo-dir <billardball>`) without copying `third_party/` or font assets into the `DevAuto` repo.

## Proposed Design

Add the minimal recursive repo contract files directly to `BillardBall`:
- `AGENTS.md` — concise operating rules, constraints, PR review protocol, and CMake DoD.
- `docs/architecture.md` — living canonical technical spec matching `main` (`042be43`).
- `docs/BACKLOG.md` — milestone & onboarding work queue.
- `docs/decisions/_template.md` and `docs/decisions/0001-onboard-devauto.md`.

No changes are made to `CMakeLists.txt`, `src/`, `shaders/`, or `unit_tests/`. Auto-merge remains **off** by default (no `.devauto/orchestrator.json`).

## Gate Questions (Human Sign-Off)

1. **Auto-merge policy:** Keep auto-merge disabled for `BillardBall` until explicitly enabled?
   - **Option A (Recommended):** Keep auto-merge disabled (human merges PRs after `[REVIEW: LGTM]`).
   - **Option B:** Add `.devauto/orchestrator.json` with `{"auto_merge": true}` in a follow-up PR.

## Verification Plan

- Verify existing `cmake --build build -j4` still passes cleanly (no code/build changes).
- Verify no local paths, secrets, or `build/` files are staged.
- **Falsification check:** If any file references an absolute local machine path or modifies `src/`/`CMakeLists.txt`, this onboarding PR exceeds scope.
