# ADR 0003: M7 8-Ball Rules, Pocket Geometry, and GameState Module

- **Status:** `approved` (authorized in autonomous session)
- **Date:** 2026-12-28
- **Scope:** `product`
- **Backlog Ref / Source:** `0008`
- **Conflicts / Supersedes:** `none`
- **Revisit on:** `n/a (domain invariant)`

## Context & Goal

M6 completes realistic rolling friction and spin. M7 adds a complete playable 8-ball game loop: six pockets, ball removal on pocket, cue-ball scratch re-spotting, solids vs. stripes assignment, turn alternation, win/loss detection, and a minimal HUD via the window title and console log (no external UI library needed).

## Proposed Design

- `src/Table.hpp`: add pure-stdlib `Pocket` struct, `kPocketR = 0.24f`, and `kPockets` (4 corners + 2 side pockets).
- `src/Physics.cpp`: check pocket capture before cushion reflection so balls entering a pocket are removed (`pocketed = true`, velocities zeroed) instead of bouncing back out.
- `src/GameState.hpp/.cpp`: decoupled, GL-free state machine tracking `ballNumbers` (supports arbitrary rack ordering from `BallScene`), `currentPlayer`, `groups` (`Unassigned`/`Solids`/`Stripes`), `phase` (`Aiming`/`InMotion`/`GameOver`), `winner`, `beginShot()`, `resolveShot()`, and `windowTitle()`.
- `src/main.cpp`: integrate `GameState`, print turn transitions, update window title HUD, and support `R` to reset the rack/game.
- `unit_tests/core/test_game_rules.cpp`: headless CTest suite verifying pocket detection, group assignment, turn rules, scratch re-spot, and all 8-ball win/loss outcomes.

## Gate Questions (Human Sign-Off)

1. **Public contract change (`src/Table.hpp`):** Add `Pocket`, `kPocketR`, and `kPockets` constants?
   - **Option A (Recommended):** Approve pure-stdlib pocket constants in `Table.hpp` so both `Physics` and future rendering share one source of truth.
   - **Option B:** Hardcode pocket positions inside `Physics.cpp`.
2. **HUD approach:** Use window title + stdout status log for M7?
   - **Option A (Recommended):** Yes — zero new third-party dependencies.
   - **Option B:** Add an overlay library (e.g. ImGui) via a separate ADR.

## Verification Plan

- `cmake --build build -j4` (all targets including `test_game_rules`).
- `ctest --test-dir build --output-on-failure` (both `test_physics` and `test_game_rules` pass).
- **Falsification check:** Potting the 8-ball while the current player still has object balls remaining (or scratching on the 8-ball) must award the win to the opponent, not the shooter.
