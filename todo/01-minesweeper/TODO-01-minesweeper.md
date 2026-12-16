---
schema_version: 1
id: minesweeper
domain: 01-minesweeper
status: active
title: "TODO-01 -- Minesweeper"
---

# TODO-01 -- Minesweeper

> **Goal:** A mine-finding logic puzzle whose boards never need a guess, with our own look, boards and sounds.

> **Current state:** Measured 2026-11-23. The repository holds only the template program. Nothing here waits for Impossible OS.

## Inputs

- [Approved visual contract](../../design/SPEC.md), [playable preview](../../design/minesweeper.html) and eight reference frames.
- Impossible SDK `docs/specs/2026-11-23-interface-and-apps-design.md`: where a feature belongs.
- `sdk.json`: the SDK commit. Windows use Impossible UI as its controls arrive, and the window sample's drawing until then.


## Outcome

- Every board can be finished by reasoning alone from its first opening.
- Nothing of any other maker's look, pictures, sounds or board sizes is used.


**Adjacency:** all=not-applicable (keeps only its own settings or saved game, owned by its own section)

**Adjacency rationale:** Nothing else is recorded.

## Implementation Order

| Order | Section | Deliverable | Depends On | Status |
| ----- | ------- | ----------- | ---------- | ------ |
| 1 | §1 | Board and rules | -- | [ ] |
| 2 | §2 | Reasoning solver | §1 | [ ] |
| 3 | §3 | Boards without guessing | §2 | [ ] |
| 4 | §4 | Windows 11 window and board pixel parity | §3 | [ ] |
| 5 | §5 | Settings, theme and restored board parity | §4 | [ ] |

## 1. Board and rules

Boards of any shape in our own sizes, opening, flags, opening around a satisfied number, and undo in practice mode.

**Phase:** 1
**Needs:** none
**Surface:** no

**Build order:**

1. Write `engine/board.c`. Done when: random play matches a plain model
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [ ] Model the board and its moves in `engine/board.c`. Done when: a million random moves match a plain model. Cheaper substitute: a fixed size.
- [ ] Open connected empty squares without recursion. Done when: a 500 by 500 empty board opens inside a fixed memory bound. Cheaper substitute: recursion.
- [ ] Support square and hexagonal boards through one neighbour table. Done when: both pass the same tests. Cheaper substitute: squares only.
- [ ] Implement the three square presets and move transitions in `engine/board.c` per `design/SPEC.md` Controls and persistence. Done when: tests cover first reveal safety, flag and question states, matched and mismatched neighbour opens, wrong flags, automatic final flags and terminal input lock. Cheaper substitute: click-only play.
- [ ] Commit: `engine: board and rules`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

## 2. Reasoning solver

What follows from what is seen: single numbers, overlaps and exact counting, each with its proof.

**Phase:** 1
**Needs:** none
**Surface:** no

**Build order:**

1. Write `engine/reason.c`. Done when: no conclusion is ever wrong
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [ ] Reason from numbers and overlaps in `engine/reason.c`. Done when: 100,000 boards give no wrong conclusion. Cheaper substitute: single numbers.
- [ ] Count exactly by groups with the mines left, within a budget. Done when: small groups agree with trying every case. Cheaper substitute: estimates.
- [ ] Return each conclusion with the squares it comes from. Done when: a test rebuilds it from those squares alone. Cheaper substitute: the result.
- [ ] Commit: `engine: reasoning`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

## 3. Boards without guessing

Generate from a seed and repair until reasoning alone finishes the board from its first opening.

**Phase:** 1
**Needs:** none
**Surface:** no

**Build order:**

1. Write `engine/make.c`. Done when: the solver finishes every board
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [ ] Generate and repair in `engine/make.c`. Done when: 10,000 boards of each of our sizes are finished by reasoning alone. Cheaper substitute: throwing away boards only.
- [ ] Grade by the hardest step that is needed. Done when: a board graded easy needs easy steps alone. Cheaper substitute: mine density.
- [ ] Keep within a time budget or say so. Done when: the hardest size is made within its budget for 1,000 seeds. Cheaper substitute: waiting.
- [ ] Commit: `engine: boards without guessing`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

## 4. Windows 11 window and board pixel parity

Our own look and motion, play by pointer, touch and keyboard, and a hint that shows its reason.

**Phase:** 2
**Needs:** windows-host, display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` Board and Shared symbols and Pixel acceptance, `design/frames/playing-dark.png` and companion frames.
**Job:** reason a board open without ever guessing.
**Treatment:** Native Impossible UI, shared SDK symbols and the approved tile geometry and palette.
**Chrome:** SDK Windows 11 window per `design/SPEC.md` Windows 11 window contract. Retain approved app controls.

**Build order:**

1. Write `src/main.c`. Done when: a recorded game gives the expected frames
2. Walk it by keyboard alone. Done when: the walk in `tests/` passes.

3. Integrate the delivered SDK title bar. Done when: the client, caption and assembled window pass the Windows 11 window contract in `design/SPEC.md`.

- [ ] Adopt the verified SDK D05 T01 §27 delivery in `sdk.json` and the window host per `design/SPEC.md`. Done when: one SDK caption owns every window, the approved app controls retain their design and the theme actions clear drag and system buttons at every tested DPI. Cheaper substitute: a preview title drawn inside the client.
- [ ] Test the Windows 11 window contract in `tools/check_frames.py` per `design/SPEC.md`. Done when: independently referenced client, chrome and assembled captures pass, a shifted seam or duplicate caption fails and native resize, focus, caption commands and DPI changes work. Cheaper substitute: checking content only.
- [ ] Draw our own board in `src/view.c`, in light, dark and contrast, readable without colour. Done when: reference frames match at 100 to 300 percent. Cheaper substitute: colour alone.
- [ ] Open, flag and open around by pointer, touch and keyboard. Done when: a whole board is finished with each. Cheaper substitute: pointer only.
- [ ] Show a hint's squares and reason in practice mode. Done when: the test reads them back. Cheaper substitute: the answer.
- [ ] Raise the program from tier 0 to tier 1 in `app.json` and `CMakeLists.txt` with the first window call. Done when: the build's measured tier equals the declared one. The SDK refuses a program that declares more than it uses (2026-12-16).
- [ ] Bind the five shared controls in `src/view.c` per `design/SPEC.md` Shared symbols. Done when: `python3 design/check_symbols.py` passes and the native sun, moon, clock, flags and reset match their SDK IDs and style at each scale. Cheaper substitute: local icon paths.
- [ ] Exercise the controls in `src/main.c` per `design/SPEC.md` Controls and persistence. Done when: the clock, counter, flag mode, first reveal, F2, chord gestures, cancellation, win and loss follow recorded pointer, touch and keyboard walks. Cheaper substitute: test only a win.
- [ ] Implement `tools/check_frames.py` per `design/SPEC.md` Pixel acceptance. Done when: all eight 96 DPI native captures match exactly, a missing frame, wrong size or one changed pixel fails, and the report identifies the candidate and stores diffs. Cheaper substitute: visual inspection.
- [ ] Commit: `minesweeper: the board`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted. Run `python3 tools/check_frames.py --actual build/native-frames` on the candidate captures per `design/SPEC.md` and require zero mismatches.

## 5. Settings, theme and restored board parity

The board in progress, times and choices is kept between runs in the user's folder, safely.

**Phase:** 2
**Needs:** windows-host, display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` Controls and persistence and Pixel acceptance, `design/frames/ready-light.png` and companion frames.
**Job:** reason a board open without ever guessing.
**Treatment:** Native Impossible UI, shared SDK symbols and the approved tile geometry and palette.
**Chrome:** SDK Windows 11 window per `design/SPEC.md` Windows 11 window contract. Retain approved app controls.

**Build order:**

1. Write `src/store.c`. Done when: a restart brings it back
2. Walk it by keyboard alone. Done when: the walk in `tests/` passes.

- [ ] Save with a version and a checksum in `src/store.c`. Done when: killing the program at any moment leaves the old or the new file. Cheaper substitute: writing in place.
- [ ] Set a damaged file aside and start. Done when: every cut-off prefix of the file starts cleanly. Cheaper substitute: deleting it.
- [ ] Show the settings and their effect at once. Done when: each setting has a test that reads it back. Cheaper substitute: a restart to apply.
- [ ] Bind the theme, difficulty, flag mode and question controls in `src/main.c` per `design/SPEC.md` Controls and persistence. Done when: each setting can be changed back, only difficulty resets play, and the toolbar and footer match both themes after restart. Cheaper substitute: preferences without live feedback.
- [ ] Restore the playing fixture via `src/store.c` per `design/SPEC.md` Pixel acceptance. Done when: the restored board, marks, timer and counters match both Playing frames with the test clock frozen and the clean profile remains empty. Cheaper substitute: read back settings alone.
- [ ] Commit: `settings and what is kept`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted. Run `python3 tools/check_frames.py --actual build/native-frames` on the candidate captures per `design/SPEC.md` and require zero mismatches.

## Verification

- A board of each size is finished by following hints alone on Windows.
- `python3 scripts/todo-graph.py validate` and `python3 scripts/todo-graph.py plan --check` pass.
