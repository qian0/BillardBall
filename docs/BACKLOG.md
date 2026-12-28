# BillardBall Backlog

Tracks milestones, features, fixes, and factory onboarding tasks for **BillardBall**.

Statuses: `idea` | `needs-gate` | `approved` | `in-progress` | `in-review` | `done`

| ID | Scope | Title | Status | Gate / ADR | Notes |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0001` | `product` | M1 — Window + Triangle | `done` | — | Baseline build & `m1_triangle` |
| `0002` | `product` | M2 — Sphere Renderer + Numbered Ball Texture | `done` | — | Decal projection, `m2_ball` |
| `0003` | `product` | M3 — Table & Static Scene | `done` | — | 16-ball rack, felt table, cushions |
| `0004` | `product` | M4 — Basic Physics (linear only) | `done` | — | `042be43` on `main` |
| `0005` | `product` | M5 — Cue Stick Input & Aim Line | `done` | — | Merged in PR #1 (`f8726e0`) |
| `0006` | `factory` | Onboard `BillardBall` to DevAuto external-repo workflow | `done` | [0001](decisions/0001-onboard-devauto.md) | Merged in PR #2 (`0a87e97`) |
| `0007` | `product` | M6 — Rolling Friction & Spin | `done` | [0002](decisions/0002-m6-rolling-friction-and-spin.md) | Merged in PR #4 (`3bbc909`) |
| `0008` | `product` | M7 — Basic Game Rules (8-ball, pockets, turns, HUD) | `done` | [0003](decisions/0003-m7-8ball-game-rules.md) | Merged in PR #5 (`7e1ab41`) |
| `0009` | `product` | M8 — Visual Polish (pockets, blob shadows, felt/wood grain, stripes) | `done` | — | Merged in PR #6 (`3ad64c3`) + PR #7 (`0c0f46f`); audio split to `0013` |
| `0010` | `product` | Sync docs & add headless CTest physics suite | `done` | — | Merged in PR #3 (`c89215f`) |
| `0011` | `product` | Notched pocket cushion rails | `done` | — | Merged in PR #8 (`945e5c1`) |
| `0012` | `product` | Ball-in-hand cue placement after scratch | `done` | — | Merged in PR #9 (`c5fa30b`) |
| `0013` | `product` | Collision audio via miniaudio | `done` | [0004](decisions/0004-audio-miniaudio.md) | Merged in PR #11 (`c790099`) |
| `0014` | `factory` | GitHub Actions CI & guardrails | `in-review` | [0005](decisions/0005-ci-workflow.md) | Adds `.github/workflows/ci.yml` and syncs docs to `c790099` |
