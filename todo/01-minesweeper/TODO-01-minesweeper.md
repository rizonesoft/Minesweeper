---
schema_version: 1
id: minesweeper
domain: 01-minesweeper
status: active
title: "TODO-01 -- Minesweeper"
---

# TODO-01 -- Minesweeper

> **Goal:** A mine-finding game of logic that never asks for a guess, equal to its approved design, kept, counted and complete.

> **Current state:** Measured 2026-12-17 at `5d82a23`. `engine/engine.c`, `src/main.c` and `tests/engine_tests.c` are the template program. The design approved on 2026-12-17 is in `design/`; it replaces the one of 2026-12-16. Nothing here waits for Impossible OS.

## Inputs

- [Design contract](../../design/SPEC.md), [live design](../../design/minesweeper.html), [frames](../../design/frames/) and [every element](../../design/layout.json).
- Impossible SDK `docs/specs/2026-11-23-interface-and-apps-design.md`: where a feature belongs. `sdk.json`: its commit.
- `tools/sdk_needs.json` and `tools/sdk_ready.py`: the SDK controls each window section waits for. Such a row becomes ready by itself when the SDK stamps them.

## Outcome

- Every board is finished by reasoning alone, in squares and in hexagons.
- Every state of `design/` passes against the built program in both themes.
- A game, its settings and its statistics survive a restart. Damage leaves the original bytes archived and starts a clean game (Keeping, design/SPEC.md).

**Adjacency:** list=not-applicable (there is one board, not a collection); document=not-applicable (nothing is printed or sent); settings=applicable @ D01 T01 §20; reporting=applicable @ D01 T01 §19; notifications=not-applicable (a game never interrupts); permissions=not-applicable (it reads and writes only its own file in the user's folder); audit=not-applicable (no shared record exists); exchange=not-applicable (no data is worth moving); reverse=applicable @ D01 T01 §5

**Adjacency rationale:** Undo is the reverse of a move in practice; Reset asks first; a new level asks before it ends a game.

## Implementation Order

| Order | Section | Deliverable | Depends On | Status |
| ----- | ------- | ----------- | ---------- | ------ |
| 1 | §1 | Board and rules | -- | [x] |
| 2 | §2 | Reasoning solver | §1 | [x] |
| 3 | §3 | Hexagon boards | §1, §2 | [x] |
| 4 | §4 | Boards that never need a guess | §2, §3 | [x] |
| 5 | §5 | Practice: hints and undo | §2 | [x] |
| 6 | §6 | Statistics and the kept game | §1 | [x] |
| 7 | §7 | Native frames and layouts against the design | -- | [x] |
| 8 | §8 | Selenium UI and the colours of the contract | §7 | [x] |
| 9 | §9 | Window, first row and pages | §7, §8, §4 | [x] |
| 10 | §10 | Windows 11 title bar | §9 | [x] |
| 11 | §11 | Square board | §9 | [x] |
| 12 | §12 | Hexagon board | §11, §3 | [x] |
| 13 | §13 | Playing by pointer, touch and keyboard | §11, §12 | [x] |
| 14 | §14 | Result under the board | §13, §6 | [x] |
| 15 | §15 | Level and More menus | §11 | [x] |
| 16 | §16 | Pause | §13 | [x] |
| 17 | §17 | Custom board | §15, §4 | [x] |
| 18 | §18 | Practice in the window | §5, §15, §14 | [x] |
| 19 | §19 | Statistics and help | §6, §15 | [x] |
| 20 | §20 | Settings | §6, §15, §8 | [x] |
| 21 | §21 | The game that waits | §6, §14 | [x] |
| 22 | §22 | Sounds | §20 | [x] |
| 23 | §23 | Motion | §11, §12, §20 | [x] |
| 24 | §24 | Large boards, zoom and maximise | §12, §17, §21 | [x] |
| 25 | §25 | Screen reader | §13, §15, §18, §20, §19, §17, §16 | [ ] |
| 26 | §26 | Every scale, contrast and size | §23, §24, §18, §20, §19, §16, §10 | [ ] |
| 27 | §27 | Endurance, notices and the archive | §25, §26, §22, §30, §31 | [ ] |
| 28 | §28 | The operator's look | §27 | [ ] |
| 29 | §29 | Redraw only what changed | §23 | [x] |
| 30 | §30 | Speed and resource limits | §29, §33 | [x] |
| 31 | §31 | README, banner and pictures | §32, §33 | [x] |
| 32 | §32 | User guide | §19, §20, §21 | [x] |
| 33 | §33 | Build and tests on GitHub | §9 | [x] |
| 34 | §34 | Website | §31 | [x] |
| 35 | §35 | Drift checks and repair | §31, §33 | [x] |
| 36 | §36 | Show a move before it is saved | §21, §29 | [ ] |
| 37 | §37 | Direct download from website | §27, §34 | [ ] |
| 38 | §38 | Site kit inline code wrapping | §34 | [ ] |
| 39 | §39 | Report omitted fault counts in repair issues | §35 | [ ] |
| 40 | §40 | Issue action to request repair rerun | §35 | [ ] |
| 41 | §41 | Percentage-based mine density in Custom board | §17 | [ ] |
| 42 | §42 | Fullscreen board presentation | §24 | [ ] |
| 43 | §43 | Live 150% DPI hosted runner verification | §24 | [ ] |

## 1. Board and rules
> **Started:** 2026-12-17T02:51:41Z

**Corrected 2026-12-17 after plan review:** Follow design/SPEC.md lines 91 to 102 and design/minesweeper.html lines 237 to 241 and 283 to 286. Use a supplied mine bitmap before §4 generates boards. Validate dimensions, capacity, bitmap and indices before mutation. The 500 square side is a storage stress case only. Clamp custom dimensions before the integer mine ceiling.

Reject illegal and paused moves without changes. Keep flags through expansion, clear questions on open and test signed surplus flags. Independently check neighbours, zero regions and numbered borders, win exactly on the last safe tile, direct and chord loss with the hit mine, automatic flags and frozen results. Check reset, first valid open, injected milliseconds, pause exclusion, terminal time and display saturation. Plant a compiling behavioural fault and observe a failed assertion.
Squares, mines, numbers and moves, for any size.

**Phase:** 1
**Needs:** none
**Surface:** no
**Threat model:** the engine runs in a program and in a kernel: no system call, no floating point, no unbounded loop; every input, seed and stored byte is untrusted; one thread per game or calculation.

**Build order:**

1. Write `engine/board.c`. Done when: a random game equals a plain model.
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [x] Model the board and its moves in `engine/board.c`. Done when: a million random moves match a plain model. Cheaper substitute: a fixed size.
- [x] Open connected empty squares without recursion. Done when: a 500 by 500 empty board opens inside a fixed memory bound. Cheaper substitute: recursion.
- [x] Set the levels Easy 10 x 10 with 14, Medium 15 x 13 with 34 and Hard 24 x 16 with 81, and custom boards of 8 to 40 by 8 to 24 with 5 mines up to 22 percent. Done when: each limit and one past it is tested. Cheaper substitute: the three levels.
- [x] Cycle flag, question mark and empty, and leave the question mark out when it is off. Done when: the table passes for all three states and both settings. Cheaper substitute: flags only.
- [x] Open the neighbours of a number only when its flags match it. Done when: matched, unmatched and wrong flags each pass, and a wrong flag can lose. Cheaper substitute: opening always.
- [x] End the game: flag what is left on a win, show mines and wrong flags on a loss, and take no more moves. Done when: the Cleared and Lost states of the design come from a replay. Cheaper substitute: a message.
- [x] Count the time from the first open square to the end, at most 999 in the window. Done when: a clock given by the test drives it and pausing stops it. Cheaper substitute: the system's clock.
- [x] Commit: `engine: board and rules`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §1 | b3bc37a062b0792f9159166624d0203e72ed0137
> **Review:** `docs/reviews/d01-t01-s1.json`

## 2. Reasoning solver
> **Started:** 2026-12-17T03:31:15Z

What a careful person can conclude, each step with the squares it comes from. It makes the boards and gives the hints.

**Corrected 2026-12-17 after plan review:** Use `engine/reason.h` and the board neighbour function. Only immutable visible clues, proved mines, marks and total enter the solver, never the mine bitmap. A question is unknown. Check player flags for joint compatibility, but derive actions independently of those assumptions. Use caller storage for up to 960 cells. Return distinct invalid, contradiction, budget or capacity, ambiguous and proved results. Clear the conclusion on refusal. Bound enumeration by candidate assignments. Combine exact feasible counts across independent groups and free cells without counting placement multiplicities.

Order by single clue, overlapping pair then exact total, with row-major clues and targets and safe before mine for one proof. Report full same-action targets, contributing clues and marks, total and component membership for exact proofs. Check each action and tier, replay the evidence, exhaust small boards against every compatible layout, vary hidden placements, and force exhaustion both before and during enumeration. Compile behavioural mutations for each rule, ordering, proof and refusal and observe assertion failures. See design/SPEC.md lines 98 to 110 and design/minesweeper.html lines 225 to 230.

**Phase:** 1
**Needs:** none
**Surface:** no
**Threat model:** the engine runs in a program and in a kernel: no system call, no floating point, no unbounded loop; every input, seed and stored byte is untrusted; one thread per game or calculation.

**Build order:**

1. Write `engine/reason.c`. Done when: no conclusion is ever wrong.
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [x] Reason from one number at a time in `engine/reason.c`. Done when: 100,000 boards give no wrong conclusion. Cheaper substitute: guessing.
- [x] Reason from two numbers that overlap. Done when: the same test passes. Cheaper substitute: single numbers.
- [x] Count exactly by groups with the mines left, within a budget. Done when: small groups agree with trying every case. Cheaper substitute: estimates.
- [x] Return each conclusion with its squares, its numbers and its kind. Done when: a test rebuilds it from those squares alone. Cheaper substitute: the result.
- [x] Give the easiest conclusion first. Done when: no step is given while an easier one exists. Cheaper substitute: any.
- [x] Commit: `engine: reasoning`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §2 | ab3758a1b7b410a3f7baf551b6eac64edabc0c80
> **Review:** `docs/reviews/d01-t01-s2.json`

## 3. Hexagon boards
> **Started:** 2026-12-17T04:00:16Z

The same game with six neighbours, through one neighbour table.

**Corrected 2026-12-17:** Reciprocity and nearest centres alone accepted wrong shapes and gap clicks. Carry a checked shape through construction, moves, save and restore, and visible solver input. Compare exact sets on even and odd rows including corners against an independent distance model. Run both rule and solver suites on each shape and compare restored clues and continued play where the shapes differ.

Share integer tile bounds between §12 drawing and hit testing. Use the approved point-up polygon including its boundary, two-unit gaps, half pitch on odd rows and no hit outside. Check a million points against independent polygon and nearest-centre oracles. §13 uses Left and Right on the same row, Up and Down in the same column (left diagonal from odd rows, right from even rows), Shift with Up or Down for the other diagonal. Stay put at a missing neighbour. Register geometry and tests in the game and engine test build as applicable, call the suites and plant separate topology, solver, restore, geometry and navigation faults.

**Phase:** 1
**Needs:** none
**Surface:** no
**Threat model:** the engine runs in a program and in a kernel: no system call, no floating point, no unbounded loop; every input, seed and stored byte is untrusted; one thread per game or calculation.

**Build order:**

1. Write the table in `engine/board.c`. Done when: both shapes pass the same tests.
2. Solve on it. Done when: the solver passes too.

- [x] Choose the neighbours by shape in one function in `engine/board.c`. Done when: every square of 1,000 boards is its neighbours' neighbour in both shapes. Cheaper substitute: a second engine.
- [x] Run every test of rules and solver on hexagons. Done when: all pass. Cheaper substitute: squares only.
- [x] Find the hexagon under a point in `engine/hex.c`, with rows shifted by half. Done when: a million points agree with the nearest centre. Cheaper substitute: the box around it.
- [x] Move by arrow keys to the neighbour a person expects. Done when: the table of all six ways and edges passes. Cheaper substitute: skipping every other.
- [x] Commit: `engine: hexagon boards`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §3 | 15f23f51ff9e38a71ee5dab811f4b4966d0a4637
> **Review:** `docs/reviews/d01-t01-s3.json`

## 4. Boards that never need a guess
> **Started:** 2026-12-17T04:57:37Z

The promise in the window, "No guessing needed", is made here.

**Corrected 2026-12-17:** The original counts could pass without a usable first opening or proof. Register the generator and executable tests. Supply checked shape, level, size, seed, first cell and capacity with caller-owned work storage. §13 uses the first-open API for new games and practice reopens. Preserve existing marks, refuse a flagged first cell, start the clock only on acceptance and leave Ready untouched on refusal.

Replay from the actual first opening using visible §2 deductions only, exclusively SINGLE for Easy. A stall or any non-proof refuses publication. Bound the number of placements, local relocations and complete replays, with a deterministic constructive recovery for presets. For custom offers search downwards one count at a time within the shared attempt limit. Retain the highest proved lower layout for explicit acceptance without regeneration. On no proof return no board. Test exhaustion, refusal, decline, lower counts and acceptance at the same cell.

Verify exact settings, clues, protected neighbourhood and both shape parities independently. Replay 10,000 seeds per shape and preset to completion. Include fixed seed vectors, layout diversity, forced preset recovery on every first square and an ambiguous placement repaired by identifiable mine relocation. Compile faults in each guarantee. On Windows time whole operations for 100 seeds at each level and shape including crowded custom boards, proof and fallback. Check the specified 99th sample after sorting, report worst observations as well. The freestanding engine bounds work without reading a host clock.

**Phase:** 1
**Needs:** none
**Surface:** no
**Threat model:** the engine runs in a program and in a kernel: no system call, no floating point, no unbounded loop; every input, seed and stored byte is untrusted; one thread per game or calculation.

**Build order:**

1. Write `engine/make.c`. Done when: every board is finished by reasoning alone.
2. Time it. Done when: the hardest size is inside its budget.

- [x] Make a board from a seed and the first square, which is free with all its neighbours. Done when: the same seed and square give the same board on every machine. Cheaper substitute: the system's random numbers.
- [x] Repair a board that needs a guess by moving mines. Done when: 10,000 boards of each level and shape are finished by reasoning alone. Cheaper substitute: throwing boards away.
- [x] Keep Easy to one number at a time. Done when: no Easy board needs more in 10,000. Cheaper substitute: fewer mines.
- [x] Take under 100 ms for each level, and at most 2 seconds for a custom board. Done when: the 99th of 100 seeds of each is in time. Cheaper substitute: waiting.
- [x] Give no board rather than one that was not proved, with the largest number of mines that can be. Done when: a custom board of 40 x 24 with 211 mines ends inside the budget with one or the other. Cheaper substitute: playing an unproved one.
- [x] Commit: `engine: boards without guessing`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §4 | aa084598c30ca03947b2c14f3c60dee98ea9b7b8
> **Review:** `docs/reviews/d01-t01-s4.json`

## 5. Practice: hints and undo
> **Started:** 2026-12-17T04:14:44Z

Where to look, then why, then the move. It teaches, so it is not counted.

**Corrected 2026-12-17:** The first wrong flag is not necessarily identifiable from the clues. Follow design/SPEC.md and §18. Report a contradiction without highlighting a square or offering a move. Compare indistinguishable visible positions with different mine layouts. Only visible facts and the total reach the solver. Distinguish invalid input, insufficient space, exhaustion, ambiguity, contradiction and the first-open prompt. Clear prior answers on refusal, reserve all storage in caller memory and reject stale actions.

Register practice in the production and test targets and use the game move path. Test each stage, numerical reasons and singular and plural actions for both shapes, including single, overlap and exact rules. Complete 10,000 boards by hints after their first open. Compile separate faults in hint, refusal, undo and persistence paths.

Log one reversible group per successful practice action including flags, chords, floods and multi-target hints. Refuse before mutation when the bounded journal is full. Reset on new game. Compare every intermediate state for 1,000 undos, including counters, marks, hit, elapsed time, terminal events, refusals and continuation. Preserve history through save and restore, retain unknown extensions and support earlier saves. Reject checksum-valid malformed history before publication.

**Phase:** 1
**Needs:** none
**Surface:** no
**Threat model:** the engine runs in a program and in a kernel: no system call, no floating point, no unbounded loop; every input, seed and stored byte is untrusted; one thread per game or calculation.

**Build order:**

1. Write `engine/practice.c`. Done when: a board is finished by hints alone.
2. Cover it in `tests/engine_tests.c`. Done when: the checks fail on a planted fault.

- [x] Give the numbers to look at, then the reason, then the squares in `engine/practice.c`. Done when: 10,000 boards are finished by following hints alone. Cheaper substitute: the answer.
- [x] Write each reason in the words of the contract for its kind. Done when: each kind has its sentence and names the right numbers. Cheaper substitute: one sentence.
- [x] Detect flags that contradict the numbers. Done when: the contract warning is returned with no target, even when no individual wrong flag can be proved. Cheaper substitute: a hint built on it.
- [x] Take back every move, a lost game included. Done when: any 1,000 moves undone give the first board. Cheaper substitute: one step.
- [x] Commit: `engine: hints and undo`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §5 | f76d6153dd0373ac8c2596c3af4ef4ed32601d4b
> **Review:** `docs/reviews/d01-t01-s5.json`

## 6. Statistics and the kept game
> **Started:** 2026-12-17T03:48:54Z

What is counted, and the bytes that keep it.

**Corrected 2026-12-17:** The outcome previously implied recovery of corrupt values. Keeping requires preserving the damaged bytes, warning once and starting clean. Count terminal transitions once through the production move path. Abandoning a board has no effect. Compare 500 mixed finishes against a model for each shape and level and chronological shape totals, including empty values, win percentage and winning seconds only. Restart, reload, repeated events, practice and custom games must not add results.

Use checked lengths, version and CRC with bounded extensions. Reject every truncation and inconsistent state including checksum-valid mutations before publishing. Preserve unknown fields through edit and restart. Protect unsupported versions and oversized data from replacement. Restore a running game paused with a new clock origin. §3 integrates hex neighbours in restore and §5 integrates undo history. §21 connects the per-user SDK folder, window position, saved move acknowledgement after replacement, one warning per quarantine and a retryable unsaved warning.

Use the SDK on Windows with a private ordinary directory and fixed filename. Serialize each load including recovery and each save across processes, never the whole game. Refuse special objects. A unique SDK part file records an unfinished write. Only its writer may discard it on failure. Leave abandoned parts alone. Under the guard recheck ownership and compatibility before replacement, archive damage without overwriting earlier evidence and report missing, unreadable, failed quarantine and failed writes separately. SDK request 1797479294276426-fab1f9 covers the guard and folder.

Register engine and adapter in production and run both test targets. Check first and subsequent saves, real kills around replacement with byte comparisons and a succeeding retry, opposite close orders, concurrent recovery, repeated damage and unreadable or unwritable files. Exercise short writes, flush and disk failures at the SDK write boundary. Check user and working directory isolation on folder integration. Plant faults to verify rejection.

**Phase:** 1
**Needs:** none
**Requested-by:** impossible/apps 1797580671453578-5342e2
**Resumed 2026-12-18:** SDK D07 T01 §23 shipped the per-user folder, exclusive transactions, read allocation status and test hooks at 702bdfc. Use the guard for inspection through quarantine or verified replacement. Keep fault injection in a separate test build.
**Surface:** no
**Threat model:** the file can be missing, cut short, damaged, read-only or written by a newer version; two copies of the program can run; the program can be killed during a write.

**Build order:**

1. Write `engine/store.c`. Done when: every broken file is survived.
2. Write `src/store_file.c`. Done when: a kill leaves the old or the new file.

- [x] Count games, wins, streaks, best and average time for each level and shape, and leave practice and custom boards out. Done when: a script of 500 games gives the numbers of a plain model. Cheaper substitute: wins only.
- [x] Write the format with a version and a checksum in `engine/store.c`. Done when: board, marks, clock, level, settings and statistics read back equal. Cheaper substitute: plain text with no check.
- [x] Read any bytes in `engine/store.c`. Done when: each cut-off prefix and 100,000 random files give a clean start or the data and never a crash. Cheaper substitute: trusting the file.
- [x] Keep what a newer version wrote and this one does not know. Done when: an unknown field is still there after a save. Cheaper substitute: dropping it.
- [x] Replace the file in one step in `src/store_file.c`. Done when: killing the program at 200 random moments leaves the old or the new file. Cheaper substitute: writing in place.
- [x] Set a damaged file aside as `.damaged` and say so once. Done when: the program starts clean and the old bytes are kept. Cheaper substitute: deleting it.
- [x] Let two copies of the program share the file. Done when: the last one closed wins whole, and no mixture is ever read. Cheaper substitute: a lock that stops the second.
- [x] Commit: `engine: statistics and the kept game`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py .` exits 0 and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-18 | §6 | 6efdbadbfbcb1c98614016dd63f7405f068b0d27
> **Review:** `docs/reviews/d01-t01-s6.json`

## 7. Native frames and layouts against the design
> **Started:** 2026-12-17T02:31:38Z

The design is in `design/`. This is the tool that will judge the built program. The program's own side, the start that shows one state, comes with its window.

**Phase:** 0
**Needs:** none
**Surface:** no
**Threat model:** Python 3.14 in WSL drives our trusted Windows build or a local test fixture. Each invocation owns fresh private scratch, with no competing writer inside it or hostile links, junctions or devices. Another Chromium may be installed.

**Corrected 2026-12-17:** The original model omitted scratch ownership and interpreter version. Use a new directory on each retry, remove temporary captures on exit and retain named difference images. Report capture and comparison failures by state with nonzero status. See design/SPEC.md, lines 151 to 158.

**Corrected 2026-12-17 after plan review:** Use the following capture contract and regressions in `tests/test_check_native.py`.

1. Each fresh output contains `<slug>-<theme>.png` and `layout.json` keyed by that slug, with scalar ink and fill. Require matching ordered items except colours and combine dark then light. Test each theme independently.
2. Assert exact calls for all 14 states by default and for a subset, reject unknown states, omit one theme and corrupt the last requested state.
3. Check the original selected box in `design/check_design.py` before rebasing a subtree. Reject a one pixel translation even with identical frames.
4. Reject a failed exit with complete output, truncated PNG or JSON and missing output on retry.
5. Default to `build/linux/Minesweeper.exe`, allow `--program` for fixtures, convert paths with wslpath and kill the Windows tree with a kill-on-close job or the local process group on timeout. Test a sleeping descendant and the deadline.
6. Reopen retained state and theme difference PNGs and verify changed pixels. Report layout errors by name, missing captures without a fabricated image and image write failures with their cause.
7. Section 9 proves Windows capture, tree termination and grey smoothing.
8. Test both partial modes against included and excluded changes, absent and ambiguous targets.

**Build order:**

1. Write `tools/check_native.py`. Done when: it refuses a wrong frame.
2. Run the design's own check. Done when: every state matches.

- [x] Run `python3 design/check_design.py` and `--symbols` from a clean checkout. Done when: all 28 frames and their layouts match and every symbol is the SDK's. Cheaper substitute: one screenshot.
- [x] Write `tools/check_native.py <state...>`, which runs the program once for each state and theme with `--design-state <state> --theme <theme> --out <folder>`, joins what it wrote and calls `design/check_design.py --candidate`, with `--below-title` and `--within` passed on. Done when: a stand-in program that copies the design's own frames and layout passes. Cheaper substitute: comparing with its own last frame.
- [x] Stop a run that hangs, with its children, after 30 seconds. Done when: a stand-in that sleeps is reported by state and leaves no process. Cheaper substitute: waiting.
- [x] Refuse what is missing or wrong. Done when: a missing state, a wrong size, an element moved by a pixel, an erased text and a colour three steps off each fail by name in `tests/test_check_native.py`. Cheaper substitute: a score.
- [x] Write the difference picture of a failed state to the scratch folder. Done when: its path is in the output. Cheaper substitute: a plain no.
- [x] Commit: `tools: native frames and layouts against the design`

**Test checkpoint:** `python3 design/check_design.py` prints that all frames and layouts match, and `python3 -m unittest tests.test_check_native` passes.

> **Verified:** 2026-12-17 | §7 | 751ad601f66b61c59123d0015156fba68280c567
> **Review:** `docs/reviews/d01-t01-s7.json`

## 8. Selenium UI and the colours of the contract
> **Started:** 2026-12-17T03:12:24Z

One typeface and one table of colours, so that no page brings its own.

**Corrected 2026-12-17 after plan review:** Measure each layout character with the approved browser faces at every used size, including Light and the 900 request resolved to Bold. Check digit widths for changing counters. Exercise the production faces, named SDK resources, every app token, primary gradient and contrast mapping in the Windows test host. Compare 20 or more pixels per theme for active Mica (premultiplied 80 percent), active opaque, inactive solid and contrast, including reactivation. Contrast overrides manual and automatic themes. Preserve system accent slots for SDK controls and fixed app accents for the board. The host drives successive appearance snapshots here. Section 9 wires the window, section 17 tests typed dimensions and section 20 persists the choice.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Colours" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** read every word and number at a glance.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Embed the faces. Done when: each weight measures as in the design.
2. Write the colour table. Done when: no other file names a colour.

- [x] Embed Selenium UI Light, Regular, Semibold and Bold from Impossible Fonts with its licence in `assets/fonts/`. Done when: the advance of every character in `design/layout.json` is within a quarter pixel of the page's. Cheaper substitute: a system font.
- [x] Write the colours and gradients of `design/SPEC.md` "Colours" for dark, light and contrast in `src/colours.c`. Done when: a test finds no colour value in any other file of `src/`. Cheaper substitute: a colour where it is used.
- [x] Draw the window's surface over Mica, and whole when transparency is off or the window is inactive, in `src/surface.c`. Done when: all forms equal the contract's fill at 20 points. Cheaper substitute: a flat grey.
- [x] Follow the system's theme, contrast and accent while running in `src/colours.c`. Done when: each change is in the next frame and nothing typed or played is lost. Cheaper substitute: a restart.
- [x] Commit: `window: typeface, colours and surface`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-17 | §8 | efdbd2812427ab4d8b01a29e4a0fc23f5a835f5a
> **Review:** `docs/reviews/d01-t01-s8.json`

## 9. Window, first row and pages
> **Started:** 2026-12-17T05:36:36Z

**Corrected 2026-12-17:** The original checkpoint left the release launch, activation and capture boundary implicit. Open the normal SDK window, report startup or paint failures and adopt the activation API when available. Verify live scale changes at 150 percent and a 96 DPI capture target sharing its renderer. Check both themes on the completed regions, including missing ink, displacement and wrong fills. Reject malformed requests, unknown states, locked or unavailable paths and interrupted writes without a successful partial pair or access to saved play. Release rejects capture switches.

Check Hard and both custom extremes on each shape, 360 and 400 minima and stationary board geometry through message changes (§14 messages, §24 scrolling). Test Difficulty, practice Undo and Hint, Flag, Pause only during play, More and New game in both Tab directions with keyboard-only focus (§§13, 15, 16 and 18 own actions). Bind footer and counters to board changes, timed repaint, pause, end, saturation and reset. Correct the preview's truncated negative magnitude and verify the largest surplus.

**Integration:** Feed live appearance, activation (SDK request 1797477114792535-092eba) and backdrop changes into the §8 renderer. Verify the next frame without losing play. Use the embedded faces for every label.

The frame of every state: the row with the level, the counters, the board's place and the foot.

**Phase:** 2
**Needs:** display-session
**Requested-by:** impossible/apps 1797546136993801-895ad8
**Resumed 2026-12-18:** Adopted the window activation implementation in green SDK build 50146572696 (553ec37, pin commit 4285192). SDK stamp 302ea74 has identical program sources and its CI was cancelled. The next frame follows SDK activation and keeps the board and flags.
**Requested-by:** impossible/apps 1797555081230840-5e0e32
**Resumed 2026-12-18:** Green SDK dfcc923 supplies the authored symbol grid from D01 T02 §17. Pin 6cd85be replaces the dependency on optics. The Flag control now uses the 20 grid directly. The isolated New game and clock comparisons are recorded in the self-review.
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Layout" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see at once how the game stands.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/window.c`. Done when: the Ready state is right but for the inside of the board.
2. Walk it by keyboard. Done when: the order of focus is the contract's.

- [x] Lay out the window for each level and shape by `design/SPEC.md` "Layout" in `src/window.c`. Done when: the size equals `design/layout.json` for Easy, Medium and hexagons. Cheaper substitute: a fixed window.
- [x] Draw flags left, new game and time in `src/counters.c`. Done when: counts below zero, 999 and every digit keep their place. Cheaper substitute: moving digits.
- [x] Draw state and the mark "No guessing needed" in the foot in `src/window.c`. Done when: each state has its words, and the mark is there in every game but practice. Cheaper substitute: a message.
- [x] Start in one state with `--design-state` and `--theme`, with the clock stopped, no motion, grey smoothing and transparency off, and leave its frame and element list in `--out` per §7. Done when: a Windows capture proves grey smoothing regardless of desktop settings, a hung Windows fixture loses its whole tree under §7, a separate capture build works via `--program`, a release build refuses it, two runs give the same bytes, and name, box, text, type, radius, ink and fill come from the live element tree in the notation of `design/layout.json`. Cheaper substitute: a list written by hand.
- [x] Draw that window at 96 DPI whatever the scale of the desktop, with its client area from y = 32 until the title bar is hosted. Done when: a desktop at 150 percent gives the same frames. Cheaper substitute: refusing to run.
- [x] Draw symbols with the SDK's icon control from the pinned SDK. Done when: `python3 design/check_design.py --symbols --pinned` passes. Cheaper substitute: copied outlines.
- [x] Raise the program from tier 0 to tier 1 in `app.json` and `CMakeLists.txt` with the first window call. Done when: the build's measured tier equals the declared one (the SDK refuses more than is used). Cheaper substitute: the highest tier.
- [x] Commit: `window: first row, counters and foot`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-18 | §9 | cdefe14608f7064f46604540dc2340ba513b5477
> **Review:** `docs/reviews/d01-t01-s9.json`

## 10. Windows 11 title bar

> **Started:** 2026-12-21T08:56:33Z

The SDK's title bar, with the program's icon and name, and nothing drawn in its place.

**Phase:** 2
**Needs:** display-session, caption
**Requested-by:** impossible/apps 1797860290451413-dc61ae
**Resumed 2026-12-21:** SDK 0dc2be4 passed Build 50790921161 and contains stamp 2e4c619 and icon-menu fix 5dab8dd. This resolves the SDK dependency 1797847566516394-d61373 and the build requirement reported to Watcher in 1797847566489427-b40e36. Restore the private desktop walk by checking HTSYSMENU at the icon centre, posting WM_NCLBUTTONDOWN in screen coordinates, observing menu ownership and dismissing with Escape.
**Requested-by:** impossible/apps 1797842831611162-312b35
**Integration:** Adopt SDK 99e09c4 (Build 50745508268) through a green descendant containing its stamp 2e4c619. Use `im_window_set_caption`, `im_window_caption_metrics` and `ui/controls/title_bar.h` as in `samples/gallery/main.c`. Classify device pixels, preserving client interaction, icon menu, free drag and native button reservations.
**Corrected 2026-12-21:** The original integration allowed the pre-stamp build. Require the exact green descendant and the pinned probe. The old layout check named an icon absent from the layout manifest. Use the Window specification for its geometry and the SDK compact left inset for the embedded Brand PNG (a left header expands to 48 DIPs). Verify native icon installation and system-menu hit independently. Report any registration, metrics, icon, layout or draw failure explicitly without using stale caption geometry.

**Input proof:** Keep a single page origin for capture, layout, scrolled input and resizing. Check toolbar and cell hits on both shapes across fractional DPI and maximise/restore. In private Windows tests check native button reservations, snap target, icon and keyboard menu, 48 DIP free drag, move, double-click, cancellation, minimise, maximise, restore and close. Check pointer, pen, touch and keyboard routing without firing game actions from the caption. Verify close veto while storage is blocked, repeated close, cancellation, retry and explicit discard. Record any host-only behaviour not exercised.

**Frame proof:** Compare Ready, Playing, Medium, Hexagon tiles, Lost, Cleared and Paused in dark and light through the production caption path. Reject missing or displaced title text and incorrect icon pixels. Verify inactive base surface, tertiary title and half-strength icon and their restoration in both themes.

**Surface:** yes
**Fidelity:** `design/SPEC.md` "Window" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** know the window, move it and close it.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Adopt the SDK commit that meets the Need. Done when: the build passes on it.
2. Host the title bar. Done when: the window behaves as any other.

- [x] Build with an SDK that has the Windows 11 title bar, by moving `sdk.json` to a green commit in a commit of its own when the pinned one lacks it. Done when: `python3 tools/sdk_ready.py --pinned caption` exits 0 and the build passes. Cheaper substitute: an unpinned copy.
- [x] Host the title bar with the icon from `identity/` and the title Minesweeper in `src/window.c`. Done when: the icon is 16 DIPs square at (16,8) per Window, and title and first row agree with `design/layout.json`. Cheaper substitute: a painted strip.
- [x] Leave minimise, maximise, restore, close, snap choices, system menu and drag to the host via `im_window_set_caption` (Window). Done when: the walk over each passes by pointer, touch and keyboard. Cheaper substitute: a button of our own.
- [x] Show the inactive window in `src/window.c` as Window specifies. Done when: an inactive window has the plain surface and the paler title. Cheaper substitute: one look.
- [x] Compare the states that are built with the title bar in them. Done when: `python3 tools/check_native.py` passes for each of them without `--below-title`. Cheaper substitute: the rest of the window.
- [x] Commit: `window: the Windows 11 title bar`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-21 | §10 | 6ec848314c7b5387ee7b62f8d55cc7862201abde
> **Review:** `docs/reviews/d01-t01-s10.json`

## 11. Square board
> **Started:** 2026-12-18T01:49:33Z

The board as approved, in all its states.

**Corrected 2026-12-18:** The original checks left the redraw workload, independent geometry oracle and rendering beyond the fixed captures implicit. Exercise real board transitions, including question, wrong flag, press, hover and keyboard focus. Use the engine's board faces and the same live layout for the program and capture. Recreate the approved examples only in the capture target from the preview's mine lists and moves. Never load reference pixels or layout into the program. Keep the existing capture refusals and prove a fresh retry after failure. §13 owns play actions and §24 owns scaling tiles to fit and scrolling.

**Plan review:** Enumerate the board separately from the 32 shell elements, guard capacity and render a 960-cell board with symbols. Compare production client hits and focus rectangles to independent pixel bounds including title offset and fractional DPI. Verify painted question and wrong marks, pointer exit, cancellation, keyboard-only tile focus and loss of focus. Check each numeral against the Bold glyph at 0.55 tile size in both palettes. Count tile draws through live paint including timer, activation, transparency, focus removal, surface replacement and failed render followed by retry. Preserve fresh full render equality.

**Phase:** 2
**Needs:** display-session
**Requested-by:** impossible/apps 1797614198331979-fdcf93
**Resumed 2026-12-18:** SDK D07 T01 §26 shipped client leave tracking at 9a79c7c. Clear uncaptured hover on IM_POINTER_LEAVE, preserve held contacts and verify the next paint and re-entry.
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Board" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** read the numbers and choose a square.
**Treatment:** own drawing: the board is the program's own picture.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/board_view.c`. Done when: the square states pass.
2. Draw only what changed. Done when: both ways give the same frame.

- [x] Draw covered, open, pressed, hovered, flagged, questioned, hit and wrongly flagged squares in `src/board_view.c`. Done when: the board of the states Playing, Ready, Lost and Cleared passes in both themes. Cheaper substitute: one tile picture.
- [x] Draw numbers 1 to 8 in their colours and weights in `src/board_view.c` per the Board contract. Done when: each has distinct monochrome ink and the correct role. Cheaper substitute: coloured dots.
- [x] Use one geometry in `src/board_view.c` for drawing, hit testing and focus per Layout. Done when: a million points agree with independent rectangle containment including gaps, edges, custom bounds and 100 to 300 percent scale. Cheaper substitute: two.
- [x] Draw only squares that changed in `src/board_view.c` per Board. Done when: 1,000 seeded random games equal a full redraw pixel for pixel, unchanged tiles avoid rasterisation and theme, scale, size and surface changes invalidate stale pixels. Cheaper substitute: everything.
- [x] Commit: `window: the square board`

**Test checkpoint:** `python3 tools/check_native.py "Ready" "Playing" "Medium" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel. The same with `"Lost" "Cleared" --within "Game board"`.

> **Verified:** 2026-12-18 | §11 | 4da6008b77d4ca1c528e76cf0bcc1ea4042be657
> **Review:** `docs/reviews/d01-t01-s11.json`

## 12. Hexagon board
> **Started:** 2026-12-18T20:23:09Z

The same board in hexagons.

**Corrected 2026-12-18:** The square-only window and capture paths currently omit hexagon cells. Use engine hex_box and hex_hit in the production board view, including fractional scale, title offset, alternating rows and gaps. Test live input against independent polygon containment at pixel centres. Keep the approved HF deal and moves in capture only. Use the real renderer for a labelled state sheet in both themes, including keyboard focus and both hint roles. Verify changed pixels and failure recovery. §13 owns actions, §18 connects hint commands and §24 handles fitting and scrolling.

**Plan review:** Assert production glyphs, symbols, digit sizes and roles, two hint fills and keyboard focus in both themes. Check partial coverage of diagonal edges at integer and fractional scales. Compare retained and fresh pixels through adjacent changes, hint and focus removal, theme and DPI changes, surface replacement and retry after a failed render. Check live mouse, touch and pen feedback through gaps, leave, re-entry, cancellation, DPI and focus changes.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Board" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** the same game with six neighbours.
**Treatment:** own drawing: the board is the program's own picture.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Extend `src/board_view.c`. Done when: the hexagon state passes.
2. Find the square under a point. Done when: a million points agree.

- [x] Draw hexagons in `src/board_view.c` with smooth edges from the engine's geometry. Done when: the state Hexagon tiles passes in both themes. Cheaper substitute: cut squares.
- [x] Draw every state of a square for hexagons in `src/board_view.c` too, focus and hint included. Done when: a sheet of all states is in `docs/design-log.md` and each is told apart. Cheaper substitute: covered and open only.
- [x] Find the hexagon under finger and pointer with `hex_hit` in the engine. Done when: a million points agree with the hexagon that is drawn there. Cheaper substitute: its box.
- [x] Commit: `window: the hexagon board`

**Test checkpoint:** `python3 tools/check_native.py "Hexagon tiles" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-19 | §12 | 6091e0d89ac1c5d33b7ae7795235e82aab50f6f7
> **Review:** `docs/reviews/d01-t01-s12.json`

## 13. Playing by pointer, touch and keyboard

> **Started:** 2026-12-18T23:39:23Z

Every way to open, flag and open around, and every way to change one's mind.

**Corrected 2026-12-19:** Wire `src/play.c` through the production window, renderer and build. Follow design/SPEC.md Rules and Keyboard, touch and screen reader. Use game_first for a proved first opening and game_move thereafter. Preserve marks, practice, settings and scores, reset only the game on restart. §14 owns end messages, §15 menus, §16 pause, §17 custom offers, §18 hint and undo, §20 settings, §21 persistence, §22 sound, §23 motion, §24 zoom, §25 announcements.

Exercise both shapes through the event callback in `tests/play_tests.c`, including painted neighbours and mode, a complete game per input method, keyboard edges, cancellation on focus, capture and DPI loss, competing contacts, gaps, release outside, repeat keys, 469/470 ms and late delivery. SDK 8f2a47d exposes only primary mouse transitions. Request 1797637135132581-0a5013 asks impossible/apps for distinct buttons and system double clicks. Require actual SDK delivery before accepting these gestures.

**Plan review:** Adopt the green SDK mouse delivery commit separately and test live Windows delivery before stamping. Register play-tests in CMake and test_window.py. Require cancelled gestures to leave cells, marks, clock and history unchanged even after re-entry. Clear pressed feedback. Test both release orders, correct, insufficient and misplaced flags, eligible neighbours and a winning chord on both shapes. Schedule a stationary 470 ms hold alongside the clock and consume its release.

Route pre-opening marks through game_move. Only MADE starts time. Preserve Ready for BAD_REQUEST and UNPROVED and retain OFFER for §17. Exercise undo then open, full practice history and retry after reset. Both restart routes clear gestures, offers and history, keep level, shape, dimensions, practice, settings and scores, and select a fresh seed for a new opening.

Check full mark cycles with and without questions, counter changes and both mode directions for each device. Test single activation per action key, both focused buttons, arrows at both row parities and boundaries, Home and End at row ends and Page Up and Down at column ends.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Keyboard, touch and screen reader" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** play without thinking about the controls.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/play.c`. Done when: a board of each shape is finished in each way.
2. Break off each gesture. Done when: nothing is opened.

- [x] Open with click, tap, Space and Enter in `src/play.c`. Done when: leaving the square before release opens nothing. Cheaper substitute: acting on press.
- [x] Flag with right click, long press of 470 ms and F in `src/play.c`. Done when: the long press flags once and does not open on release. Cheaper substitute: right click only.
- [x] Open around with double click, middle click, both buttons and Enter in `src/play.c`. Done when: pressed neighbours show while held and nothing opens when the flags do not match. Cheaper substitute: double click only.
- [x] Switch flag mode with its button and F outside the board in `src/play.c`. Done when: a tap flags and the button shows that it is on. Cheaper substitute: a hidden mode.
- [x] Move by arrows, Home, End, Page Up and Page Down in `src/play.c`. Done when: a whole board is finished by keyboard alone. Cheaper substitute: Tab through all squares.
- [x] Start a new game with the button and F2 in `src/play.c`. Done when: the board is Ready at 000 with the same level. Cheaper substitute: a question each time.
- [x] Commit: `window: playing`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-19 | §13 | 28a3b9516789d8fbcac398268ced3f39134b25b8
> **Review:** `docs/reviews/d01-t01-s13.json`

## 14. Result under the board

> **Started:** 2026-12-19T08:36:40Z

The end of a game is told without covering the board.

**Corrected 2026-12-19:** Use the live game transition in `src/play.c`, with pre-move best for the current level and shape. A tie keeps the prior best. Custom has no tracked best. Use the contract clock and practice wording. The result and its actions in `src/result.c` are shared by the real window and native capture. Grow the normal SDK client under the board and shrink on restart. Do not move the board, overwrite the score, steal focus on repaint or lose the result if resizing is refused. Exercise wins and losses on both shapes, first, improved, tied and slower times, practice, custom, wrapping, focus, Enter, F2, pointer activation and reset through `tests/play_tests.c`. Include a private window size check. Practice Undo uses the engine history, with general undo controls owned by §18.

**Plan review:** Register `src/result.c` in WINDOW_SOURCES. Custom wins show only "Cleared in mm:ss." since the aggregate score is not a custom record. Practice Undo reverses either ending when history exists. Test New game focus, Tab and repaint, Enter and reset focus, and result visibility and actions in a constrained client. Run the full SDK app build including live gameplay and window tests alongside the native comparison. §21 owns restored result wording and round trips.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Messages" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** know how it went and play again.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/result.c`. Done when: both ends pass.
2. Play on. Done when: one key starts the next game.

- [x] Show time and best time after a win in `src/result.c`. Done when: a first win, a better one, a worse one and a practice win each have the contract's words. Cheaper substitute: one sentence.
- [x] Show what practice offers after a loss in `src/result.c`. Done when: the state Lost passes and practice offers Undo. Cheaper substitute: a red banner.
- [x] Give New game the focus in `src/result.c`. Done when: Enter starts the next game. Cheaper substitute: a click.
- [x] Commit: `window: the result`

**Test checkpoint:** `python3 tools/check_native.py "Lost" "Cleared" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-19 | §14 | 56096db1291528a6ab6e3f16cb411e5884fdbf17
> **Review:** `docs/reviews/d01-t01-s14.json`

## 15. Level and More menus

> **Started:** 2026-12-22T02:03Z

**Corrected 2026-12-22:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-22T02:03:17Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s15-chain1.md`.

Two menus hold all that is not the game itself.

**Corrected 2026-12-22:** The section named one file and five summary items. It now names what the build needs. The SDK's `im_menu` measures WinUI's own rows (a 12 px check, a circle for a radio item) and WinUI's shadow, which are not those of `design/layout.json` and the frames. So `im_menu` supplies the behaviour (items, focus, pointer, touch, keys, scrolling) on the contract's rectangles and `src/menus.c` paints them. The question uses `im_content_dialog` in the same way with the measures of the contract's own dialogs, in `src/dialog.c`, which §17, §19 and §20 reuse. The section did not say that a new size also resizes the window, what a running clock does behind the question, or what happens to an open menu when the window loses focus, is paused, is resized or shows a save problem.

**What each entry does:** Easy, Medium, Hard, Square tiles and Hexagon tiles start a new game here. Practice mode, Custom…, Statistics, How to play and Settings are handed on by name in `View.entry` and open nothing yet: §18, §17, §19, §19 and §20 build what they open. Screen reader names, roles and announcements are §25, motion §23, and tiles that shrink to fit §24.

**Clock:** `design/SPEC.md` "Rules" lets the clock stop only at the end and in pause, so it runs on behind a menu and the question. Cancel changes nothing: board, marks, elapsed time and pause state are those of a game in which the menu was never opened.

**Question:** `game_replace` in `src/play.c` is the one way a level, a shape or §17's custom board replaces a game. It asks while a game is Playing or paused, whichever entry was chosen, and never in Ready, Cleared or Game over. It checks for a failed save when an entry is chosen and again when Start is pressed, and then shows the notice of §21 instead of replacing anything. The question names what was chosen ("Start a Medium game?", "Start with hexagon tiles?") and says "This board and its time will be lost." with Start and Cancel. **Corrected 2026-12-22:** the title was "End this game?", which Start does not answer; the design check found it.

**Modal input:** An open menu or question owns all keys, text, wheel and pointer input. F2, P, F, H, Ctrl+Z, arrows, and a press or release that began before it opened never reach the game. Opening one cancels a held square, a long press and a held key.

**Focus:** A menu closed by Escape, Alt, a press beside, its own button or an interruption, and a question that is cancelled, give the focus back to the control or square that had it before the menu opened. In keyboard use the menu's own button counts as that control when the menu was opened from it. An interruption that brings its own surface goes first: pause gives the focus to Resume and a save notice to Retry, and the control or square of before gets it only when that surface has closed by its own rule (§16, §21).

**New game:** It has the chosen level's width, height and mines, or the same ones when only the shape changes (a custom board keeps its own), the Ready state, a clock of 000, no marks, undo, hint, result or open custom offer, and keeps settings, statistics, scores, flag mode and practice. It is a revision of its own and is saved at once, before any move.

**Keyboard:** Alt or F10 pressed and released alone moves the focus to the level button and shows its ring; pressed again, or Escape, puts the focus back where it was. Alt with another key, a pointer press, or a loss of focus before the release is no tap, and Alt+Space still opens the system menu. On either button Left and Right change between the two, and Enter, Space or Down opens. In an open menu Up and Down go round, Home and End go to the ends, a first letter finds its entry, Left and Right open the other menu, Enter or Space chooses once on release, and Escape or Alt closes it. Tab stays in the menu. In the question Tab and the arrows go between the buttons, Enter and Space press, and Escape cancels.

**Pointer:** A press beside a menu closes it and does nothing else: no square opens and no other button acts, on the press or its release. A press on the menu's own button closes it. A second press of a double click never reaches the question that the first one opened.

**Interruptions:** Losing focus, minimising, locking, a save notice and a scale change close the menu. Minimising, locking and a save notice also cancel the question. A resize or a theme change keeps either open, inside the window, with the same entry in focus. While the last save failed, choosing a level shows the save notice of §21 instead of starting a game.

**Window:** A new size sets the client size of the window and never changes theme, scores, settings or practice. A maximised window stays maximised and takes the new size when it is restored. Where Windows refuses a size or allows less, the new game is laid out and hit in the size that the window really has, as a result is in §14, and the next restore tries again. Squares that lie outside a window which Windows keeps smaller than the board are §24, which shrinks and scrolls. The focus goes to the first square.

**Phase:** 2
**Needs:** display-session, menus, dialog
**Requested-by:** impossible/apps 1797902029711996-dbf79b
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Menus", "Controls", "Dialogs" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** find the rest when it is wanted.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; the disk is full, a write is interrupted or the program ends while a newly chosen game is saved.

**Text size and disabled entries:** No entry of either menu is ever disabled, so none is drawn so. Rows that grow with Windows' larger text are §26, for every control at once.

**Build order:**

1. Pin the SDK. Done when: both readiness commands and the build pass.
2. Register `src/menus.c`, `src/dialog.c`, `tests/menu_tests.c` and both frame states, and draw both menus. Done when: `menu-tests` builds and both states pass.
3. Route keys and pointer into the menus, then the question. Done when: the keyboard and pointer walks pass.
4. Replace the game and fit the window. Done when: the matrix of the question, the native sizes and the relaunch pass.

- [x] Build with an SDK that has flyouts and menus and the content dialog, by moving `sdk.json` to a green commit in a commit of its own when the pinned one lacks it. Done when: `python3 tools/sdk_ready.py --pinned menus` and `python3 tools/sdk_ready.py --pinned dialog` exit 0 and the build passes. Cheaper substitute: an unpinned copy.
- [x] Register `menu-tests` in `CMakeLists.txt` and `tests/test_window.py`, and both states in the frames that `test_square_frames` compares. Done when: the suite runs both and fails when one flyout element is moved by a pixel. Cheaper substitute: a check by hand.
- [x] Draw `×`, `·` and `…` in `view_label` of `src/window.c` by decoding UTF-8. Done when: the hint "10 × 10 · 14 mines" has the design's width of 97.47 and a missing glyph still fails the frame. Cheaper substitute: ASCII look-alikes.
- [x] Open the level menu with sizes, mines and both shapes in `src/menus.c`. Done when: the state Difficulty menu passes and a test finds the check on exactly the level and the shape in play for all levels and both shapes. Cheaper substitute: a list in the window.
- [x] Open More with practice, statistics, help and settings in `src/menus.c`. Done when: the state More menu passes and a test receives in `View.entry` the name of each entry, and of Custom…, once by pointer and once by keyboard; what it opens is proved where that is built. Cheaper substitute: buttons in the row.
- [x] Paint rest, pointer over, pressed, keyboard focus and a contrast theme in `menu_draw` of `src/menus.c`. Done when: a test reads from the pixels `SubtleFillColorSecondary` under the pointer, `SubtleFillColorTertiary` when pressed, a ring 2 px wide for the keyboard only, and in contrast the system's highlight pair on the row in focus and window colours on the others. Cheaper substitute: any change of colour.
- [x] Keep an open menu inside the window in `menu_layout` of `src/menus.c`. Done when: at 360 x 182, at 100, 150 and 300 percent, every entry can be brought into view and chosen by keys, wheel and touch. Cheaper substitute: cutting it off.
- [x] Reach and close both by keyboard in `src/play.c`. Done when: the walk of "Keyboard" above passes in `tests/menu_tests.c`, and posted Alt, F10 and Alt+Space keys act on the built program. Cheaper substitute: pointer only.
- [x] Give an open menu or question all input in `src/window.c`. Done when: a test sends each key and held press of "Modal input" above, runs the clock past the long press, lets go after the menu or question has closed, and finds the encoded game, flag mode, pause, tile in focus and held state unchanged. Cheaper substitute: comparing the saved game only.
- [x] Close on a press beside and on each interruption in `src/window.c`, `src/pause.c` and `src/session.c`, and put the focus back. Done when: each line of "Pointer", "Interruptions" and "Focus" above has a test that fails without it, and the next arrow or Space acts on the control or square of before. Cheaper substitute: Escape only.
- [x] Ask in `src/dialog.c` before a level or shape ends a game. Done when: a table of Ready, Playing, paused, Cleared and Game over by each of the five entries asks exactly in Playing and paused, before anything changes, and Cancel, Escape and an interruption leave the encoded game byte for byte as in a twin game that never opened the menu, at the same clock; a clock moved by several seconds while the menu and then the question are open shows and counts them as in the twin, and stands still in a paused game. Cheaper substitute: losing the game, or a stopped clock.
- [x] Draw the question with the measures of the contract's dialogs in `src/dialog.c`. Done when: a test reads its boxes (at most 360 wide, title 20/28, buttons of equal width, inside the window at 360 x 182), smoke, text, focus ring and contrast colours at 100, 150 and 300 percent, and presses Start and Cancel by mouse, pen, touch and keys at each. It reads rest, pointer over and pressed from the pixels, sees no ring after a pointer, and finds that a release outside, a cancelled pointer and a second release act on nothing and one press acts once. Cheaper substitute: the SDK's default look.
- [x] Replace the game only through `game_replace` in `src/play.c`. Done when: after each entry a test finds everything that "New game" above lists, and with a failed save each level, each shape and an open question's Start show the notice and keep the game until it is saved or given up. After each replacement, a new shape on a custom board included, a first opening by pointer gives the board the asked number of mines, none in or beside the opened square by that shape's neighbours, and a proof by the solver. Cheaper substitute: the menu's own reset, or a check of the empty board.
- [x] Keep the chosen game through a failure in `src/session.c`. Done when: a full disk, an interrupted write and an end of the program during the first save after a choice each leave a file that opens as the whole old or the whole new game; after a save that succeeded, a program ended without a close opens the chosen game; and of two running copies that choose different games the file holds one of them whole while a busy one is told so and can retry. Cheaper substitute: only a normal close.
- [x] Fit the window to the new board in `src/window.c`. Done when: a native test compares the client in DIPs with sizes worked out in the test from the contract's measures after Medium, Hard, Hexagon tiles and Easy, finds a maximised window still maximised after a change and at the new size once restored, and finds the first square in focus and the same size after a relaunch; and with a refused size every square inside the client is hit where it is drawn and the next restore asks for the size again. Cheaper substitute: comparing the program with itself.
- [x] Commit: `window: level and More menus`

**Test checkpoint:** `python3 tools/check_native.py "Difficulty menu" "More menu" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel. `menu-tests.exe` and the native window test pass through `tests/test_window.py`.

> **Verified:** 2026-12-22 | §15 | 545ef163aeb070e0eba7452e09477907f537cf86
> **Review:** `docs/reviews/d01-t01-s15.json`

## 16. Pause

> **Started:** 2026-12-19T10:11:26Z

The clock stops and the board cannot be studied.

**Corrected 2026-12-19:** Add `src/pause.c` to WINDOW_SOURCES and share the production pause presentation with capture. Preserve board_elapsed in milliseconds via board_pause, discard partial gestures and active tile focus, suppress accessible cell data and release cached tile pixels. While paused do not draw cells or allow gameplay. Show the veil and focus Resume. Restore the prior tile on explicit resume. Ignore repeat P, modifiers, late releases and unrelated activation changes. Never resume on activation or unlock.

Exercise both shapes in `tests/play_tests.c` through view_event and a deterministic clock. Verify a ten-minute pause and 100 ms after each resume, identical pixels and inaccessible cell semantics across different boards, no stale actions, and reset from pause. Run the normal SDK suite and the native checkpoint. §25 owns platform screen reader publication, which must use the hidden cell state. SDK request 1797675071877873-5a64db owns event delivery for minimization and session locking. Require the actual SDK events before checking the automatic pause item. Do not lock the operator's session.

**Plan review:** Resume through the toolbar, P or Resume only. Reject background clicks and isolate the release. Tab must skip the hidden grid. Test Space and Enter on both controls, key repeats, pointer cancellation, refusal outside Playing and idempotent automatic pause. Share the production clock across input, paint and timer. Record covered fixture geometry separately from live semantics. §21 owns crash recovery and saving the frozen clock even without a move.

**Phase:** 2
**Needs:** display-session, pause-events
**Requested-by:** impossible/apps 1797693439377860-191132

SDK ced4706 adopted in 5a1b11e. Use IM_WINDOW_MINIMIZED_CHANGED and IM_SESSION_LOCK_CHANGED from D07 T01 §36. Verify repeated notifications and delivery while inactive.

**Surface:** yes
**Fidelity:** `design/SPEC.md` "Messages" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** leave the game and lose nothing.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/pause.c`. Done when: the state passes.
2. Leave the window. Done when: it pauses by itself.

- [x] Hide the board and stop the clock with the button and P in `src/pause.c`. Done when: the state Paused passes and no square can be read from the frame or by a screen reader. Cheaper substitute: a dimmed board.
- [x] Pause in `src/pause.c` when the window is minimised or the session locks. Done when: the time is the same after ten minutes away. Cheaper substitute: running on.
- [x] Go on with Resume, P or a click on the toolbar Pause button in `src/pause.c`. Done when: the time goes on from where it stopped to the tenth of a second. Cheaper substitute: a new second.
- [x] Commit: `window: pause`

**Test checkpoint:** `python3 tools/check_native.py "Paused" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-19 | §16 | 96d91af1df82a069f7f3d4a3dbe8a1386aabca38
> **Review:** `docs/reviews/d01-t01-s16.json`

## 17. Custom board
> **Started:** 2026-12-26T22:37Z

**Corrected 2026-12-27:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-26T22:28:16Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s17-chain1.md`. All 12 findings from chain 1's plan review are addressed as follows. First (Finding 1, preserved mine count while editing dimensions): track `custom_mines_wanted` separately from transient edits in Width and Height; while typing in Width or Height (`on_text`), update only the `"5 to <max>"` caption using `(clamp(w, 8, 40) * clamp(h, 8, 24) * 22) / 100` without calling `im_number_box_set_limits` on Mines; clamp Mines' upper limit and value (`min(custom_mines_wanted, max_mines)`) only on committed Width or Height (`on_value`, blur, Tab, Enter, or Start), and update `custom_mines_wanted` only when the user edits or commits Mines directly; test replacing `"18"` with `"40"` (typing `'4'` then `'0'` leaves Mines at `"38"`), deletion, undo (`Ctrl+Z`), invalid-input restoration, and shrinking to `8 x 8` clamping Mines to `14`. Second (Finding 2, 64-bit field drawing arithmetic): convert 16.16 `view_snapped` device coordinates back to 16.16 DIPs using 64-bit intermediate rounding `to_dip(dev_px, scale) = (im_fixed)((num >= 0 ? num + half : num - half) / scale)` where `num = (int64_t)dev_px * IM_ONE` and `half = scale / 2`, never 32-bit `dev * IM_ONE`; verify actual field pixels and hit targets at 100, 125, 150, 175, 200, 250, and 300 percent DPI and during partial redraw with non-zero `(v->left, v->top)`. Third (Finding 3, persistence failures on extended save): widen `**Threat model:**` below and exercise `CST1` + `SAVE_MAX` saves through byte-by-byte truncation, bit flips, invalid `CST1` payloads, disk-full or write error (`FILE_WRITE_ERROR`), busy lock (`FILE_BUSY`), access error (`FILE_READ_ERROR`), failed replacement, and unconfirmed read-back (`unverified`), verifying recovery preserves both the last good game and remembered custom dimensions. Fourth (Finding 4, unsaved-game replacement recovery): store `pending_replace` and `pending_question` on `View` when `game_replace` runs while `v->unsaved` is true; when `Retry` succeeds in `session.c`, clear `pending_replace` and resume `game_replace(v, v->next, q)` (which asks `"Start a Custom game?"` before replacing a running or paused game); choosing `Play on`, `Escape`, or `Close anyway` clears `pending_replace` without mutating the game or `g->custom`; test retry with Start, retry with Cancel, and Play on or abandonment. Fifth (Finding 5, mutually exclusive hint and offer): `offer_show` calls `hint_close(v)` before opening the offer, and `hint_ask` and `hint_full` call `offer_close(v)` before opening a hint; test both transitions (`hint -> OFFER/UNPROVED` and `OFFER -> hint`) in both square and hexagon shapes. Sixth (Finding 6, pointer capture and selection redraw): track `custom_captured` (`-1` or `0..2`) for active pointer, touch, or pen capture inside a number box; route captured move, up, and cancel back to the owning box so dragging out and releasing over `Start` or `Cancel` never activates a button; cancel capture cleanly via `IM_INPUT_POINTER_CANCEL` on `IM_WINDOW_FOCUS_LOST` or `IM_DPI_CHANGED` without blurring or validating unfinished text; propagate `im_number_box_on_event`'s `out_repaint` flag before `dialog_event`'s pointer-move early return so intra-box selection drags repaint immediately; test mixed input, drag-out release over `Start`, mid-drag DPI change, and intra-box selection drag. Seventh (Finding 7, complete offer acceptance and wave proof): snapshot `v->offer.layout` before accepting via keyboard and pointer in both shapes; assert exact retained `map` (no regeneration), original `first` opened with zero clue, wave origin `turn[first] == 0` with strictly increasing `turn[j]` by distance and intermediate `motion_share` progression, motion suppression when `animations == 0` or `reduced_animation == true`, exactly one sound (`OPEN_SOUND` or `WIN_SOUND`) when `sounds == 1` and zero sounds when `sounds == 0` or on `OFFER`, `UNPROVED`, `Change`, or `Escape`, saved accepted mine count with restart read-back, and rejected acceptance on tampered or stale offers through the window. Eighth (Finding 8, independent custom persistence proof): test `Custom (non-default) -> Easy (preset) -> close -> restart -> reopen Custom` proving exact `CST1` read-back without falling back to the active board, plus the same intervening-preset restart test after accepting a reduced-mine offer (`Play with <can>`). Ninth (Finding 9, bounded per-field partial redraw): do not put per-field fingerprints in `alike()`; add `uint64_t detail;` to `Look` in `src/window.h` and compute per-field visual hash in `damage.c` `look_add()` (checked in `look_same`), so typing, selection drag, and caret blink mark only the changed field box (and caption if max changed) dirty; assert `v->partial == true`, bounded dirty pixel area (under 15 percent of window), and byte-for-byte pixel equality with full `view_draw`. Tenth (Finding 10, number-box init failure recovery): initialize the 3 number boxes before committing `im_content_dialog` (or roll back `im_content_dialog_destroy` cleanly on failure); on any `im_number_box_init` failure (positions 0, 1, 2, or inner sub-allocations via `im_alloc=test_alloc`), destroy partially initialized boxes, leave `v->dialog.owner == NULL` and prior game untouched, keep an existing offer intact if opened from `Change` (calling `offer_close` only after `dialog_open` succeeds), show a non-fatal dismissible refusal message `"Could not open Custom board. Free some memory and try again."` with `"Close"` and `"Retry"` (or keep offer with retryable `Change`), restore usable focus, and prove subsequent retry succeeds cleanly. Eleventh (Finding 11, plan verdict spelling): proceed only on `PLAN: complete`. Twelfth (Finding 12, `Change` returns straight to selected Mines): when opening Custom board from `"Change"` (`OFFER_CHANGE`), prefill the attempted dimensions `(b->width, b->count/b->width, v->offer_asked)` and focus and select `CUSTOM_MINES` (`box[2]`) directly so the player can adjust Mines and press `Enter` without re-entering Width or Height or tabbing; test this flow end-to-end.

**Integration:** A live appearance change while typing must preserve the unfinished dimensions and focus.

Any board between the limits.

**Corrected 2026-12-22:** Nothing here asked before a custom board ends a game. §15 owns the question in `game_replace`; Start of this dialog goes through it.

**Corrected 2026-12-26:** Grounded against the current repository before building. First, `sdk.json` already pins `19799f7e3b5b7291ae853065a62ea49f5c7e3485`, where both `tools/sdk_ready.py --pinned dialog` and `number` exit 0 (`ready`); item 1 needs only verification and build, with no new SDK pin bump commit. Second, `src/menus.c` replaces the §15 `v->entry` placeholder for `CUSTOM` (`i == 3`) with `dialog_open(v, CUSTOM_BOARD)`, while keeping `v->entry` cleared on menu open so existing `tests/test_guide.py` regexes remain valid, and `tests/menu_tests.c` updates its `Custom…` assertions to verify opening `CUSTOM_BOARD`. Third, `src/custom.c` hosts three SDK `im_number_box` controls (`ui/controls/number_box.h`, `IM_NUMBER_BUTTONS_HIDDEN`, `calculates = false`, `wraps = false`, `keeps_invalid = false`, `small_change = 1`, `large_change = 10`, font `face_for(&v->faces, 400)` at 14 DIP, whole-number `im_number_look` with `step = 1`, names `"Width"`, `"Height"`, `"Mines"`, limits `[8, 40]`, `[8, 24]`, `[5, (w*h*22)/100]`) inside the SDK `im_content_dialog` (`CUSTOM_BOARD` kind, `Start` primary, `Cancel` close), matching `design/layout.json` (`custom-board`: 3 cards at `y = 192, 252, 312`, `312x56`, 4 px gap, number boxes `84x32` radius `4`, `Start`/`Cancel` `152x32` at `y = 421`). Dynamic Mines caption `"5 to <max>"` updates live while typing Width or Height using integer clamping `(clamp(w, 8, 40) * clamp(h, 8, 24) * 22) / 100`. Empty text on blur or commit restores the minimum (`8` for Width and Height, `5` for Mines); non-numeric text restores the previous valid number; decimals round to the nearest integer within limits; out-of-range values clamp to the nearest limit. Fourth, live appearance, theme, contrast, text-scale, and DPI changes (`IM_THEME_CHANGED`, `IM_DPI_CHANGED`, `IM_WINDOW_FOCUS_LOST`) preserve unfinished typed dimensions, selection, caret, and field focus without auto-validating or resetting the boxes; `IM_NUMBER_FORMAT_CHANGED` and `IM_CLIPBOARD_CHANGED` forward to the boxes; locked or unavailable clipboard fails safely without modifying text. Fifth, on `Start`, validate all three boxes and clamp through `board_custom`, then pass `Setup` to `game_replace(v, next, "Start a Custom game?")` without mutating `v->game.custom` beforehand; Cancel of the dialog or Cancel of `game_replace` leaves both the running or paused game and remembered custom dimensions unchanged, and only when `begin()` installs a `CUSTOM` board (or `game_accept` installs an offered layout) does `v->game.custom` update. Sixth, after the first square on a Custom board, when `game_first` returns `OFFER`, show `"No board with <N> mines can be solved here without a guess."` (wrapped across lines for narrow boards, bold 14/600) with `"Change"` and primary `"Play with <can>"` (focus on `"Play with <can>"`); clicking `"Play with <can>"` calls `game_accept` (re-proving retained bytes without regeneration), updates `v->game.custom.mines = <can>`, starts the §23 opening wave from `first` via `play_moved`, plays sound if enabled, and saves; clicking `"Change"` declines the offer (no wave, board stays `READY`) and reopens Custom board; pressing `Escape`, flagging, or starting a new game declines the offer with no wave; if `game_first` returns `UNPROVED`, show the same refusal message with `"Change"` only and never play an unproved board. Seventh, persist `Game.custom` via an optional 11-byte terminal TLV `CST1` (tag `0x43`, length `8`, `"CST1"` + `u8 w` + `u8 h` + `u16 mines`) in `engine/store.c` right before `window_tag`, using `SAVE_MAX = SAVE_WITH_PLACEMENT + CUSTOM_BYTES` while keeping `SAVE_WITH_PLACEMENT` unchanged for backward compatibility with existing tests (`tests/make_tests.c:119`); zero-valued `Game.custom` omits the TLV so legacy test byte offsets stay exact, older saves without `CST1` decode cleanly (`SAVE_OK`) and default to the active custom board's size or `{18, 12, 38}`, and out-of-range `CST1` payloads return `SAVE_UNSUPPORTED`. Eighth, update `docs/guide/playing.md`, `docs/guide/keys.md`, and `tests/test_guide.py` (removing `"playing"` from `NOT_YET`, adding `"custom"` to `KEY_SOURCES`, adding dialog, number-box, and offer rows plus negative fault cases); at stamp time only (when §17 flips to `[x]`), remove the §17 line from `README.md` `"## What is not there yet?"` and switch `tests/test_readme.py`'s §17 check to §24. Ninth, verify with `custom-tests` (unit, integration, and fault injection), `engine-tests`, `menu-tests`, `settings-tests`, `reading-tests`, `damage-tests`, `test_guide`, `test_check_native` (adding `custom-board` moved-element faults), `tools/check_native.py "Custom board" --below-title` (light and dark), `test_window.py` (`test_custom`, `test_square_frames`, and real-program custom board plus restart walk), and the binding Claude Opus visual check (`docs/design-check-prompt.md`) on light and dark PNGs of both Custom board dialog and crowded-board offer state.

**Corrected 2026-12-27 (after plan review):** All 10 findings from chain 2's plan review are addressed in place without widening `**Threat model:**` (locked at `761f88115252688e8144c2d8f88885783c09e421`). First (1): when `Retry` succeeds in `src/session.c` `choose()` and `v->pending_replace` is true, clear `pending_replace`, resume `game_replace(v, v->next, q)`, and if `v->game.revision` changed immediately call `save(s, true)` for a second verified save (with failure recovery); test forced termination before another input and failure on the second save. Second (2): raise production save caps to `SAVE_MAX = SAVE_WITH_PLACEMENT + CUSTOM_BYTES` across `engine/store.h`, `engine/store.c` (top decode guard and terminal TLV prefix bounds), `src/store_file.h:8` (`FileWork.bytes[SAVE_MAX]`), and `src/store_file.c:29,88,100` (`im_read` and `game_encode`), testing a max-size practice save with `CST1`, `WND1`, record-win, and unknown extensions through the real file writer, verifier, and restart. Third (3): separate persistence recovery modes so failed replacement and unconfirmed read-back (`FILE_WRITE_ERROR`, `FILE_BUSY`, `FILE_READ_ERROR`, `unverified`) preserve the previous good file on disk where available, damaged or truncated saves (`SAVE_DAMAGED`) archive to `.damaged`, show one `"Damaged save"` notice, and start fresh with default custom dimensions, and unsupported saves (`SAVE_UNSUPPORTED`, including invalid `CST1`) stay untouched on disk with `"Cannot open this game"`. Fourth (4): complete the keyboard and focus contract so ordinary `Level -> Custom…` opens focused on `CUSTOM_WIDTH` with text selected (finding 10), `Change` opens focused on `CUSTOM_MINES` with attempted dimensions and text selected, `capture.c` blurs boxes for static frames, `Tab` and `Shift+Tab` traverse all 5 controls (`CUSTOM_WIDTH -> CUSTOM_HEIGHT -> CUSTOM_MINES -> ACCEPT -> ALTERNATE`), arrows, pages, and wheel step focused number boxes and scroll only when focus is on buttons or wheel is outside, `Enter` validates invalid or changed text in place or starts when already valid, `Escape` cancels and restores `v->dialog_back`, `Ctrl+Z` edits text without undoing practice moves, and focus rings appear on keyboard focus only. Fifth (5): test real clipboard and locale transitions via mock `v->host` callbacks covering successful and refused (`IM_HOST_FAILED`) paste and cut with unchanged text and selection on refusal, localized comma decimal rounding (`"12,5"` to `13`), live `IM_NUMBER_FORMAT_CHANGED` during unfinished input, and committed board values. Sixth (6): track pointer contact ownership (`custom_captured`, `custom_pointer_id`, `custom_pointer_device`), route matching move, up, and cancel to the owning box, ignore unrelated simultaneous contacts so no button fires accidentally, cancel active drag via `IM_INPUT_POINTER_CANCEL` on `IM_WINDOW_FOCUS_LOST` or `IM_DPI_CHANGED` without blurring or validating, and test simultaneous touch+touch and pen+mouse contacts. Seventh (7): give `UNPROVED` and stale or rejected offers actionable end states so `UNPROVED` leaves `READY` with `"Change"` focused (`Escape` returns to `GRID`, opening another square dismisses and retries), and failed `game_accept` declines and closes the offer restoring `GRID` focus with zero mutation to board, clock, sound, wave, or `g->custom`, allowing another first square cleanly. Eighth (8): test practice Undo after accepting fewer mines by flagging cells before first open, accepting `OFFER` in practice, verifying preserved flags, mine count, `g->custom`, and save, then undoing (`Ctrl+Z`) back to `READY` and verifying flags, mine count, clock reset, remembered dimensions, restart read-back, and next proved opening in both `SQUARE` and `HEXAGON`. Ninth (9): wire `src/capture.c` (`custom-board` and `custom-offer`), add `test_custom` and `"Custom board"` in `test_square_frames` in `tests/test_window.py`, and add a real menu-to-edit-to-Start-to-preset-to-restart walk asserting exact dimensions and mine count. Tenth (10): ordinary Custom entry selects `Width` on open so typing a replacement and pressing `Enter` starts immediately without pointer or preliminary deletion while preserving remembered values and approved appearance.

**Phase:** 2
**Needs:** display-session, dialog, number
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Dialogs" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** make the board one wants.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Write `src/custom.c` and wire `src/capture.c`. Done when: `python3 tools/check_native.py "Custom board" --below-title` exits 0 in both themes and `tests/test_check_native.py` fails when `Width`, `"5 to 47"`, or `Start` moves by 1 px.
2. Run `custom-tests` and `tests/test_window.py`. Done when: every limit, invalid, empty, localized, clipboard, live appearance, capture, offer, practice undo, unsaved retry, and menu-to-edit-to-Start-to-preset-to-restart walk passes.

- [x] Build with an SDK that has the content dialog and the number box, by moving `sdk.json` to a green commit in a commit of its own when the pinned one lacks it. Done when: `python3 tools/sdk_ready.py --pinned dialog` and `python3 tools/sdk_ready.py --pinned number` exit 0 and the build passes. Cheaper substitute: an unpinned copy.
- [x] Open the dialog with three number boxes in `src/custom.c`. Done when: the state Custom board passes. Cheaper substitute: a text field.
- [x] Keep width, height and mines inside the engine's limits, the mines by the size. Done when: each limit, one past it, nothing and letters are tested. Cheaper substitute: an error after Start.
- [x] Say after the first square when no board can be proved and offer the number of mines that can. Done when: the contract's message is shown for the crowded board, its button plays, and nothing is ever played unproved; the opening that its button plays begins the wave of §23 where that is built, and a refusal or a cancel begins none. Cheaper substitute: a hidden guess.
- [x] Ask through `game_replace` of §15 when Start would end a running or paused game. Done when: Cancel of the dialog and Cancel of the question each leave the game and the remembered custom numbers as they were, and Start of both begins the custom board. Cheaper substitute: ending the game at once.
- [x] Remember the last custom board. Done when: it is there after a restart. Cheaper substitute: the defaults.
- [x] Say in `docs/guide/playing.md` and `docs/guide/keys.md` how a Custom board is made and what the offer with fewer mines means, in place of "not there yet". Done when: `python3 -m unittest tests.test_guide` passes with rows for the dialog and its message. Cheaper substitute: the old sentence.
- [x] Commit: `window: custom boards`

**Test checkpoint:** `python3 tools/check_native.py "Custom board" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-27 | §17 | 88ce79e525e7cc3d643b2be0fc9a1fac119b2e3b
> **Review:** `docs/reviews/d01-t01-s17.json`

## 18. Practice in the window

> **Started:** 2026-12-22T06:46Z

**Corrected 2026-12-22:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-22T04:47Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s18-chain1.md`. That chain is complete, but its round was started without the design lens that a section with a surface takes, so it cannot be stamped. The code stands as it was reviewed there; this chain adds that lens. The paragraphs below now also say what the first chain found out about a press that would change nothing, the focus after a click, the height in a maximized window and the densest board.

Hints are shown on the board itself.

**Corrected 2026-12-22:** The message of a full history said "There is no room for more moves. Undo some first." with Close alone. The design check found that it does not say what is full and asks for an Undo that it does not offer.

**Corrected 2026-12-22:** No section switched practice mode on. §15 hands on the entry by name and this section acts on it.

**Corrected 2026-12-22:** The section said what a hint shows and left open how it behaves. Undo and Hint are already drawn by `navigation` in `src/window.c` since §9 and act on nothing, so the item that named them for `src/practice_view.c` now covers their actions. Only hexagons draw a hint today: `board_tile` in `src/board_view.c` leaves squares without one. The window grows only for a result, the message's lines hold 95 letters while a reason has up to 255, and `src/capture.c` reserves the message's height with a constant instead of asking for a hint.

**Practice mode:** The entry turns practice on or off and starts a new game with the same board, as "New game" of §15 lists it, with practice changed. It goes through `game_replace` in `src/play.c`, so it asks exactly when a level does. The question is "Start with practice mode?" or "Start without practice mode?". The window's own minimum width is 400 in practice and 360 without, from the start of that game on.

**Hint:** The button or H asks `practice_ask`. The first answer rings the numbers to look at and says what the engine returns, "Look at the marked number.", "Look at the marked numbers." or, when only the count of mines decides, "Look at the mines left.", with Close and Why?. Why? adds the reason and the ring of the squares it is about, with Close and Open it, Open them, Flag it or Flag them. That button does the move through `practice_apply` as one step of undo. Asking again starts again at the first answer. Before the first square, and when the flags contradict the numbers, the contract's sentence stands there with Close alone and no square is marked. A solver that finds nothing or runs out of its budget shows the sentence about the flags too, as the page does; no board that was proved gets there. When the history has no room left for a move or for all squares of a hint, nothing moves and the message says "The history of moves is full. Undo some to play on." with Close and Undo; each Undo frees the room that its step took, and the same move or hint works as soon as there is room for all of its squares; until then it is refused whole. A press that would change nothing anyway, such as one that opens a flagged square, says nothing and leaves a hint as it is.

**End of a hint:** Close, Escape, an accepted move, Undo, a new game and the end of the game take the message and every mark away. A press that changes nothing, flag mode, a menu, a cancelled question, a resize, a theme or scale change, a save notice and the loss of focus leave it as it is. In pause it stays, its marks are hidden with the board and its buttons, Undo and Hint are disabled until play goes on. A page that had scrolled to it stands at its top in pause, so that Resume is in view. It is never saved: a program that is started again shows no hint, while the moves made by hints and their steps of undo are there.

**Undo:** The button, Ctrl+Z and the Undo of a result take back one step, a lost or won game included. The button is disabled with nothing to take back. Undo never brings a message back. Ctrl+Z repeats while it is held, as in every Windows program, and H does not.

**Counted games:** H and Ctrl+Z do nothing, and neither button is there. No practice game changes a statistic, whatever is undone or finished in it.

**Focus:** Opening a message in keyboard use gives the focus to its button at the right, so Enter leads from the hint to the reason to the move. A click or tap on a button of the message that its answer replaces hands the focus on in the same way, without a ring. When the message goes, the focus goes back to where it was before the message, or to the board if that control is gone or disabled. The end of the game gives it to New game, as §14 says. Tab reaches Close and the other button after the board. The second press of a double click or tap that opened the reason never does the move, also where the page scrolls under it.

**Message:** It is the card of §14 with the same measures, at most three lines in the narrowest window. It makes the window taller by its height, and by the difference when its lines change, and gives back exactly what it took. A window that the player has sized since is left alone. A maximized window gives the height back at its restore. Where the window cannot grow, the page scrolls to the message as it does to a result. The saved window has the height without a hint.

**Time:** The solver runs in the window's own thread. Its budget is a constant, set in `view_init` in `src/window.c`, that every position of the walks below stays under.

**Corrected 2026-12-22 after round 1:** This line named `src/practice_view.c`. The densest custom board, 40 by 24 with 211 mines, did not stay under the budget: one answer there took 15,441,108 trials of the 2,000,000 allowed. `reason` in `engine/reason.c` now settles what single numbers and pairs of numbers decide before it tries anything, so the search is left with small groups.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Board", "Messages", "Keyboard, touch and screen reader" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** learn the reasoning on the board in play.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program or copy holds the files, the disk is full or the program ends at any moment; a saved practice game may be any that `game_decode` accepts, one that cannot be solved included.

**Not here:** The message that offers fewer mines for a crowded custom board, and its button, are §17; the walk of the densest board accepts that offer through `game_accept` until then. Telling a hint to a screen reader is §25, motion §23, larger text of Windows §26, scrolling a board that does not fit §24.

**Build order:**

1. Register `src/practice_view.c` and `tests/hint_tests.c`, ring squares, show the three steps on the card and ask the real solver in the capture. Done when: the state passes.
2. Act and undo by buttons and keys. Done when: the walks pass.
3. Size the window, switch practice and keep it all through interruptions and a restart. Done when: the matrix and the native walk pass.

- [x] Register `src/practice_view.c` in `WINDOW_SOURCES`, `hint-tests` in `CMakeLists.txt` and `tests/test_window.py`, and the state Practice hint in the frames that `test_square_frames` compares. Done when: the suite runs both, and `test_hint` of `tests/test_check_native.py` sees the comparison refuse a message element that was moved by a pixel. Cheaper substitute: a check by hand.
- [x] Ring squares in `board_tile` and `paint_tile` of `src/board_view.c`: cyan of 2 for a number, orange of 3 for a target, in place of the edge and the shade, inside the ring of the keyboard focus when both are there, and none on a pressed square. Done when: a test reads both rings from the pixels in both themes and in contrast at 100, 150 and 300 percent, alone, under the pointer and with the focus, and a hint that comes and goes leaves the pixels of a board painted afresh; on hexagons it reads both fills; and on both shapes a press takes the mark off its square and a press that is cancelled or let go outside puts it back. Cheaper substitute: a tint, or the hexagon's fill.
- [x] Ask the real solver for the scene practice-hint in `src/capture.c` and drop the constant height. Done when: `python3 tools/check_native.py "Practice hint" --below-title` exits 0 in both themes. Cheaper substitute: fixed marks and text.
- [x] Show the three steps of "Hint" above in `src/practice_view.c`. Done when: a test reads marks, text and buttons back after each step for no number, one and several, the single, overlap and exact rules, for opening and flagging, one square and several, on both shapes, finds no target marked before Why?, and finds exactly the squares of the solver's conclusion marked after it. Cheaper substitute: the answer at once.
- [x] Do the move from the message in `src/practice_view.c`. Done when: each of the four buttons gives the board of a twin game in which exactly the marked squares were opened or flagged through the engine, with the squares that open and the flags that a win sets by themselves, and one Undo gives back the whole board of before; a full history, and one with room for one move but not for the hint, move nothing and say so, a hint again after each Undo that frees too little, and play on once there is room. Cheaper substitute: leaving it to the player.
- [x] Undo by button and Ctrl+Z in `src/play.c`. Done when: a test takes back an opening, a flag, a chord, and a move of a hint by button and by key, a loss and a win by those and by the Undo of the result, and finds board, counters, clock and buttons of before and no message. Cheaper substitute: undo in the result only.
- [x] Answer H and Ctrl+Z in practice in `src/play.c` and leave them alone otherwise. Done when: each gives the encoded game and marks that its button gives, and in a counted game, in pause, with a press held, behind a menu, a question and a save notice, and with Alt or Shift added neither changes anything; Ctrl+Z held takes back a step for each repeat down to an empty history and stops there, and H held asks once. Cheaper substitute: the buttons only.
- [x] Say what to do before the first square and when the flags contradict the numbers. Done when: both sentences are shown with Close alone, on both shapes, and no square is marked; a saved board that cannot be solved, and a budget that runs out in the first and in the second pass of `practice_ask`, show the second, mark nothing, change nothing and leave the board playable. Cheaper substitute: silence.
- [x] End a hint as "End of a hint" above says in `src/play.c` and `src/practice_view.c`. Done when: a table of every line there passes with the message, the marks and the window's height read back. Cheaper substitute: Close only.
- [x] Disable Undo, Hint and the message's buttons in pause in `src/window.c` and `src/practice_view.c`. Done when: a test finds them disabled, skipped by Tab and dead to pointer and keys in pause and usable after Resume, with the same hint. Cheaper substitute: buttons that do nothing.
- [x] Hold a reason of any length in `src/result.c`. Done when: every sentence that `practice_why` can make, with the largest numbers, wraps inside the card at 400 and at the widest board on one to three lines, and a longer one fails the frame instead of writing past a line. Cheaper substitute: the longest one seen.
- [x] Give the message its height for every change in `view_event` of `src/window.c`. Done when: a test follows the client through hint, reason, move, close, loss, undo and new game back to the height it began with, also when Windows refuses to grow, when the player sizes the window between, and maximised, where the page scrolls until the buttons are inside; the tile under the pointer is hit where it is drawn at each step. Cheaper substitute: a fixed space for it.
- [x] Save the window's height without a hint in `sample_placement` of `src/session.c`. Done when: a program ended with a hint open, by close and by termination, comes back at the height of before the hint, with the same game and no hint. Cheaper substitute: closing the hint first on a normal close only.
- [x] Keep the moves of hints and Undo through a restart in `src/session.c`. Done when: after a move of several squares, a win by a hint, a loss, and an Undo of each, a program ended by close and by termination opens the same board, clock and scores with no hint, and every Undo down to the first move gives what it gives in a twin that never stopped, where a program that was terminated has the clock of its last save; and after a failed save of such a move and a retry the file holds it. Cheaper substitute: a test of the engine's own save.
- [x] Move the focus as "Focus" above in `src/practice_view.c`. Done when: a walk with keys alone finishes a board with H and Enter, Tab and Shift+Tab go through board, Close and the other button in both directions, the focus goes to the board when Undo empties the history under it and to New game when a win or a loss comes, as §14 says, Escape returns to the square or control of before, a pointer shows no ring, and a second press of a double click or tap on Why? opens nothing. Cheaper substitute: Tab each time.
- [x] Switch practice from the entry in `choose` of `src/menus.c`, with the minimum width in `src/window.c`. Done when: a test turns it on and off by pointer and by keys from Ready, Playing, paused, Cleared and Game over, reads both questions, finds after Cancel the encoded game of a twin that never opened the menu, at the same clock, running or paused, the check to stand in the menu exactly while it is on, both buttons to come and go, and board, level, shape, settings and scores kept, a custom board included; the new game is Ready at 000 with no open or marked square, history, result or hint, is a revision of its own, and is in the file before any move and after a restart; when the save of that new game fails, on and off, the notice stands over the new game, and its retry writes the chosen mode, which a restart opens; and a native test finds a client of 400 and of 360 for a narrow board, a refused smaller size in practice, and the mode kept after a relaunch. Cheaper substitute: a start option.
- [x] Finish boards by hints through the window in `tests/hint_tests.c`. Done when: 20 boards of each level and both custom extremes, 8 by 8 with 5 mines and 40 by 24 with 211 or as many as can be proved, on both shapes, are won by H and the buttons alone after their first square is open, no answer but a move is ever given, and the slowest answer and the most trials for one are printed and stay under 250 ms and half the budget. Cheaper substitute: the engine's own walk.
- [x] Leave practice out of the statistics. Done when: scores are unchanged byte for byte after ten practice wins, three losses and an undo out of each, and the foot says "Practice: hints and undo, not counted". Cheaper substitute: the words only.
- [x] Commit: `window: practice`

**Test checkpoint:** `python3 tools/check_native.py "Practice hint" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel. `hint-tests.exe` and the native window test pass through `tests/test_window.py`.

> **Verified:** 2026-12-22 | §18 | 80955a6b13bedd4715b258e1c35375082585a4fc
> **Review:** `docs/reviews/d01-t01-s18.json`

## 19. Statistics and help

> **Started:** 2026-12-22T07:32Z

Two dialogs to read.

**Corrected 2026-12-22:** The section named the two states and left open which numbers a level, a shape and a new player see, what Reset clears, what a running game does behind a dialog and what happens in a window that is lower than its dialog. The SDK's dialog is there since `37bea67`, so no pin has to move, and the question of §15 already uses it in `src/dialog.c`.

**Corrected 2026-12-22 after the plan review:** Reset saves as an explicit request, so that a failure is told even after "Play on" of the notice, where moves fail in silence. The checks of the safe default, of the focus, of interruptions, of the lines in a low window and of the result that stands behind the dialog are named one by one, the placeholders in `tests/menu_tests.c` are replaced, and the checkpoint runs the tests beside the frames.

**Opening:** The entries Statistics and How to play of the menu More open them, by pointer and by keys. They are modal as the question of §15 is: board, title row and keys behind them are dead. The game behind goes on as it does behind that question: a running clock runs on, since the board can still be seen, and a paused game stays paused. A save notice, minimising and a locked session take a dialog away as they take the question away, and nothing of it is saved.

**Closing:** Close, Escape and, in Statistics, the end of a reset lead back. Closing gives the focus to where it was before the menu was opened. Close has the focus at the start, and Tab goes round between the buttons that are enabled. No button of the two dialogs is orange.

**Statistics:** The numbers are those of the shape in play. Best stands for Easy, Medium and Hard as minutes and seconds, or "Not yet". Games played, Cleared with its percent rounded down, so that 100% means every game, Current streak and Longest streak are those of the three levels together. With no game played, Cleared is "0" without a percent. The last line is the average time of the cleared games of the level in play, "Average Easy time", "Average Medium time" or "Average Hard time", and in a custom game "Average time" of the three levels together; it is in whole seconds as the clock counts them, or "Not yet". No time passes 16:39, where the clock of a game ends. Practice and custom games are not in it, as `game_move` in `engine/store.c` leaves them out.

**Reset:** "Reset…" is disabled while the shape in play has no game counted. It replaces the dialog with the question "Reset these statistics?" and "Best times, games and streaks with square tiles will be lost." or "with hexagon tiles", with Reset and Cancel; Cancel has the focus, and Enter without a move of the focus is Cancel. Neither a key held since "Reset…" nor the second press of a double click or tap on it answers the question. Cancel and Escape lead back to Statistics with every number kept. Reset clears best times, games, wins, streaks and times of that shape alone, saves at once as an explicit request, and leads back to Statistics, which then shows a new player's lines. The game in play, its board, clock and settings are untouched. A result that was shown stays as it was said while the program runs; a restart no longer calls it the best time, since there is none. When the save fails, the save notice that every failed save brings stands there instead of the dialog, and its retry writes the cleared numbers.

**How to play:** The text of the page, in three paragraphs, with the names of the three moves in bold. Every way it names does what it says.

**A window lower or narrower than the dialog:** The dialog is 360 wide, or the window less 24. The text wraps to that. Where it is too low, title and buttons stay and what is between them scrolls, by wheel, by a finger, by Page Up and Page Down and by the arrows up and down; nothing is painted outside its part. The question of Reset does the same. A change of size or scale keeps the offset inside its limits.

**Corrected 2026-12-22 while building:** Three things that the build settled. The box of every dialog, its divider and its buttons are laid on whole device pixels, as the menus are, so that no edge is blurred at a fractional place. After a press or tap that answered a dialog or a menu, the second press of the same double click or tap does nothing on the board. Where text scrolls, a thin mark beside it shows where it stands, and a line under the title shows that it goes on above; the buttons keep 8 clear above and below in the lowest window.

**Phase:** 2
**Needs:** display-session, dialog
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Dialogs" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see how one does, and how it works.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program or copy holds the files, the disk is full or the program ends at any moment; the numbers may be any that `game_decode` accepts, up to the largest.

**Not here:** Reading a dialog aloud is §25, motion §23, larger text of Windows §26.

**Build order:**

1. Give the engine its reset, and `src/dialog.c` a kind of dialog with its own height, buttons and scrolling. Done when: a reset comes back from an encoded game, and the question of §15 passes as before.
2. Write both dialogs in `src/reading.c` and their scenes. Done when: both states pass.
3. Reset, interruptions and small windows. Done when: the matrix and the native walk pass.

- [x] Build with an SDK that has the content dialog. Shipped by §15 in `08224f9`. Done when: `python3 tools/sdk_ready.py --pinned dialog` exits 0. Cheaper substitute: an unpinned copy.
- [x] Clear one shape's scores in `game_forget` of `engine/store.c`. Done when: a test in `tests/store_tests.c` finds the other shape, the board, the history and the settings byte for byte, a new revision, no record of a win left that `game_decode` would refuse, and the cleared numbers after encoding and decoding, in Ready, Playing, Cleared with a new best, and Game over. Cheaper substitute: clearing the memory only.
- [x] Give `src/dialog.c` a kind with title, content, height and one or two buttons, and move the question of §15 onto it. Done when: every part of `menu-tests` that is about the question of §15 passes unchanged and the frames of the menus still match. Cheaper substitute: a second dialog beside it.
- [x] Show the numbers as "Statistics" above says in `src/reading.c`. Done when: a test reads every line for both shapes, for the three levels and a custom game, for no game, for games without a win, for one win, for 199 of 200 cleared as 99% and an average with a rest, and for the largest counts and times that `game_decode` accepts, each inside its column, and finds both dialogs painted with the colours of light, dark and a contrast theme, the ring of the focus included. Cheaper substitute: demo numbers.
- [x] Show the rules as "How to play" above says in `src/reading.c`. Done when: the text equals that of `design/layout.json` with its three bold names at the widths 360 and 336. Cheaper substitute: a picture.
- [x] Prove the ways that the rules name. Done when: a test opens by click, tap and Space, flags by right click, long press and F, and opens the neighbours of a finished number by double click and Enter, on both shapes. Cheaper substitute: trusting the text.
- [x] Ask the real dialogs for the scenes Statistics and How to play in `src/capture.c`, with the fixture's numbers in the game. Done when: the test checkpoint exits 0. Cheaper substitute: painted copies.
- [x] Open and close them as "Opening" and "Closing" above say in `src/menus.c` and `src/dialog.c`. Done when: a test opens both by pointer, touch and keys from Ready, Playing, paused, Cleared and Game over, finds the encoded game and clock of a twin after each way to close, the focus of before, and no press or key that reaches the board. Cheaper substitute: Close only.
- [x] Replace the placeholders for Statistics and How to play in `tests/menu_tests.c`, which want an entry and no dialog. Done when: both entries open their dialog by mouse, touch, pen and keys there, and Custom and Settings are checked as before. Cheaper substitute: dropping the two entries from the test.
- [x] Keep the focus and the interruptions of all three dialogs right in `src/dialog.c`. Done when: a test finds the focus on Close, and on Cancel in the question; Tab and Shift+Tab go round the enabled buttons, past a disabled Reset…; Escape in the question leads to Statistics with the focus on Close and from there to the control of before; loss of focus, a change of scale and a cancelled contact during a press do nothing; and minimising, a lock and a save notice take each of the three away. Cheaper substitute: the reading dialogs alone.
- [x] Reset as "Reset" above says. Done when: a test finds Reset… disabled with nothing to clear, every number kept after Cancel and after Escape, the shape in play cleared and the other kept in the window, in the file and after a restart, the same running game, and, when its save fails, also after "Play on" of an earlier failure, the notice, then the cleared numbers in the file after its retry and after a restart; Enter without a move of the focus, a held Enter or Space, a double click and a double tap on Reset… each leave both shapes as they were in the window and in the file. Cheaper substitute: clearing at once.
- [x] Leave the result behind the dialog alone. Done when: for a record win, a slower win, a custom win and a loss a test reads the same result before and after a reset, and after a restart one that names no best time. Cheaper substitute: a look at one of them.
- [x] Scroll what does not fit in `src/dialog.c`. Done when: a test at 360 by 182 brings every line of the two dialogs and of the question for both shapes whole into view, in their order, by wheel, finger, page keys and arrows, finds the offset inside its limits after the window grew, shrank and changed its scale, reads title and buttons inside the window all the time, and finds no pixel of the text outside its part at 100, 150 and 300 percent. Cheaper substitute: cutting it off.
- [x] Walk the built program in `tests/test_window.py`. Done when: Statistics, How to play, Reset with Cancel and with Reset are chosen by keys, the file shows the numbers of before and then none for that shape, and a relaunch keeps that. Cheaper substitute: the fakes alone.
- [x] Register `src/reading.c`, a test program `reading-tests` in `CMakeLists.txt` and `tests/test_window.py`, and both states in the frames that `test_square_frames` compares. Done when: the suite runs them and fails when one element of either dialog is moved by a pixel. Cheaper substitute: a check by hand.
- [x] Commit: `window: statistics and help`

**Test checkpoint:** `python3 -m unittest tests.test_window tests.test_store tests.test_engine` passes with `reading-tests.exe`, `menu-tests.exe`, `engine-tests.exe` and the native walk of Statistics, and `python3 tools/check_native.py "Statistics" "How to play" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-22 | §19 | 05756fceb7c5838aca2ed89b138e0cb6adc7cb3e
> **Review:** `docs/reviews/d01-t01-s19.json`

## 20. Settings

> **Started:** 2026-12-22T10:47Z

Each setting acts at once and is kept.

**Corrected 2026-12-22:** The section named the five settings and left open how the list of themes behaves inside the dialog, what turning a setting changes in a game that runs, when it is saved and how a failure is told, and what a low window shows. The SDK's dialog and menus are there since `37bea67`, so no pin has to move. The knob of a switch that is on is white in the light theme (`design/minesweeper.html`, `.light .sw`, and the frame `settings-light.png`); `MS_toggleKnob` in `src/colours.c` and its row in `tests/test_appearance.py` have the dark one for both.

**Opening and closing:** The entry Settings of the menu More opens the dialog, by pointer and by keys, as §19 opens its two. Board, title row and keys behind it are dead, the clock of a running game runs on and a paused game stays paused. Close, Enter on Close and Escape lead back to the focus of before. A save notice, minimising and a locked session take the dialog and an open list of themes away; what was turned stays turned. Close has the focus at the start. Tab goes from Close to the theme, the four switches in their order and back to Close; Shift+Tab the other way. Close is not orange.

**Theme:** The button shows the choice: "Use system setting", "Light" or "Dark". Click, tap, Enter, Space or Alt+Down opens a list of the three with a check mark at the choice: the menu of §15 with its keys, 4 below the button, except that Left and Right do nothing in it. Escape or a press beside it closes the list and nothing else; the focus is on the button again. A choice closes the list and colours the whole window, title bar and dialog included, in the next frame, Windows' own frame and caption buttons through `im_window_set_theme_mode`. A contrast theme of Windows wins over the choice, which is kept and seen once contrast is off. "Use system setting" follows a change of Windows at once.

**Switches:** Question marks, Show the timer, Sounds and Animations. A click or tap that is pressed and released on the switch turns it, as do Space and Enter; a touch has at least 44 by 44 around it. A held key, a cancelled contact, a lost focus and a release elsewhere turn nothing. The second press of a double click turns it back, as it does in Windows. Hover, press and focus are seen. **Corrected 2026-12-22:** It left open whose control that is. The switches have the measures of the SDK's ToggleSwitch, taken from `ui/controls/toggle.h`, and `src/settings.c` draws and presses them itself, as "Treatment" allows where the contract shows it: the page has the track in its own cyan and a dark blue knob that grows around its middle, and `im_toggle_draw` takes the accent of Windows, black and a knob that grows to one side; `im_toggle_handle_event` knows no Enter, no 44 by 44, no page that scrolls below a finger, and turns a switch by a drag that ends beside it.

**What each does:** With Question marks off, right click goes flag and empty; question marks on the board stay and the next mark of such a square is a flag; the history is untouched. With Show the timer off, the clock's symbol and digits are gone in the game and in pause, for a relaunch too; it counts on, and the message of a cleared game and the statistics still name times. Sounds and Animations are kept for §22 and §23 and change nothing yet.

**Kept:** Every turn and every choice of another theme saves at once as an explicit request; choosing the theme that is chosen saves nothing. Board, clock, history, statistics and the focus in the dialog are untouched. When a save fails, the save notice stands there instead of the dialog, the setting stays as it was turned, and the notice's retry writes it.

**A window lower or narrower than the dialog:** As in §19: title and Close stay, the cards scroll by wheel, finger, page keys and arrows. A control that Tab brings the focus to is scrolled whole into view. The words of a card wrap beside its control, and the card grows by them. A finger that turned the page has turned no switch. The list of themes stays inside the window.

**Phase:** 2
**Needs:** display-session, settings
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Dialogs" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** make it one's own.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program or copy holds the files, the disk is full or the program ends at any moment.

**Not here:** Sounds are §22, motion §23, reading the dialog aloud §25, larger text of Windows §26.

**Build order:**

1. Give the View the settings' effects: theme, timer, explicit save. Done when: each is read from the game in play.
2. Write `src/settings.c`: cards, switches and the button of the list, with their scene. Done when: the state passes.
3. The list of themes above the dialog, keys, interruptions and low windows. Done when: the matrix and the native walk pass.

- [x] Build with an SDK that has switches, menus and the content dialog. Shipped by §15 in `08224f9`. Done when: `python3 tools/sdk_ready.py --pinned settings` exits 0 and the build passes. Cheaper substitute: an unpinned copy.
- [x] Colour the window by the chosen theme in `view_paint` of `src/window.c`. Done when: a test paints the window for the three choices under a dark, a light and a contrast Windows and finds each time the colours of the theme that wins, title bar included, the window's theme mode set to the same choice, and the change of Windows followed only under "Use system setting". With the dialog open it goes from Light and from Dark into a contrast theme and back, once with another choice made in between, and finds the contrast colours during it, the list's check mark and the saved byte at the choice all the time, and the choice's colours after it. Cheaper substitute: the page without its title bar.
- [x] Leave the clock out in `view_counters` of `src/counters.c` while the timer is off. Done when: a test finds no clock element in Ready, Playing, paused, Cleared and Game over, the same seconds counted as in a twin, the time in the message of a win and in the statistics, the clock back at its place after turning it on, and no clock in the first frame of a program that was closed with the timer off. Cheaper substitute: a colour that hides it.
- [x] Show the five cards in `src/settings.c` as "Settings" of `design/layout.json` has them. Done when: the test checkpoint exits 0. Cheaper substitute: a menu of ticks.
- [x] Correct `MS_toggleKnob` in `src/colours.c` to white in light, with its row in `tests/test_appearance.py`. Done when: that test, which names the colours of the page, and the light frame of Settings pass. Cheaper substitute: a colour in the drawing code.
- [x] Draw switches on and off, at rest, hovered, pressed and with the focus. Done when: a test reads track, knob and ring from the pixels in light, dark and a contrast theme at 100, 150 and 300 percent, and on and off differ by the knob's place and not by colour alone. Cheaper substitute: the two states of the frame.
- [x] Turn the four switches as "Switches" above says. Done when: a test turns each both ways by click, tap, pen, Space and Enter and reads it from the game. A touch at each edge of the 44 by 44 around a switch turns it and one a pixel outside does not, a mouse turns it on the 40 by 20 alone, and the targets of two neighbours do not meet. A double click as Windows sends it, with its marked second press, turns it there and back with a save for each. A held key, a cancelled contact, a lost focus, a release elsewhere and a drag of the text turn nothing. Cheaper substitute: one device.
- [x] Open the list of themes above the dialog in `src/menus.c`. Done when: a test opens it by click, tap, pen, Enter, Space and Alt+Down, chooses each of the three by pointer and by arrows, finds the check mark at the choice, and finds the dialog open with the focus on the button after a choice, after Escape and after a press beside it, which turns nothing. It reads the list's pixels above the panel at the place of its elements, 4 below the button and whole inside the window at 100, 150 and 300 percent and at 360 by 182, where it stands higher (**Corrected 2026-12-22:** it said that the list scrolls there, but its 112 fit into the 174 of that window). Home, End, the arrows round both ends and the first letters of the entries move the focus in it, Tab leaves it on the list, and Left and Right leave list and dialog as they are and open no menu of the title row. Cheaper substitute: a button that goes through the three.
- [x] Open and close the dialog as "Opening and closing" above says. Done when: a test does it by pointer, touch, pen and keys from Ready, Playing, paused, Cleared and Game over, goes round by Tab and Shift+Tab, finds Close with the focus at the start and the encoded game of a twin but for the settings. While the dialog is open the keys F, H, P, Ctrl+Z, 1 and the arrows, a press on a square, on the title row and beside the dialog, and the release of a press that began before it change nothing of the View behind it: flag mode, hint, pause, focused square, hover and message. Close, Enter, Space and Escape each bring back the control and the square that had the focus, the clock counts the seconds of the dialog in a running game and none in a paused one. It finds dialog and list gone after minimising, a lock and a save notice, both kept after a change of Windows' theme, and after a change of scale or a lost focus the dialog kept and the list closed, as the menus of §15 are. Cheaper substitute: Close only.
- [x] Change what question marks do in a running game. Done when: a test marks a covered square through its whole circle with them on and off, turns them off with a question mark on the board and finds it there and a flag after the next mark, and Undo in practice brings each step back, also after a restart. Cheaper substitute: a new game.
- [x] Keep all five in `src/session.c`. Done when: a test finds each value in the file after each turn, one save for one turn and none for the same theme; after a restart, before any other input, all five controls of the reopened dialog, the colours of the page and the clock that is there or not say the same as the file, for each value of each setting; and when the save fails, also after "Play on" of an earlier failure, the notice, the value as it was turned, and the file right after the retry. Cheaper substitute: saving at the end.
- [x] Scroll the cards in a low window. Done when: a test at 360 by 182 brings the title, each line and the control of every card whole into view by wheel, finger, page keys and arrows, and each card that is at least 10 lower than the 69 of room whole by finger, finds the control with the focus whole in view after every Tab, and its card where it fits, a drag that starts on a switch turn nothing, the offset inside its limits after a change of size and scale, and compares the scrolled pixels with those of a tall window. At the widths 360 and 336 every word of every card has its ink inside the card and left of its control by at least the gap of 12, the lines are counted from the words' own widths, a card is as high as its lines and 8 above and below, or 56 where that is more, and 4 lie between two cards. Cheaper substitute: cutting it off. **Corrected 2026-12-22:** It asked for every card whole by each of the four, but 69 are left for the cards at 182, a card of two lines is 68 high and that of the theme up to 104, and an arrow goes by 16.
- [x] Replace the placeholder for Settings in `tests/menu_tests.c`. Done when: the entry opens the dialog by mouse, touch, pen and keys there, and Custom is checked as before. Cheaper substitute: dropping the entry from the test.
- [x] Walk the built program in `tests/test_window.py`. Done when: all five are changed by keys, read from the file, and, after the program was ended without a close and started again, seen again: the window has the chosen theme's colours and no clock before the first key, and the reopened dialog turns each back with one key press; a running game's board and history are the same bytes. Cheaper substitute: the fakes alone.
- [x] Register `src/settings.c`, a test program `settings-tests` in `CMakeLists.txt` and `tests/test_window.py`, and the state Settings in the frames that `test_square_frames` compares. Done when: the suite runs them and `tests/test_check_native.py` fails when a switch or a card is moved by a pixel. Cheaper substitute: a check by hand.
- [x] Commit: `window: settings`

**Test checkpoint:** `python3 -m unittest tests.test_window tests.test_check_native` passes with `settings-tests.exe`, `menu-tests.exe`, `reading-tests.exe` and the native walk of Settings, and `python3 tools/check_native.py "Settings" --below-title` exits 0 on frames and layouts of the built program in both themes, and fails when one element is moved by a pixel.

> **Verified:** 2026-12-22 | §20 | 167d0f26a8b7f02fc96427884ebf6d4ba90758c1
> **Review:** `docs/reviews/d01-t01-s20.json`

## 21. The game that waits

> **Started:** 2026-12-19T10:30:25Z

**Pause persistence from §16:** Save the frozen elapsed milliseconds on pause even without a new board move. Reopen paused with the exact time. Exercise process termination, interrupted replacement, disk full and retry while preserving the last valid save.

**Result restoration from §14:** Preserve whether a win set a new best in the saved game and reconstruct its result on reload. Round-trip first, improved, tied and slower wins and check the exact wording, without double-counting a game.

Close the window in the middle of a game and find it there again.

**Corrected 2026-12-19:** Connect `src/main.c` through `src/session.c` to §6 file_load and file_save_recovering in `src/store_file.c`. Publish a loaded Game only after validation. Rebuild the view, title controls, counters and dimensions. Preserve unknown extensions and store the new-best classification for standard wins. Legacy wins without classification report the saved best without claiming a record. No scoring on reload. Request 1797676192519726-7d40e4 asks the SDK for normal placement and monitor recovery. Require that delivery for the placement items.

Save synchronously after successful game revisions (including a timer-driven long press), pause, resume and normal close. Last successful close wins as in §6. Preserve live moves on write failure, block accidental close and provide explicit retry or abandonment. Loading errors block edits and offer retry or close. Keep unsupported bytes intact. A quarantine warning belongs only to the caller receiving the archive result, including when the following write fails. No warning for an absent file.

Reuse the SDK per-user transaction lock and absolute fixed target, held across inspection, quarantine, atomic replacement and readback. The SDK-owned unique part is the durable in-progress record. Only its creator may remove it after failure. Leave abandoned parts untouched after termination. Reinspect the current regular file under the lock on retry. Never replace unsupported versions or special objects. Exercise crashes, disk full, concurrent copies and file failures with isolated Windows profiles, including an actual game kill and relaunch, through `tests/test_window.py`, `tests/test_store.py` and a session test target. Use the SDK private desktop. Never touch the operator's game.

**Plan review:** Isolate every real game launch before enabling persistence. Exercise forced termination while running and paused, restoring the exact board, flags, clock, counters, hidden grid and Resume focus, then advancing time and saving another move. Test initial defaults and byte-identical quarantine, unknown extensions at capacity, restored losses and wins for both shapes, Custom and practice, Undo and New game. Register and run session-tests through tests/test_window.py. Run both Windows proof and the WSL build with the SDK fault and native comparison tests.

On any failed save, protect F2, New game, Play again and repeated close. Offer keyboard and pointer retry, continued unsaved play with a status, and a cancellable close confirmation. Isolate game input and restore focus. A failed read after replacement leaves the result uncertain, so retry under the guard and never promise to undo the replacement. Test relaunch and a second writer installing a protected format. Exercise placement saves on a move without a game action, actual normal bounds on restart, maximised state, mixed DPI and removal of a monitor.

**Phase:** 2
**Needs:** display-session, placement
**Requested-by:** impossible/apps 1797695319671848-6a548c

SDK ced4706 adopted in 5a1b11e. Use im_window_get_placement, im_window_set_placement and IM_WINDOW_MOVED from D07 T01 §37 for normal bounds, maximisation and monitor recovery.

**Surface:** yes
**Fidelity:** `design/SPEC.md` "Layout" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** go on where one stopped.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** the file can be missing, cut short, damaged, read-only or written by a newer version; two copies of the program can run; the program can be killed during a write. Windows 11 x64 with a WSL build and Windows Python observer, disk full, special objects, stale parts, unavailable user profile, interrupted replacement and monitor changes.

**Build order:**

1. Keep the game. Done when: the Playing state comes back.
2. Break the file. Done when: the program starts.

- [x] Keep board, marks, clock, level, shape and place of the window after each move in `src/store_file.c`. Done when: a killed program comes back with the last move. Cheaper substitute: on closing only.
- [x] Show one damage warning on FILE_ARCHIVED from §6 or the archive flag from file_save_recovering, even if the subsequent save fails. Start clean without warning on FILE_MISSING. Done when: two copies racing to recover show one warning between them and relaunch shows none. Cheaper substitute: warn on every empty start.
- [x] Acknowledge a move as saved only on FILE_SAVED. Done when: failed quarantine, busy, memory, read and write errors offer retry without losing the last good file or unsaved moves, and unsupported saves stay protected. Cheaper substitute: ignore errors.
- [x] Come back paused when a game was running. Done when: the clock does not run before the player does. Cheaper substitute: running at once.
- [x] Start a new player at Easy and Ready. Done when: no demo board and no demo time is ever there. Cheaper substitute: the fixture.
- [x] Bring the window back inside a screen that is still there. Done when: a removed monitor never hides it. Cheaper substitute: the old place.
- [x] Commit: `window: the game that waits`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

> **Verified:** 2026-12-20 | §21 | 5ae120fd179722c217b99963b9ce3796e4125690
> **Review:** `docs/reviews/d01-t01-s21.json`

## 22. Sounds

> **Started:** 2026-12-23T09:43Z
> **Duration:** 2 h 12 min

**Corrected 2026-12-23:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-23T09:43:11Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s22-chain1.md`.

Short, quiet and our own. Off until they are wanted.

**Corrected 2026-12-23 before the plan review:** the SDK plays through `im_sound_out_open`, `im_sound_out_play` and `im_sound_out_close` (`docs/guide/sound.md` there). Opening waits for the device and closing for a running fill function, so neither may stand in the way of the window.

**Who plays what:** a move that changes the board makes at most one sound, chosen from the state after it: win, loss, otherwise open when a square was opened and flag when a mark was set, changed or taken away. A hint that is followed sounds like the move that it makes. Undo, a new game, a pause, a question, a refused move and a game read from its file make none. One function, `moved` in `src/play.c`, is called with the state before and after by `act` and by `hint_act` in `src/practice_view.c`, and calls `View.sound`, a function pointer like `View.clock_ns`. It is NULL in the capture and in every test that does not listen, and it is called only when `settings.sounds` is on.

**Who opens the device:** a thread of `src/sounds.c`, started with the first sound and not before, so a player without sounds has no thread and no device. It holds one request: a newer one takes the place of one that has not begun, and cuts one that plays. It opens the player, plays, and closes it after 10 seconds without a request. When opening fails the request is dropped, and the next one tries again. The window only sets the request and wakes the thread. When the window has closed, `sounds_end` tells the thread to stop and waits for it, so a sound that plays at the close is cut and nothing outlives the program.

**The sounds:** 24,000 samples a second, one channel, 16 bits, as arrays in `src/sound_data.c`, computed with whole numbers alone by `tools/make_sounds.py`, so that every Python gives the same bytes. Open: a short soft tap, 60 ms. Flag: two taps, 90 ms. Win: three rising notes, 400 ms. Loss: one low falling note, 350 ms. None is louder than -12 dB of full scale at its peak (8,231) and each begins and ends at zero, so that nothing clicks. How they sound to a person is the operator's to say in §28; another sound is a changed number in the script.

**Size and tier:** the program goes from tier 1 to tier 3 of the SDK, the first that has sound. It still has no function for a network. `docs/guide/files.md` and its check in `tests/test_guide.py` name the tier and change with it.

**Corrected 2026-12-23 after the plan review.** The plan was made anew (`replan`) when the section began, because its threat model grew by the SDK's own playback thread and by a device that never answers.

- **One recording of all four, and no shared state.** The four sounds stand behind each other in one array, with silence between, and the fill function is a function of its frame number alone: it finds the sound that holds the frame, copies constant samples and returns fewer at that sound's end. The playback thread of the SDK so shares nothing with the other two threads, and a fill that is under way when another sound is asked for reads nothing that changes. A sound is played by `im_sound_out_seek` to its first frame and `im_sound_out_play`, never from an older place.
- **A device that never answers.** `sounds_end` waits for the thread at most 1 second (`im_cond_wait_ms`). When it is still within an open or a close, the program ends without it: the thread and the samples are static, nothing is freed under it, and the end of the process ends the thread. A test has an open that never returns: `sounds_end` is back within 1.5 seconds and a program that does the same ends with exit code 0.
- **Turned off is off.** `sounds_play(NO_SOUND)` takes back the request, also one whose device is opening just then, and cuts what plays. The thread looks at the request again after each open. A test turns sounds off before, during and after an open, hears nothing, turns them on again and hears the next move alone.
- **What the SDK answers:** a device that goes while a sound plays is the SDK's to replace. In `IM_SOUND_OUT_LOST` the player is closed and the sound dropped, and the next request opens anew. A close that fails keeps its player, which is closed again before anything is opened, so there are never two. The replaceable player gives each of these.
- **The right sound for each event:** `tests/test_sounds.py` cuts the recording by the table of first frames and lengths in `src/sound_data.c` and asserts for each: its length, how many taps or notes it has (rises of its loudness), and the direction of its pitch (crossings of zero in each note): open one tap, flag two, win three notes that rise, loss one that falls. `tests/sounds_tests.c` holds each value of the enumeration to its place in the table. Four equal taps fail.
- **The times with sounds on:** `tools/measure_input.py --sounds` writes the setting into its game file, reads it back from the file that the program saves, and has to find the program's session in Windows' mixer before it believes its own times.
- **The real program:** a test asks Windows' mixer for the session of the process of `Minesweeper.exe` and its own peak (`IAudioSessionManager2`, `IAudioSessionControl2`, `IAudioMeterInformation`), never the peak of the device. Two copies run at once, one with sounds and one without: only the first has a peak above zero after a move, and before its first move it has no session either.
- **The guide:** `docs/guide/files.md` says that the program has no function for a network and names no tier. The tier stands in `tests/test_guide.py` alone. The sentence stays if the imports of tier 3 have none, which the test reads from the SDK's list.

**Corrected 2026-12-23 after the second plan review.**

- **From the switch to the player.** When the card Sounds is turned off, `src/settings.c` calls `View.sound(NO_SOUND)`, which is no sound but the cancellation; it is the one call that is made with the setting off. `tests/settings_tests.c` presses the card itself and reads that call apart from the sounds of moves; `tests/sounds_tests.c` proves what it does to a request, to an open that runs and to a sound that plays.
- **What the device is given.** `tests/sounds_tests.c` asks the program's own fill function for the samples, from the frame that the player went to and in steps of 480 as the SDK does, and compares them with the recording: all four whole, with a short last step and nothing behind it, and each again when the next cuts it.
- **The first request** starts the thread. It is timed too, against a device that never answers and after a thread that Windows refused, and is back within 100 ms.
- **Two ways to end.** Normally `sounds_end` closes the player and joins the thread. When the thread has not come back from an open or a close after 1 second, the program ends without it. Both are tested with a call that never returns, the close in a process of its own (`sounds-tests stuck`), and each process ends with exit code 0.
- **The times with sounds on are a test of the suite.** `test_input_is_seen_at_once` in `tests/test_window.py` runs `tools/measure_input.py --sounds`, so the limit holds with sounds from now on. It needs a display at 150 percent and a sound device, so it runs on such a computer and `NOT_THERE` names it for GitHub, as before.
- **The files of the tests.** The program itself reads and writes no file for its sounds. The two tests that turn them on write a game into a new temporary folder that stands in for the profile, one for each copy; a copy that shows no window, keeps another setting or is unknown to the mixer makes the measurement fail, and the player's own folder is never opened.
- §28 has an item for listening to the four sounds.

**Phase:** 2
**Needs:** display-session, sound
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Motion and sound" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** hear a move without being disturbed.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; Python 3.14 for the script; three threads of one program, the window's, that of the sounds and the one on which the SDK's player asks for samples, and as many copies of the program as a player starts, each with its own; no sound device, one that is taken out while it plays, one that another program holds, one that opens slowly or never answers again, and an allocation or a thread that Windows refuses; moves faster than a sound is long; a close, a loss of power or a setting turned off while a sound plays; the only input is the player's own moves, and no file is read or written.

**Build order:**

1. Write `tools/make_sounds.py` and `src/sound_data.c`. Done when: the script proves its own output.
2. Write `src/sounds.c` against a player that a test can replace. Done when: each state of the thread is tested.
3. Call it from the moves. Done when: each move has its one sound.

- [x] Build with an SDK that has sound playback, by moving `sdk.json` to a green commit in a commit of its own when the pinned one lacks it. Done when: `python3 tools/sdk_ready.py --pinned sound` exits 0 and the build passes. Cheaper substitute: an unpinned copy.
- [x] Make the sounds in `src/sound_data.c` with `tools/make_sounds.py` as "The sounds" says. Done when: `tools/make_sounds.py --check` exits 0, two runs with the Python of Windows and of WSL give the same bytes, and `tests/test_sounds.py` fails for a sound that is longer than 400 ms, one whose peak is over 8,231, one that does not begin and end at zero, one that is silent and one that was changed by hand. Cheaper substitute: recordings.
- [x] Play them in `src/sounds.c` as "Who opens the device" says. Done when: `tests/sounds_tests.c`, with a player and a clock of its own, proves that nothing is started without a request, that two requests before the thread wakes play the last alone, that a request during a sound cuts it, that the device is closed after 10 seconds and opened again by the next request, that a device that fails to open, is lost or refuses its thread or memory drops the sound and nothing else and that the next is tried, and that `sounds_end` returns in each of these states with the player closed and the thread gone, or after 1 second without them when the device never answers. Cheaper substitute: the SDK's call within the move.
- [x] Never hold up the window. Done when: with a player whose open takes 2 seconds, `sounds_play` returns in under 20 ms in each of 100 calls after the first and in under 1 ms in at least 90 of them, since a busy computer can take the processor away for longer and `sounds_end` within the open that is running, and `tools/measure_input.py` holds its limits with sounds on. Cheaper substitute: waiting for the sound.
- [x] Give each move its sound through `moved` as "Who plays what" says. Done when: `tests/play_tests.c` and `tests/hint_tests.c` read the sounds of an opening of one square and of more than 200, a flag, a question mark and its removal, opening around a number, a win, a loss, a followed hint, and none for Undo, New game, Pause, a refused move and a game that was read, each from the calls of `View.sound`. Cheaper substitute: a sound for each square.
- [x] Follow the setting, off for a new player. Done when: `tests/settings_tests.c` reads no call until Sounds is on, one for the next move after that, and none after it is off again; a sound that plays when it is turned off ends. Cheaper substitute: on at first.
- [x] Hear it from the real program. Done when: `tests/test_sounds.py` finds with the SDK's look at Windows' mixer, or with a recording of what the device plays, that `Minesweeper.exe` with Sounds on sounds after a move and is silent with Sounds off, on a computer with a device; without one it is skipped with that reason and named so in `NOT_THERE` of `tools/ci_tests.py`. Cheaper substitute: the fake player.
- [x] Say in `docs/guide/settings.md` which sounds there are, in place of "not there yet", and hold the sentence on networks in `docs/guide/files.md` to tier 3 in `tests/test_guide.py`. Done when: `python3 -m unittest tests.test_guide` passes with that text and fails when tier 3 gets a function for a network. Cheaper substitute: the old sentence.
- [x] Commit: `window: sounds`

**Test checkpoint:** `tier` in `app.json` is 3, `python3 tools/make_sounds.py --check`, `python3 -m unittest tests.test_sounds tests.test_guide tests.test_window.Window.test_input_is_seen_at_once` and the programs `sounds-tests`, `sounds-tests stuck`, `play-tests`, `hint-tests` and `settings-tests` exit 0; each new check fails when the line that it holds is taken out; the build of the commit is green at GitHub (§33).

> **Verified:** 2026-12-23 | §22 | c4048575e1220165a42c6b18760e0ffe6c268b00
> **Review:** `docs/reviews/d01-t01-s22.json`

## 23. Motion

> **Started:** 2026-12-22T13:05Z

**Integration:** The board changes at once and only its picture follows, so rules, clock, save, result message and a later screen reader never wait for a motion.

The wave of opening squares, and nothing that makes one wait.

**Corrected 2026-12-22:** The section left open what a fade shows, where a wave begins, how fast it goes, which input ends it, and what happens on a pause, a new board, a resize or a change of theme. "Any input" in the contract is a key, a button, a finger or the wheel going down. A pointer that only moves, and the release of a press, end nothing, or the hand that opened a square would end each wave.

**What moves:** After a move that opens squares, whether by a press, a key, a number with its flags set or a hint in practice, each square that changed fades from its picture before to its picture after. A square's turn comes by the distance from its middle to the middle of the nearest origin: 18 ms for the width of a square, and where the farthest square would so come later than 150 ms, all distances are shortened alike and it comes at 150. A fade is even and lasts 100 ms, so the last ends within 250 ms after the board changed. A move that ends the game has one motion for all that changed, squares, mines, wrong flags and the flags of a win: the farthest changed square comes at 400 ms whatever its distance, the others in proportion, and a fade lasts 200 ms, so it takes 600 ms, or 200 where only an origin changed. Before its turn a square looks as it did before the move, and after its fade as it does without motion.

**Where it starts:** At the square that was played: the covered one, or the number whose flags were set, though that does not change. A hint starts at each of its targets at once. A loss starts at the mine that was hit, `hit` of the board, whatever was played. A win starts where its last move does.

**What does not move:** A mark set by the player, Undo, a new board, a start of the program, a pause and its end, menus and dialogs. Message, counters and the size of the window change at once.

**Owed to others:** The board that a crowded custom game offers is opened by §17, whose item on the offer begins the wave through the same call as `act`.

**What ends it:** A press of a key, a button or a finger and the wheel, before they act; a pause, a minimised window, a locked session, a new board and Undo; Animations turned off, or Windows' own turned off. The next frame then is the last one. Resize, scale, theme, contrast, a lost focus, the pointer and the focus ring change the picture in the middle of a wave, which goes on in the new size and colours from where it was.

**Frames:** `view_paint` asks for the earliest of all that is due: the next frame of a motion, 16 ms after this one, the second of the clock, a long press, a resize, a menu. A motion that ended asks for none, and the others keep theirs.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Motion and sound" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see what a move did.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK, built on Windows and WSL; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order and between any two frames; frames that come late, twice or not at all, and a clock that stands or jumps ahead; theme, contrast, scale, size, focus and Windows' animation setting change at any moment. Nothing is written or read from outside by this section.

**Build order:**

1. Write `src/motion.c`: what each square looked like, when its turn comes, and how far its fade is at a time. Done when: a wave runs outward.
2. Draw it in `src/board_view.c`. Done when: the last frame is the one without motion.
3. End it by input, pause and the two settings. Done when: no frame lies between two states with either off.

- [x] Open squares in a wave in `src/motion.c`, begun by `act` in `src/play.c` and by `hint_act` in `src/practice_view.c`, which keeps the targets before they are cleared. Done when: a test opens one, some and most squares of Easy and Hard with both shapes by press, key, number and hint with one and with several targets, and finds the turn of each changed square within 1 ms of the one that the test works out by itself from the middles, shortened distances included, and no turn for a square that did not change. Cheaper substitute: all at once.
- [x] Draw a square between two states in `src/board_view.c`. Done when: a test reads the pixels in light, dark and a contrast theme at 100, 150 and 300 percent on both shapes at 0, 25, 50, 75 and 100 ms of a fade: at 0 a square equals the frame before the move, in between its middle is that share of the way from the old to the new colour within 3 of 255, and from the end every pixel of the window equals the frame of a twin without motion, also with the focus ring on it. Cheaper substitute: comparing the last frame only.
- [x] Show the end of a game as one wave. Done when: a test loses by a mine, by a wrong number beside its mine and by a hint's board, and wins by an opening, finds the turns worked out from the origin of "Where it starts" for exactly the squares that changed, a mine, a wrong flag and a flag of a win half faded at 100 ms after their turns, the last fade ended at 600 and not at 590, and message, counters and window size of the first frame equal to those of the last. Cheaper substitute: a pause before the message.
- [x] Repaint only what moves. Done when: a test finds that a frame which differs from the one before only by the time of a motion paints no square but those that fade and, with hexagons, those that share lines with one; that a hovered or focused square beside them is still redrawn when it changes, and all after a change of scale; and the time of a frame on Hard at 100 and 300 percent is measured with and without motion and written in the commit. Cheaper substitute: the whole board each time.
- [x] Never hold back input. Done when: a test plays the next move at each 25 ms of a wave by mouse, touch, pen and key and finds the game equal to that of a twin that had no motion, the first wave ended in the next frame and the second begun; the wheel and a key without a meaning end it too; a pointer that moves and the release of the press that opened do not. Cheaper substitute: waiting.
- [x] End it with the board that it belongs to. Done when: a test pauses, minimises, locks, starts a new board, changes the size of the board and takes the move back at each 50 ms of a wave and finds the next frame equal to that of a twin without motion. Cheaper substitute: letting it run on.
- [x] Let the picture change in the middle. Done when: a test resizes, changes scale, goes to light, dark and a contrast theme, loses the focus, moves the focus ring's square and the pointer in the middle of a wave, and finds the same turns and the same share of each fade as before the change, in the new geometry and colours, and the frame of a twin at the end. Cheaper substitute: ending the motion.
- [x] Follow the setting and Windows' own in `view_paint` of `src/window.c`. Done when: a test with each off, and with each turned off in the middle, finds no frame between two states, and with both on a frame asked for 16 ms ahead until the end; and a clock, a long press, a menu's edge and a resize that are due keep their time with a motion, without one and after one was ended. Cheaper substitute: the setting only.
- [x] Keep time by the clock. Done when: a test finds two frames at one time equal, no step while the clock stands, the right share of each fade after frames that were left out and after frames of 100 ms, and the last frame with no motion left after a jump by a minute. Cheaper substitute: counting frames.
- [x] Register `src/motion.c` and a test program `motion-tests` in `CMakeLists.txt` and `tests/test_window.py`, and see a wave in a real window. Done when: the suite runs the program's parts; `tests/window_tests.c`, with the frames and the clock of Windows, loses a game with Animations on and finds at least two different frames between the first and the last, then with Animations off finds the last at once, both the same at rest; and the native walk finds the same board at rest with the setting on and off. Cheaper substitute: the fakes alone.
- [x] Commit: `window: motion`

**Test checkpoint:** `python3 -m unittest tests.test_window` passes with `motion-tests.exe` and the native walk, `python3 tools/check_native.py --below-title "Playing" "Lost" "Cleared" "Hexagon tiles"` exits 0, and each part of `motion-tests` fails on a planted fault of what it checks.

> **Verified:** 2026-12-22 | §23 | 3eefee968d044c8ea3867ae265a889dae5bfe42c
> **Review:** `docs/reviews/d01-t01-s23.json`

## 24. Large boards, zoom and maximise
> **Started:** 2026-12-27T03:10:45Z

A board of 40 by 24 on a small screen, and a small one on a large screen.

**Corrected 2026-12-27:** Grounded against `design/SPEC.md` ("Layout", "Board", "Keyboard, touch and screen reader", "Scale and contrast", "Acceptance"), `design/minesweeper.html`, `src/`, `tests/`, `tools/measure_input.py`, and pinned SDK `19799f7e3b5b7291ae853065a62ea49f5c7e3485` (previously this section held one-sentence summaries and did not specify the tile-size formula, screen room margins, `im_scroll_pane` embedding, `BoardCache`/`damage.c` keying, `hex_hit_scaled` overflow cap, `paint_within` ctx safety, live `test_window.py` and `measure_input.py` updates, or doc test wiring).

- **SDK pin:** `sdk.json` is already pinned at `19799f7e3b5b7291ae853065a62ea49f5c7e3485`, which ships `ui/scroll_pane.h` (`im_scroll_pane`), `ui/controls/scroll_view.h` (`im_scroll_view`), `ui/controls/scroll_bar.h` (`im_scroll_bar`), `ui/scroller.h` (`im_scroller`), and `ui/gesture.h` (`im_gesture_recognizer`), and `python3 tools/sdk_ready.py --pinned scroll` already exits 0 (`ready`).
- **Tile-size and board-measure rule (`src/zoom.h`, `src/zoom.c`):** Pure integer/fixed-point `zoom_board_size(shape, cols, rows, side, &w, &h)` and `zoom_tile_size(shape, cols, rows, room_w, room_h, maximized)` obeying `design/SPEC.md` "Layout" and "Board": square `cols*(side+3)+9` by `rows*(side+3)+9` (`GAP=3`, `PAD=6`), hexagon `cols*(side+2)+(side+2)/2+16` by `16+2*rows+side*(866*rows+300)/1000` (`HEX_PAD=8`); `floor = cols >= 16 ? 24 : 28`, `ceil = maximized ? 52 : 36`, choosing the largest integer `side` in `[floor, ceil]` fitting `(room_w, room_h)`, or `floor` when smaller (with unconstrained/headless room `<= 0` keeping `36` so all 28 design frames and existing headless tests stay unchanged).
- **Screen fitting (`zoom_screen_room` in `src/zoom.c`, `fit` in `src/window.c`, `load` in `src/session.c`):** For live windows (`window->state != NULL`) or test-injected screen bounds (`v->screen_width`, `v->screen_height`), resolve the window's monitor via `im_window_get_placement` and `im_window_monitor`, convert to DIPs at current DPI, subtract frame/taskbar/caption margins (`mon_w - 16`, `mon_h - 48 - caption_h - 8`, floored at `360 x 182`), fit `tile_size` to that room, clamp requested client size to usable monitor room, and call `im_window_set_client_size` once (setting `FIT_ON_RESTORE` on refusal or while maximised/minimised, preserving existing `menu-tests` `asked` counts and save-file placement persistence).
- **Board viewport, scrolling and maximised centring (`src/zoom.c`, `src/window.h`, `src/window.c`, `src/board_view.h`, `src/board_view.c`, `src/damage.c`):** Embed `im_scroll_pane board_pane` in `View` (synced with `im_appearance` for `palette`, `reduced_animation`, and `always_show_scroll_bars` without resetting animations on unchanged style, and using an idle-safe `zoom_next_delay` that sleeps until `hide_ms + IM_SCROLL_VIEW_HIDE_MS` rather than polling every 16 ms). Lay out `wrap_box` inside `(14, BOARD_TOP, v->width - 14, BOARD_TOP + avail_h)` where `avail_h = max(40, client_height - 142)`, horizontally centred and (when `v->maximized` from `im_window_get_placement`) vertically centred in `avail_h` with footer pinned at bottom (`client_height + 32 - 40`) and messages below the board without moving the board when room allows; keep `v->scroll == 0` when no message overflows so nav, counters and footer stay fixed while the board scrolls inside `wrap_box` (preserving existing message-scroll behavior when a message overflows a short window). Clip overflowing board content to `wrap_box` (radius 8) via `im_layer_ctx` (failing the frame cleanly on clip/layer allocation refusal), draw scroll bars via `draw_board_bar` (transparent tracks over the continuous L-shaped `MS_base` board gutter with SDK `im_scroll_bar_thumb_ink`, `im_scroll_bar_part_rect`, `im_scroll_bar_line_rect`, `im_brush_over`, and Impossible Symbols `IM_ICON_CARET_*_SOLID_8`, keeping `im_scroll_bar_draw` verbatim in High Contrast, per binding Claude Opus visual checks Rounds 2 and 5) while `im_scroll_pane` owns scroll state, layout, input, hit testing, animations, and UIA peers, extend `BoardCache` capacity/keying and `Picture` in `src/damage.c` for `tile_size`, `zoom`, content origin and scroll bar state (falling back to full frame only when a dirty rect intersects a visible scroll bar or pane state changes so `damage-tests` partial redraw and 50 ms input latency hold), and preserve `paint_within` safety by re-pointing `copy->board_pane.bars[i].ctx`.
- **Zooming and input (`src/zoom.c`, `src/window.c`, `src/play.c`, `src/board_view.c`):** Support `Ctrl`+`Plus` (`VK_OEM_PLUS` with Ctrl or Ctrl+Shift, `VK_ADD`), `Ctrl`+`Minus` (`VK_OEM_MINUS`, `VK_SUBTRACT`), `Ctrl`+`0` (`'0'`, `VK_NUMPAD0`), `Ctrl`+wheel, and two-finger touch pinch (`im_gesture_recognizer` inside `im_scroll_pane`, allowing a second touch contact on the board instead of dropping `pointer_id != v->pointer_id`), with effective tile size clamped to `18..108` DIPs (always strictly containing `1.0x` for `24..52` DIP base tiles) and suppressed while paused or under a menu/dialog/notice. Keep the square under the pointer (wheel), pinch midpoint (pinch), or focused square/pointer/viewport centre (keys) stationary across zoom steps (including the first step out of a centred board). Render tiles and glyphs natively at zoomed DIP sizes, keep `tile_hit` viewport-clipped and exact at all zooms/DPIs (`hex_hit_scaled` divides unzoomed delta by `zoom` so `scale` never exceeds `393216` even at 300% DPI + max zoom). Support wheel panning (plus `Shift`+vertical wheel for horizontal pan), touch drag/fling (cancelling pending tile tap/470 ms long-press on drag/pinch while preserving single-finger tap and 470 ms long-press), scroll bar dragging/clicking, and `im_scroll_view_bring_into_view` whenever keyboard focus moves or enters `GRID` (clearing scroll bars). Reset scroll on new game and reset zoom when board dimensions/shape change.
- **Docs, live harness and gates:** Update `docs/guide/keys.md`, `docs/guide/accessibility.md`, `tests/test_guide.py` (`KEY_SOURCES` adding `"zoom"`, `NAMES` adding zoom virtual keys, `KEYS` using `Ctrl+Plus`, `Ctrl+Minus`, `Ctrl+0`, `POINTER`, `ACCESS`, removing `"keys"` from `NOT_YET` and replacing line 465 with positive and negative assertions), add `zoom-tests` in `CMakeLists.txt` and `tests/test_window.py`, update `tests/test_window.py` (`choices` for shrunk Hard and maximised 52 px centred boards), update `tools/measure_input.py` (`places()` and `looks_of()`) and `tests/test_measure_input.py` for shrunk tile sizes, verify all 28 design frames via `python3 tools/check_native.py`, and pass Claude Opus visual check (`docs/design-check-prompt.md`) on light and dark PNGs of maximised Easy, large 40x24 scrolled on 1280x720, zoomed board with scroll bars, and shrunk Hard at 150% on 1920x1080.

**Corrected 2026-12-27 after plan review:** Folds all 10 findings from `docs/reviews/01-minesweeper/D01-T01-s24.md` (`f655b813d057`, `PLAN: gaps`, threat model adequate).

- (1) Work-area-aware placement in `fit()` via pinned SDK `im_window_set_placement` (clamping all four edges inside the surviving monitor's true `rcWork` on any taskbar edge/thickness, secondary monitor, or after monitor removal), reading back actual `(window->width, window->height)`, computing `tile_size`, tightening via `im_window_set_client_size` when shrunk smaller than clamped size, verifying bounds via `im_window_get_placement`, and recovering via `FIT_ON_RESTORE` on refusal or reduced size.
- (2) Exclusive gesture ownership and immediate cancellation of pending tile press, chord preview, 470 ms long-press timer, capture, and scroller inertia on any zoom, scroll, pinch, resize, DPI change, focus loss, pause, menu/dialog/notice open, or cancel event.
- (3) One unified affine zoom transform shared by measurement, painting, clipping, damage, and hit testing: unzoomed base layout at integer `base_side` (`24..52`) uniformly scaled by `zoom` (`18..108` DIPs) from `zoom_content_origin`, with `tile_hit` dividing `(cx - first.left, cy - first.top)` by `zoom` so `hex_hit_scaled` keeps `scale <= 393216` at 300% DPI plus max zoom and matches the exact painted hexagon polygon and scaled gaps across fractional zooms, odd pitches, alternating rows, edges, and gaps.
- (4) Work-area-bounded message growth in `resize()` via `im_window_set_placement` when `delta > 0`, recording actual `v->growth` and `v->ungrown_top`, keeping `tile_size` stationary when messages open, keeping message buttons reachable via `v->scroll`, restoring exact height and pre-message `top` on dismissal, and handling refusal, manual resize, and maximise during messages.
- (5) Complete visibility rules: call `zoom_reveal_tile` on keyboard navigation, Tab into `GRID`, overlay/focus return to `GRID`, keyboard zoom, and immediately before `Space`/`Enter`/`F` activation on `GRID`; on practice hints, `HINT_LOOK` scrolls clues into view, `WHY` scrolls targets into view, and pressing `H` again while a hint is open cycles off-screen highlighted tiles into view, clearing permanently visible scroll bars on both shapes.
- (6) Explicit precedence between centring (wins on axes where `zoomed_extent <= viewport`) and anchoring (wins on overflowing axes, clamped to `[0, max_offset]`, including the first zoom step out of a centred board), exact zoom increments (`5/4`, `4/5`, snap to `IM_ONE` within 3%, `10%` per wheel notch), immediate 1-key `Ctrl+0` fitted recovery, and tests verifying actual tile size changes and anchor coordinates in both directions.
- (7) Transient zoom and scroll reset on restart plus full placement restart/restore/monitor-change/refused-resize/save-failure read-back tests verifying saved normal bounds, DPI, `maximized`, and `unfitted` clearing.
- (8) Strengthened acceptance checks in `tests/zoom_tests.c` and `tests/test_window.py` (removing the `if y >= height: continue` skip at `tests/test_window.py:359`, independent expected sizes and origins, mandatory first and last tile pointer and key opens without skips, observable forward and reverse movement for every input route, unchanged nav/counters/footer, clipping, refusal recovery, both shapes, practice minimum `400`, manual resize, and live DPI changes).
- (9) Remove `"keys"` from `NOT_YET` in `tests/test_guide.py` and replace line 465 (`self.holds("keys", NOT_YET["keys"])`) with positive coverage of the new zoom docs and negative assertions rejecting `"The board cannot be zoomed yet."` in both `docs/guide/keys.md` and `docs/guide/accessibility.md`.
- (10) Beat Minesweeper Online navigation: 1-key `Ctrl+0` fitted view, preserving active tile location across resize/DPI/maximise, and 1-key off-screen hint clue/target navigation verified by action counts.

**Phase:** 2
**Needs:** display-session, scroll
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Layout" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see the whole board, or all of a part.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Verify `sdk.json` and add `src/zoom.h` and `src/zoom.c` (`zoom_board_size`, `zoom_tile_size`, `zoom_screen_room`). Done when: `tools/sdk_ready.py --pinned scroll` exits 0 and the 30-case board/screen table in `tests/zoom_tests.c` passes.
2. Integrate `im_scroll_pane`, variable/zoomed tile rendering, `BoardCache`/`damage.c` keying, `paint_within` ctx fix, and `hex_hit_scaled` DPI/zoom cap across `src/window.h`, `src/window.c`, `src/board_view.h`, `src/board_view.c`, `src/damage.c`, and `src/session.c`. Done when: `zoom-tests`, `damage-tests`, `board-view-tests`, and `hex-view-tests` pass including OOM clip/cache refusal cases.
3. Wire zoom (`Ctrl+Plus`, `Ctrl+Minus`, `Ctrl+0`, `Ctrl`+wheel, two-finger touch pinch), panning, `Shift`+wheel, touch drag/fling, focus `bring_into_view`, screen fitting, and maximised 52 px centring in `src/zoom.c`, `src/window.c`, and `src/play.c`. Done when: `zoom-tests` and `play-tests` pass with anchor stability, modal/pause suppression, Hard 150% 1920x1080 reachability, and maximised Easy 52 px centring.
4. Update `tests/test_window.py`, `tools/measure_input.py`, `tests/test_measure_input.py`, `docs/guide/keys.md`, `docs/guide/accessibility.md`, and `tests/test_guide.py`, then run `tools/check_native.py` and the Opus design check. Done when: `test_guide`, `test_measure_input`, `check_native.py` (28 frames), Opus `DESIGN: clean`, and `bosun run -- python3 ../SDK/tools/prove.py .` exit 0.

- [x] Build with an SDK that has the scroll view by verifying `sdk.json` at `19799f7e3b5b7291ae853065a62ea49f5c7e3485` (moving `sdk.json` only if a green pin lacks it). Done when: `python3 tools/sdk_ready.py --pinned scroll` exits 0 and `python3 ../SDK/tools/app_build.py . --no-test` succeeds. Cheaper substitute: an unpinned SDK copy. Source: `tools/sdk_needs.json`, `sdk.json`.
- [x] Implement `zoom_board_size`, `zoom_tile_size`, and `zoom_screen_room` in `src/zoom.h` and `src/zoom.c` using integer/fixed-point math (`floor = cols >= 16 ? 24 : 28`, `ceil = maximized ? 52 : 36`, unconstrained headless room `<= 0` keeping `36`). Done when: `zoom-tests` passes a table of at least 30 boards, screens, DPIs, shapes, and normal/maximised states in `tests/zoom_tests.c`. Cheaper substitute: one hard-coded tile size. Source: `design/SPEC.md` "Layout" and "Board".
- [x] Update `src/board_view.h`, `src/board_view.c`, `src/damage.c`, and `paint_within` in `src/window.c` for variable tile sizes `24..52`, zoomed sizes `18..108`, viewport-clipped `tile_hit`, `hex_hit_scaled` delta scaling at 300% DPI + max zoom, `BoardCache`/`Picture` keying, and re-pointed `copy->board_pane.bars[i].ctx`. Done when: `zoom-tests`, `damage-tests`, `board-view-tests`, and `hex-view-tests` pass including OOM clip/layer and cache allocation refusal and fallback checks. Cheaper substitute: unclipped tiles, stale cache, or clamping at 100% DPI. Source: `design/SPEC.md` "Scale and contrast", `src/board_view.c`, `src/damage.c`.
- [x] Wire `Ctrl+Plus` (`VK_OEM_PLUS`, `VK_ADD`), `Ctrl+Minus` (`VK_OEM_MINUS`, `VK_SUBTRACT`), `Ctrl+0` (`'0'`, `VK_NUMPAD0`), `Ctrl`+wheel, and two-finger touch pinch (allowing a second touch contact on the board) in `src/zoom.c`, `src/window.c`, and `src/play.c` with `18..108` DIP clamp, modal/pause suppression, and zoom reset on board dimension/shape change. Done when: `zoom-tests` proves the anchor square (pointer, pinch midpoint, or focus/centre) stays stationary across zoom steps including the first step out of a centred board and fails when zooming to the top-left corner. Cheaper substitute: zooming to the corner or dropping the second touch contact. Source: `design/SPEC.md` "Keyboard, touch and screen reader".
- [x] Embed `im_scroll_pane board_pane` in `View` (`src/window.h`, `src/window.c`, `src/zoom.c`) with wheel panning, `Shift`+vertical wheel horizontal panning, touch drag/fling (cancelling pending tap/470 ms long-press on drag/pinch while preserving single-finger tap and 470 ms long-press), scroll bar drag/click, `im_scroll_view_bring_into_view` on `GRID` focus moves, fixed nav/counters/footer (`v->scroll == 0` without message overflow), `zoom_next_delay` idle sleep until `hide_ms + IM_SCROLL_VIEW_HIDE_MS`, and live theme/contrast/DPI/reduced-motion/always-show-scroll-bars sync without resetting animations. Done when: `zoom-tests` and `play-tests` prove the focused square stays in view while nav/counters/footer stay fixed, scroll resets on new game, and `damage-tests` partial redraw stays bounded. Cheaper substitute: clipping the board off or scrolling the counters with it. Source: `design/SPEC.md` "Layout", pinned SDK `ui/scroll_pane.h`.
- [x] Fit a board chosen from the Level menu on a screen too small for it in `fit` (`src/window.c`), `zoom_screen_room` (`src/zoom.c`), and `load` (`src/session.c`), clamping requested client size to usable monitor work area and setting `FIT_ON_RESTORE` on refusal or while maximised/minimised without breaking `menu-tests` `asked` counts or save placement. Done when: `zoom-tests` and live `tests/test_window.py` choose Hard at 150% on 1920x1080 and 40x24 on 1280x720 from the menu and reach and open both the first and last squares by pointer and by keys, and `tools/measure_input.py` (`places()`, `looks_of()`) plus `tests/test_measure_input.py` handle shrunk tiles. Cheaper substitute: a window larger than the screen or leaving Hard unfitted. Source: `D01 T01 §15`, `design/SPEC.md` "Layout".
- [x] Grow tiles up to 52 px and centre the board horizontally and vertically inside `wrap_box` when maximised (`src/zoom.c`, `src/window.c`), pinning the footer to the bottom and placing messages below the board without moving it when room allows while restoring cleanly via `FIT_ON_RESTORE`. Done when: `zoom-tests` and live `tests/test_window.py` confirm Easy maximised at 1920x1080 has 52 px tiles centred horizontally and vertically and click hits match rendered tiles. Cheaper substitute: keeping 36 px tiles or anchoring the board in the top-left corner. Source: `design/SPEC.md` "Layout", `design/minesweeper.html`.
- [x] Register `zoom-tests` in `CMakeLists.txt` and `tests/test_window.py` and document zoom keys, wheel, and pinch in `docs/guide/keys.md`, `docs/guide/accessibility.md`, and `tests/test_guide.py` (adding `"zoom"` to `KEY_SOURCES`, zoom VK names to `NAMES`, `Ctrl+Plus`/`Ctrl+Minus`/`Ctrl+0` rows in `KEYS`, `POINTER`, and `ACCESS`, and removing `NOT_YET["keys"]`). Done when: `python3 -m unittest tests.test_guide` exits 0 with rows verified against `src/zoom.c` and `tests/zoom_tests.c`. Cheaper substitute: keeping "The board cannot be zoomed yet.". Source: `tests/test_guide.py`, `design/SPEC.md` "Keyboard, touch and screen reader".
- [x] Verify all 28 approved design frames and run the Claude Opus visual check (`docs/design-check-prompt.md`) on light and dark PNGs of maximised Easy, large 40x24 scrolled on 1280x720, zoomed board with scroll bars, and shrunk Hard at 150% on 1920x1080. Done when: `python3 tools/check_native.py` exits 0 on all 28 frames and Opus returns `DESIGN: clean` (logging any approved-design flaws in `docs/design-proposals.md`). Cheaper substitute: visual spot-checking by eye or skipping dark mode. Source: `design/SPEC.md` "Acceptance", `docs/design-check-prompt.md`.
- [x] Commit: `window: large boards and zoom`

> **Deferred:** Live 144-DPI (150 percent) Hard 24x16 display verification on hosted GitHub Windows runners cannot run today because Set-DisplayResolution changes pixel resolution only (DPI remains 96), Windows win32k silently rejects cross-process WM_DPICHANGED (SendMessageTimeoutW returns 0 and PostMessageW fails with error 1159 ERROR_MESSAGE_SYNC_ONLY, verified live), and hosted runners have no supported non-interactive per-monitor DPI scale switch; CI Test on Windows (display) exercises live 1280x720 (exact Custom 40x24 screen and equivalent 1280x720 DIP work area for Hard) with zero post-selection resize, while tests/zoom_tests.c:open_corners_matrix exercises exact 1920x1080 at 144 DPI through fit(), and live 144-DPI hosted-runner coverage is tracked in its own row -> XREF: D01 T01 §43

**Test checkpoint:** `python3 tools/check_native.py && python3 -m unittest tests.test_guide tests.test_measure_input && bosun run -- python3 ../SDK/tools/prove.py .` exits 0 after the commit, the Claude Opus design check returns `DESIGN: clean` on light and dark PNGs of every new state, and the new `zoom-tests`, `test_guide`, and `test_window.py` checks fail when their production change is reverted.

> **Verified:** 2026-12-27 | §24 | 590f8eb7ed045115375f5fc89ce9218de6520756
> **Review:** `docs/reviews/d01-t01-s24.json`

## 25. Screen reader

> **Started:** 2026-12-27T18:09Z

**Corrected 2026-12-27:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-27T17:52Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s25-chain2.md`.

**Corrected 2026-12-27:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-27T16:03:16Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s25-chain1.md`.

Everything that can be done by eye can be done by ear.

**Phase:** 2
**Needs:** display-session, uia
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Keyboard, touch and screen reader" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** use all of it without seeing it.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK (`sdk.json`, currently `792efc21b173ace2518328c0f66da53fdb5b34e9`, adopting approved contribution `a6b6d7572` adding `im_uia_set_hit_test_callback` and `im_win_is_active_ui_thread`); mixed DPI from 100 to 300 percent; pointer, pen, touch, keyboard and out-of-process UI Automation COM client calls (`SetFocus`, `Invoke`, `Toggle`, `Expand`, `Collapse`, `Value`, `RangeValue`, `SelectionItem`, `Scroll`, `ScrollIntoView`, `Grid`, `Table`, `ElementFromPoint`) in any order marshaled onto the UI thread; UI-thread ownership enforcement (`im_win_is_active_ui_thread`); concurrent external UIA clients attaching late, disconnecting, reconnecting or holding stale peer handles across board resize, pause, modal dialogs or window teardown; malformed action arguments (out-of-range grid indices, non-numeric or out-of-range `Value`/`RangeValue` inputs, NaN or out-of-bounds coordinates); calls during state transitions (modal open or close, board replace, pause, win or loss, custom box commit, recovery); theme, contrast, scale, window size, pause and focus changes at any moment; allocation failure (OOM) during peer creation or sync; another program holding the clipboard or files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring `game.bin`.

**Corrected 2026-12-27 (replan 4, in place after replan_cap=2):** `sdk.json` pins `792efc21b173ace2518328c0f66da53fdb5b34e9` while approved SDK contribution `a6b6d7572` (`im_uia_set_hit_test_callback`, `im_win_is_active_ui_thread`) proves on GitHub CI (run `52151283333`); one follow-up SDK contribution adds `im_uia_clients_listening`, `im_peer_set_post_dispatch_callback` (invoked in `im_peer_dispatch_leave` when `tree->dispatch_depth` drops to `0`), and `IM_PEER_PROP_RANGE_MIN`/`IM_PEER_PROP_RANGE_MAX` mapped to `UIA_RangeValueMinimumPropertyId`/`UIA_RangeValueMaximumPropertyId`; `UiaClientsAreListening()` cannot distinguish notification subscribers from focus-only or unrelated clients, so startup recovery pairs persistent readable content, an idle wake-up timer (`im_window_request_frame(w, 250)`), and an independently reachable `"Recovery notice"` replay peer (`IM_PAT_INVOKE`); `src/store_file.c:83-93` leaves valid replaced bytes on disk when `work->unverified == true`, separating pre-replacement from post-replacement `Play on` outcomes; deferred sync flushes only from `im_peer_set_post_dispatch_callback` (never inside getters while `tree->dispatch_depth > 0u`); `board->resumed` preserves the post-save clock sample (`src/session.c:237-244`); live COM `HandlePropertyChangedEvent` supplies `(sender, propertyId, newValue)` without an old value, so old/new assertions live at the SDK `im_peer_add_listener` boundary; SDK constants use `IM_PEER_STATE_ENABLED` (clear bit for disabled), `IM_LIVE_POLITE`, and `IM_LIVE_ASSERTIVE`; and `game_epoch` advances only when a new board is actually installed (never on cancelled `Asking`, failed save, or `Play on`).

**Build order:**

1. Expose the live elements, post-dispatch deferred-sync lifecycle, clock-sampled session transactions, shape-aware hit testing, and exact refusal codes. Done when: `accessible-tests.exe` and `Window.test_screen_reader` verify every control, `S_OK`/refusal HRESULT, `tile_hit` hexagon miss, pre/post-replacement `Play on` vs `Retry` persistence, hidden-timer elapsed time, and post-save `board->resumed` latency exclusion.
2. Prove every UIA event family, replay, recovery, replacement identity, and doc claim. Done when: `Window.test_screen_reader` verifies pre-snapshot/post-query focus, property, structure, and notification events (with targeted negative mutations), `accessible-tests.exe` verifies `old_*`/`new_*` peer-listener payloads and finishes square and hexagon practice boards by replayed hint coordinates alone, and `tests.test_guide` exits 0.

- [ ] Adopt BOTH landed Impossible SDK commits into `sdk.json` (refreshing `tests/sdk_tiers.json` via `python3 tests/test_sdk_facts.py --write`): (a) `a6b6d7572` (`im_uia_set_hit_test_callback`, `im_win_is_active_ui_thread`, proving on GitHub run `52151283333`), and (b) one follow-up SDK contribution adding `bool im_uia_clients_listening(const struct im_window *window);` (guarded by `im_win_is_active_ui_thread()`, zero idle DLL load), `void im_peer_set_post_dispatch_callback(im_peer_tree *tree, im_peer_post_dispatch_fn fn, IM_CONTEXT void *ctx);` (invoked in `im_peer_dispatch_leave` when `tree->dispatch_depth` reaches `0`), and `IM_PEER_PROP_RANGE_MIN`/`IM_PEER_PROP_RANGE_MAX` mapped to `UIA_RangeValueMinimumPropertyId`/`UIA_RangeValueMaximumPropertyId` (`VT_R8`) with `im_peer_emit_prop_number` and a regression test where maximum changes while value stays unchanged. Done when: `python3 tools/sdk_ready.py --pinned uia` exits 0, `<impossible/uia.h>` and `ui/peer.h` expose all three additions, `tests/test_sdk_facts.py` and `tests/test_sdk_ready.py` pass, and `bosun run -- env CMAKE_BUILD_PARALLEL_LEVEL=2 python3 ../SDK/tools/app_build.py . --no-test` succeeds with zero warnings. Cheaper substitute: relying on `im_uia_is_active` alone, omitting `RangeValueMaximum`, or editing `../SDK` directly. (Source: `AGENTS.md`, `../SDK/src/uia_events.c:43-84`, `docs/reviews/01-minesweeper/D01-T01-s25.md` findings 1, 3, 4.)
- [ ] Create `src/accessible.h` and `src/accessible.c` wired into `CMakeLists.txt` (`WINDOW_SOURCES`), `src/window.h` (`struct Accessible *acc`), `src/window.c` (`paint_within` sets `copy->acc = NULL`; `view_layout` calls `accessible_sync` guarded against `under_pass`, recursion, and `tree->dispatch_depth > 0u`; `view_tick` keeps an idle wake-up frame timer `im_window_request_frame(w, 250)` only while `v->notice != NULL && !acc->startup_recovery_delivered` and stops it once delivered or dismissed), `src/session.c` (initializes `acc` before `load(w)` so startup recovery notices are captured, attaches `im_uia_attach` + `im_uia_set_focus_callback` + `im_uia_set_hit_test_callback` on first live window paint after `caption_host`, and registers `accessible_post_dispatch` via `im_peer_set_post_dispatch_callback`), and `src/main.c` (`accessible_destroy` after `im_window_run` returns, keeping `im_window_run` intact for `limits-fault`), with complete outer-dispatch deferral (never flush `acc->sync_deferred` inside any getter or nested callback while `tree->dispatch_depth > 0u`; flush solely inside `accessible_post_dispatch` when `im_peer_dispatch_leave` drops `dispatch_depth` to `0`, after post-mutation getters, property events, and SDK liveness checks complete and before returning `S_OK` to COM), OOM coherence (failed `im_alloc` during sync never leaves actionable stale peers and recovers cleanly on the next sync), and `im_uia_detach` before `im_peer_tree_destroy`. Done when: idle `Minesweeper.exe` loads zero `uiautomationcore.dll` (`im_uia_is_active` false, `im_uia_provider_count` 0), activates cleanly on `WM_GETOBJECT`, self-removing `Invoke`, `Toggle` (e.g. `Pause`), `ExpandCollapse` (menus), and `SelectionItem` (theme/menu selection) all return `SUCCEEDED(hr)` (`S_OK`) with immediate follow-up COM reads returning `UIA_E_ELEMENTNOTAVAILABLE` on removed peers and updated state on surviving peers, injected `im_alloc` OOM leaves no actionable stale peers and recovers cleanly, and teardown leaks zero providers. Cheaper substitute: flushing deferred sync inside getter callbacks (breaks SDK liveness checks in `ui/peer_patterns.c:85-93,295-305`) or leaving stale actionable peers after OOM. (Source: `../SDK/ui/peer_patterns.c:27-42,85-93,295-305`, `../SDK/include/impossible/uia.h`, `docs/reviews/01-minesweeper/D01-T01-s25.md` finding 3.)
- [ ] Extract shared clock-sampling and post-action transaction helpers `session_before_action(Session *s, SessionTxn *txn)` and `session_after_action(Session *s, const SessionTxn *txn)` in `src/session.c` (called by BOTH `event()` and every mutating UIA action in `src/accessible.c`): `session_before_action` samples `v->now = (uint64_t)v->clock_ns() / 1000000;` and snapshots `before_rev = v->game.revision` and `was_paused = v->game.board.paused`; `session_after_action` handles `v->choice` -> `choose(w, choice)` (including recovery choices and `pending_replace`), `before_rev != v->game.revision || was_paused != board->paused || v->asked` -> `save(s, asked)` (including save-failure notice and retry), preserves the post-save clock sample `board->resumed = (uint64_t)v->clock_ns() / 1000000;` on unpause (matching `src/session.c:237-244` so save latency is never charged against playing time), `result_show`, `theme_apply`, and resize persistence. Done when: (a) UIA moves, settings toggles, theme switches, practice switch, statistics reset, custom-board Start, and `Retry` after a cleared disk/lock fault clear `v->unsaved` and persist cleanly to `game.bin` with restart read-back matching ordinary input; (b) `Play on` (`CONTINUE_GAME`) is tested separately for failure BEFORE replacement (`work->unverified == false`: no extra write, `v->unsaved = true`, `"Not saved"`, clears `pending_replace`, restart before a later save or via `"Close anyway"` restores the previous confirmed save) AND failure AFTER replacement (`work->unverified == true`, `src/store_file.c:83-93`: no extra write, `v->unsaved = true`, `"Not saved"`, clears `pending_replace`, restart before a later save or via `"Close anyway"` reloads the actual valid disk contents, while a later successful save clears `v->unsaved` and persists subsequent moves); (c) with `"Show the timer"` disabled and a controlled 60 s idle advance of `v->clock_ns` with zero ticks/paints, winning via UIA `Invoke` records the exact 60 s elapsed time and persisted `Statistics` best time across restart read-back; and (d) a controlled delayed-save regression (advancing `v->clock_ns` by 5000 ms during `save`) for both ordinary input and UIA `Resume` excludes the 5000 ms save delay from elapsed time and persisted `game.bin`. Cheaper substitute: skipping post-save clock sampling on unpause or treating `work->unverified == true` as if the previous save remained on disk. (Source: `src/store_file.c:83-107`, `src/session.c:48-55,144-159,173-245`, `tests/storage_faults.c:105-110`, `docs/reviews/01-minesweeper/D01-T01-s25.md` findings 2, 6.)
- [ ] Build an independent semantic control inventory in `src/accessible.c` covering every visual and runtime surface beyond literal `design/layout.json` tokens (`btn`, `010`, `042`, repeated labels), with exact roles, names, descriptions, values, relationships, client-origin 16.16 DIP bounds (`caption_height` and `scroll` adjusted), and live patterns: root `"Minesweeper"` (`IM_ROLE_WINDOW`); top bar `"Difficulty"` (`ExpandCollapse`/`Invoke`, current level in `ItemStatus`), practice `"Undo (Ctrl+Z)"` and `"Hint (H)"` (`Invoke`, clear `IM_PEER_STATE_ENABLED` and set disabled reason in `HelpText` when unavailable), `"Flag with a tap (F)"` (`Toggle`/`Invoke`), `"Pause (P)"` (`Toggle`/`Invoke`), `"More"` (`ExpandCollapse`/`Invoke`); counters (`"Flags left: <n>"`, `"Time: <n>"` when timer visible) and `"New game (F2)"` (`Invoke`); footer status bar (`Ready`/`Playing`/`Paused`/`Cleared`/`Game over`, guarantee/practice/`Not saved`); open menus (`Difficulty`, `More`, `App theme`) with `IM_ROLE_MENUITEM` labels, hints, `PositionInSet`/`SizeOfSet`, `Invoke`, and `Toggle`/`SelectionItem` state; modal dialogs hiding background controls while open: `Statistics` (shape heading, values, and `"Not yet"` empty states before first completion, plus `"Reset..."` and `Forgetting` confirmation wording), `How to play` (complete readable scrollable body text), `Settings` (distinct semantic names and descriptions for `"App theme"` `ExpandCollapse`/`Value` and `"Question marks"`, `"Show the timer"`, `"Sounds"`, `"Animations"` toggles), `Custom board` (dimension/mine limits, live mines range caption, refusal notes, `"Start"`/`"Cancel"`), and `Asking`/`Forgetting` confirmation wording; pause veil + `"Resume"`; result card (`src/result.c:180-181`: headline + detail, separate `"New game"` `AGAIN` `IM_ROLE_BUTTON`/`IM_PAT_INVOKE`, and practice `"Undo"` `REVERSE` `IM_ROLE_BUTTON`/`IM_PAT_INVOKE` when `v->game.entries > 0`, with focus moving to `GRID` after Undo); hint card (`src/practice_view.c:33-48,81-100`: persistent readable/replayable `"Hint"` `IM_ROLE_TEXT`/`IM_PAT_INVOKE` peer with `IM_LIVE_POLITE`, `"Close"` `CLOSE_HINT`, `"Why?"` `WHY`, `"Open it"`/`"Open them"`/`"Flag it"`/`"Flag them"` `DO_HINT`, and `"Undo"` `REVERSE` in `HINT_DISABLED`, all clearing `IM_PEER_STATE_ENABLED` -> `IM_PEER_ERR_DISABLED` while paused, restoring focus to `v->hint_back` on dismiss); unsolvable offer cards (`"Play with <N>"`, `"Change"`); OOM error cards (`"Retry"`, `"Close"`); and persistent modal recovery dialog (`IM_ROLE_DIALOG`, `IM_LIVE_ASSERTIVE`, title, full explanation, archive path when archived, replayable `"Recovery notice"` `IM_ROLE_TEXT`/`IM_PAT_INVOKE` peer with `IM_LIVE_ASSERTIVE`, and choices `"Retry"`, `"Close"`, `"Play on"`, `"Go back"`, `"Close anyway"`, `"Continue"`, `"Check again"`). Done when: `accessible-tests.exe` and live Windows `IUIAutomation` verify every semantic control above across all 14 frames plus runtime states outside those frames (empty Statistics, custom refusal, confirmation wording, disabled reasons, result `"New game"` and practice `"Undo"`, every hint button including dismissal and `HINT_DISABLED` exhaustion, dynamic offers, and recovery dialog + `"Recovery notice"` replay) through COM. Cheaper substitute: matching literal `design/layout.json` strings or using nonexistent `IM_PEER_STATE_DISABLED`/`IM_PEER_LIVE_*` constants. (Source: `../SDK/ui/peer.h:105,146-147`, `src/result.c:180-181`, `src/practice_view.c:33-48,81-100`, `docs/reviews/01-minesweeper/D01-T01-s25.md` finding 7.)
- [ ] Define and enforce custom-board `RangeValue` and `Value` semantics in `src/accessible.c` matching the SDK contract on `v->custom_boxes[0..2]` (`"Width"`, `"Height"`, `"Mines"`): `IM_PAT_RANGE_VALUE` lets the SDK reject out-of-range numbers before calling the setter (`IM_PEER_ERR_OUT_OF_RANGE` -> `E_INVALIDARG`) and NaN/Inf (`E_INVALIDARG`), our setter rejects non-integer fractional values (`IM_PEER_ERR_INVALID` -> `E_INVALIDARG`), and valid in-range integers commit immediately (updating `custom_mines_wanted`, recomputing `Mines` limits via `sync_mines_from_dims`, emitting `IM_PEER_PROP_RANGE_MAX` via `im_peer_emit_prop_number` even when current mine count stays unchanged, and restoring `custom_mines_wanted` clamped to `max_mines(w, h)` when dimensions grow back); `IM_PAT_VALUE` mirrors text editing in `src/custom.c` (rejecting non-numeric/malformed strings with `IM_PEER_ERR_INVALID` -> `E_INVALIDARG` leaving state unchanged; accepting valid integer strings including out-of-range integers to update the live Mines range caption while keeping `RangeValue` limits on committed dimensions and clamping to `8..40`, `8..24`, `5..floor(0.22*w*h)` on commit/`Start`); `"Cancel"` discards uncommitted edits without mutating `Game` or `game.bin`; and `"Start"` commits/persists. Done when: tests verify Width `41` via `RangeValue` returning `E_INVALIDARG`, Mines above reduced max via `RangeValue` returning `E_INVALIDARG`, fractional `12.5` returning `E_INVALIDARG`, `"abc"` via `Value` returning `E_INVALIDARG`, `"50"` via `Value` clamping on commit, shrink-then-grow emitting `UIA_RangeValueMaximumPropertyId` (while value stays unchanged) and restoring `custom_mines_wanted`, `"Cancel"` unchanged, and `"Start"` persisting through both patterns across restart read-back. Cheaper substitute: claiming `RangeValue` clamps out-of-range numbers or omitting `IM_PEER_PROP_RANGE_MAX`. (Source: `src/custom.c:103-165`, `../SDK/ui/peer_patterns.c:278-305`, `../SDK/src/uia.c:220`, `docs/reviews/01-minesweeper/D01-T01-s25.md` finding 4.)
- [ ] Enforce an explicit refusal contract in `src/accessible.c` for every UIA action callback returning exact SDK error codes (`IM_PEER_ERR_DISABLED` -> `UIA_E_ELEMENTNOTENABLED`, `IM_PEER_ERR_REMOVED` -> `UIA_E_ELEMENTNOTAVAILABLE`, `IM_PEER_ERR_INVALID` -> `E_INVALIDARG`, `IM_PEER_ERR_OUT_OF_RANGE` -> `E_INVALIDARG`, `IM_PEER_ERR_READONLY` -> `UIA_E_INVALIDOPERATION`) with zero state mutation: cached background controls during any modal/menu/recovery notice, paused/finished cells, unavailable `Undo`/`Hint`, flagged/revealed-empty `Invoke`, invalid chords, open-tile `Toggle`, `v->locked`, malformed arguments (out-of-range grid indices, NaN/Inf/out-of-bounds coordinates, fractional `RangeValue`, non-numeric `Value`), and superseded confirmation/recovery buttons, preserving `Asking`/`Forgetting` confirmations and cancellations. Done when: tests capture `Game`, `Statistics`, `Settings`, and `game.bin` bytes before and after each refused UIA call and assert exact HRESULTs and byte-identical state and save files. Cheaper substitute: returning success no-ops or omitting `IM_PEER_ERR_OUT_OF_RANGE`/`IM_PEER_ERR_READONLY`. (Source: `../SDK/src/uia.c:213-227`, `src/play.c:98-133`, `src/session.c:173-211`, `docs/reviews/01-minesweeper/D01-T01-s25-chain2.md` finding 5.)
- [ ] Implement shape-aware `ElementFromPoint` hit testing and viewport clipping via `im_uia_set_hit_test_callback(w, accessible_hit_test, acc)` in `src/accessible.c` using the existing `tile_hit` helper (`src/board_view.c:54`, NOT `board_hit`): when no modal/menu/recovery notice is open and the board is not paused, convert client-origin 16.16 DIPs (adjusting for `v->caption_height` when `v->caption_live` and `v->scroll`) and test `hit_in_wrap`; inside `hit_in_wrap`, call `tile_hit` and return the live non-offscreen tile peer on hit, or return the non-cell `"Game board"` peer (`acc->board_peer`) on ANY authoritative miss inside the board region (exterior hexagon bounding-rect corners, inter-cell gaps, clipped margins), NEVER `IM_PEER_NONE`; outside `hit_in_wrap` (or while modal/menu/notice/paused), return `IM_PEER_NONE` so SDK rectangular hit testing resolves chrome/overlays/pause veil. Done when: live Windows `IUIAutomation::ElementFromPoint` hits exact hexagon cells across sloping edges, returns `"Game board"` (never an actionable cell) on exterior bounding-rect corners, inter-cell gaps, and scroll-clipped portions, respects open modals/menus, and passes at 100%, 125%, 150%, and up to 300% DPI. Cheaper substitute: returning `IM_PEER_NONE` on hexagon misses inside `hit_in_wrap` (triggers SDK rectangular fallback onto cells). (Source: `src/board_view.c:50-85`, `../SDK/src/uia_fragment.c:226-259,274-299`, `docs/reviews/01-minesweeper/D01-T01-s25-chain2.md` finding 1.)
- [ ] Expose `"Game board"` in `src/accessible.c` as `IM_ROLE_DATAGRID` (`IM_PAT_GRID | IM_PAT_TABLE`, plus `IM_PAT_SCROLL` when zoomed/scrollable) and each square as `IM_ROLE_DATAITEM` (`IM_PAT_GRID_ITEM | IM_PAT_INVOKE | IM_PAT_TOGGLE | IM_PAT_SCROLL_ITEM`) named `"Row <r>, column <c>, <state>"` (0-based `Grid.GetItem(r, c)` vs 1-based spoken coordinates), distinguishing `"Exploded mine"` (`HIT`) from `"Mine"` (`MINE`) alongside `Covered`, `Flag`, `Question`, `Wrong flag`, `Empty`, and `1` to `8`, adding concise on-demand adjacent-square summaries in `HelpText` on open numbered squares (independently verified visible-neighbour flag/covered counts, zero mine leak, beating Playnook Minesweeper), independent of `v->flag_mode`: `Invoke` opens covered unflagged tiles (`OPEN`), chords revealed numbers when `board_allows(&b, tile, CHORD)` (`CHORD`), and returns `IM_PEER_ERR_DISABLED` on flagged/empty/invalid-chord/paused/finished tiles; `Toggle` cycles marks (`MARK`) on covered/flagged/questioned tiles (`Covered`=`IM_TOGGLE_STATE_OFF` -> `Flag`=`IM_TOGGLE_STATE_ON` -> `Question`=`IM_TOGGLE_STATE_INDETERMINATE` -> `Covered`=`IM_TOGGLE_STATE_OFF` with `Question marks` on; `Covered`=`IM_TOGGLE_STATE_OFF` -> `Flag`=`IM_TOGGLE_STATE_ON` -> `Covered`=`IM_TOGGLE_STATE_OFF` with `Question marks` off) and returns `IM_PEER_ERR_DISABLED` on open/paused/finished tiles; track monotonic `game_epoch` incremented ONLY after a new board is actually installed (inside `begin` after `game_new` succeeds and inside `load` after a restored game installs; NEVER when `game_replace` opens an `Asking` confirmation or records `v->pending_replace` on a failed save) so tile `im_peer_id`s stay stable within one game and are destroyed and recreated across every installed replacement (even same-size `10x10` via `F2`) with fresh generation-counted handles; remove tile peers while paused; and never expose concealed mine info on covered, marked, or paused tiles. Done when: live COM tests verify valid/invalid chords, flag-mode independence, full `Toggle` cycles (on and off), `Wrong flag`, distinct `"Exploded mine"` vs `"Mine"`, 0-based vs 1-based coords, independently computed `HelpText` counts on square and hexagon boards, cached old-game tile providers staying valid through cancelled `Asking`, failed replacement save, and `Play on` and returning `UIA_E_ELEMENTNOTAVAILABLE` only after accepted replacement installs a new board, real `IM_PAT_SCROLL`/`IM_PAT_SCROLL_ITEM` up to 40x24 (960 cells) on both shapes, and zero concealed mine exposure. Cheaper substitute: advancing `game_epoch` on unconfirmed `game_replace` requests or conflating `Invoke` with `v->flag_mode`. (Source: `design/SPEC.md:132-134`, `src/play.c:28-41,67-87,129-153,284-309`, `engine/board.c:116-133`, `docs/reviews/01-minesweeper/D01-T01-s25.md` finding 8.)
- [ ] Announce every opening, hint, result, offer, error, pause/resume, and startup recovery transition via one-shot `im_peer_raise_notification` in `src/accessible.c` wired from `src/play.c`, `src/practice_view.c`, `src/result.c`, `src/custom.c`, `src/pause.c`, and `src/session.c`: for startup recovery, combine persistent readable modal dialog content, automatic initial notification gated on `im_uia_clients_listening(w)` with its own idle wake-up timer (`im_window_request_frame(w, 250)` scheduled while `v->notice != NULL && !acc->startup_recovery_delivered`, stopped once delivered or dismissed), AND the independently reachable `"Recovery notice"` replay peer (`IM_ROLE_TEXT`, `IM_PAT_INVOKE`, `IM_LIVE_ASSERTIVE`) whose `Invoke` re-emits title, full explanation, archive path, and choices without mutating `Game`, `v->notice`, save state, or focus (removed with `IM_PEER_ERR_REMOVED` once dismissed); announce opened squares on first opening, chord, and terminal winning opening (not gated out by `PLAYING`-only check) as `"Opened 1 square."` or `"Opened <N> squares."` before `"Cleared"`/`"Game over"`; announce every hint branch (`HINT_FIRST`, 0/1/multi-clue `HINT_LOOK`, single/multi-target `HINT_ACTION` for single-clue, two-clue overlap, and remaining-mines deductions, grouped `Open them`/`Flag them`, repeated explicit hint requests, `CONFLICT`, `hint_full`/`HINT_DISABLED`, and `Undo` followed by another result) with exact text plus 1-based clue/target coordinates and mark `"Hint clue"`/`"Hint target"` in tile `ItemStatus`; support hint replay by invoking the persistent `"Hint"` peer (`IM_ROLE_TEXT`, `IM_PAT_INVOKE`, `IM_LIVE_POLITE`, available while `v->hint_open && !v->game.board.paused`, clearing `IM_PEER_STATE_ENABLED` -> `IM_PEER_ERR_DISABLED` when paused, `IM_PEER_ERR_REMOVED` after `Close`/`Undo`/move/replacement) to re-emit the exact current hint announcement without calling `hint_ask` or moving `View.focus`/`v->tile_focus` or mutating `Game`, `Hint`, history, or `game.bin`; and suppress replay on repaint, resize, timer tick, or restore. Done when: startup recovery tests verify (a) focus-only subscriber + delayed notification handler + `"Recovery notice"` replay, (b) second unrelated client + delayed notification handler + `"Recovery notice"` replay, (c) idle obtain-root-before-subscribe delivering via the 250 ms wake-up timer without user input, and (d) disconnect/reconnect preserving readable content and replay; practice boards complete to `CLEARED` on square and hexagon using only UIA peers and announced coordinates; invoking `"Hint"` twice replays identical coordinates on both shapes with unchanged game/focus/history/save and refuses/vanishes cleanly after pause/`Close`/`Undo`/replacement; and a scripted sequence covering every branch matches expected event order byte-for-byte with zero duplicates. Cheaper substitute: assuming `UiaClientsAreListening()` detects notification-only subscribers or implementing replay by calling `hint_ask`. (Source: `src/session.c:62-71,115`, `src/practice_view.c:23-31,60-100`, `engine/practice.c:35-118`, `docs/reviews/01-minesweeper/D01-T01-s25.md` finding 1.)
- [ ] Synchronize `im_peer_set_focus` in `src/accessible.c` after every completed input and focus change (not layout-only) and fix `src/menus.c:menu_open` to save `v->menu_back` for `THEME` and UIA-invoked menus as well as keyboard menus: cover client `SetFocus`, arrow/Home/End/PageUp/PageDown/Shift+arrow navigation, switching menus, Escape, dialog cancel, practice `Undo` after loss, disappearing controls, theme switches (`Use system setting`/`Light`/`Dark` and `IM_THEME_CHANGED`), and recovery notices. Done when: Windows `AutomationFocusChangedEvent` delivery and subsequent keyboard action targets match `View` focus across every transition above and a 100-iteration walk opening and closing menus, dialogs, and theme changes restores exact `View` focus and UIA `focused_peer` 100/100 times. Cheaper substitute: syncing focus only inside `view_layout` or resetting focus to the first control on close. (Source: `src/menus.c:115-150`, `src/play.c:117-123,275-278`, `docs/reviews/01-minesweeper/D01-T01-s25-chain1.md` finding 9.)
- [ ] Add `accessible-tests` (`tests/accessible_tests.c`, Tier 1 in `CMakeLists.txt`, wired into `tests/test_window.py` as `Window.test_accessible`) verifying BOTH `old_*` and `new_*` payloads directly at the SDK `im_peer_add_listener` boundary (`old_text`/`new_text`, `old_int`/`new_int`, `old_number`/`new_number` including `IM_PEER_PROP_RANGE_MAX`), plus live `Window.test_screen_reader` (`tests/test_window.py`) registering real Windows `IUIAutomation`/`IUIAutomation5` COM event handlers in `private_desktop` with independent pre-action COM snapshots and post-action COM queries matching each callback's actual contract: `AutomationFocusChangedEvent` (`sender` RuntimeId/AutomationId/Name), `PropertyChangedEvent` (`sender`, `propertyId`, `newValue` only, since COM does not supply old value; covering tile `Name` and `ToggleToggleState`, `"Flags left"` `Name`, `"Time"` on `"Show the timer"`, `Settings` toggles, `"App theme"` `Value`, `"Mines"` `UIA_RangeValueMaximumPropertyId` while value stays unchanged, `"Difficulty"`/`"More"` `ExpandCollapseState`), `StructureChangedEvent` (`sender`, `StructureChangeType`, and `runtimeId` matching removed peer's pre-action RuntimeId for `ChildRemoved` or confirmed by post-action walk for `ChildAdded` across menu, modal, pause/resume, timer toggle, board replacement), and `NotificationEvent` (`sender`, `notificationKind`, `notificationProcessing`, `displayString`, `activityId` for openings, hints, hint replay, results, pause/resume, offers/errors, and startup recovery); plus `session_before_action`/`session_after_action` (`Retry` vs pre/post-replacement `Play on`, hidden-timer 60 s elapsed time, delayed-save 5000 ms `board->resumed`), `tile_hit` hexagon misses up to 300% DPI, outer-dispatch deferred-sync `S_OK` across `Invoke`/`Toggle`/`ExpandCollapse`/`SelectionItem`, `RangeValue`/`Value` exact HRESULTs, complete control inventory including result/hint buttons, `game_epoch` stability vs installed replacement invalidation, OOM coherence and recovery, teardown, and idle zero-activation, each paired with a targeted negative mutation. Done when: both new test methods exist in `tests/test_window.py`, pass on Windows, assert every contract above, and fail when each corresponding targeted mutation is applied. Cheaper substitute: expecting COM `HandlePropertyChangedEvent` to deliver old values or omitting peer-listener `old_*`/`new_*` assertions. (Source: `../SDK/src/uia_events.c:43-101,192-266`, `design/SPEC.md` "Acceptance", `docs/reviews/01-minesweeper/D01-T01-s25.md` findings 4, 5.)
- [ ] Update `docs/guide/accessibility.md` and `tests/test_guide.py` to remove `"A screen reader is not told what is on the board yet."`, remove `NOT_YET["accessibility"]` (`tests/test_guide.py:358`) and `self.holds("accessibility", NOT_YET["accessibility"])` (`tests/test_guide.py:631`) while asserting the old sentence is absent and keeping `"Larger text in Windows enlarges the title bar alone."` for §26, and bind every new `ACCESS` claim to substantive checks in `tests/accessible_tests.c`. Done when: `python3 -m unittest tests.test_guide` exits 0 and fails if the old sentence returns or any new accessibility claim or test check is removed. Cheaper substitute: deleting only the dictionary entry or leaving unproven doc claims. (Source: `docs/guide/accessibility.md`, `tests/test_guide.py:358,443-452,625-631`, `docs/reviews/01-minesweeper/D01-T01-s25-chain1.md` finding 12.)
- [ ] Commit: `window: screen reader`

**Test checkpoint:** `python3 tools/sdk_ready.py --pinned uia && python3 tools/check_native.py && python3 -m unittest tests.test_guide && bosun run -- python3 ../SDK/tools/prove.py .` exits 0 after the commit, the Claude Opus design check returns `DESIGN: clean` on light and dark PNGs of representative surfaces, restart read-back tests prove `Retry`, pre-replacement vs unconfirmed-replacement `Play on`, hidden-timer elapsed time, and delayed-save `board->resumed`, and each targeted negative mutation in `accessible-tests.exe` and `Window.test_screen_reader` fails its own assertion.

## 26. Every scale, contrast and size

The frames are proved at 96 DPI, some of them without the title bar. This proves the rest, whole.

**Monitor moves 2026-12-18:** SDK D07 T01 §24 (request 1797546811518384-1957c0) owns logical client sizing. Repeat the Ready window move from 144 to 96 DPI and back. On 553ec37 the requested 427 by 541 DIP client returned at 425 by 539 pixels at 96 DPI. Require the original logical size after moving without a resize.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Scale and contrast" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see it well on any screen.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Run every state whole. Done when: `python3 tools/check_native.py` passes for all of them.
2. Run every state at six scales. Done when: nothing is cut or blurred.
3. Run high contrast. Done when: every state can be read.

- [ ] Compare every state of the design with nothing left out. Done when: `python3 tools/check_native.py` without a state or an option passes. Cheaper substitute: the states that are new.
- [ ] Walk every entry of every menu and pane. Done when: each opens its place or does its work, and every state can be reached without `--design-state`. Cheaper substitute: the entries that are new.
- [ ] Draw every state at 100, 125, 150, 200, 250 and 300 percent. Done when: each element's box is the 96 DPI box times the scale, rounded once, and no text is cut. Cheaper substitute: stretching the picture.
- [ ] Move the window between two monitors of unlike scale. Done when: the next frame is sharp and nothing typed or played is lost. Cheaper substitute: a restart.
- [ ] Draw every state in the four Windows contrast themes with system colours. Done when: each state can be read without colour, and focus is always visible. Cheaper substitute: the dark theme.
- [ ] Honour reduced animation, larger text and right-to-left order. Done when: each setting has a test that reads it back from the frame. Cheaper substitute: ignoring it.
- [ ] Commit: `window: every scale and contrast`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .` exits 0 after the commit and the new tests fail when their production change is reverted.

## 27. Endurance, notices and the archive

What a person downloads, proved over time. The README and its pictures are §31's since 2026-12-22.

**Phase:** 3
**Needs:** display-session
**Surface:** no
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Run it long. Done when: the record is committed.
2. Pack it. Done when: a clean Windows runs it.

- [ ] Drive the program with random input for 20 real minutes in `tools/soak.py`, apart from `prove.py`. Done when: memory, handles and frame time at the end are within 2 percent of those after five minutes, and a planted leak is found. Cheaper substitute: a minute.
- [ ] Start it in under 300 ms and use under 40 MB, measured by `tools/measure.py`. Done when: both are in `docs/performance.md` with commit and machine. Cheaper substitute: a guess.
- [ ] Pack program, licence and the notices of Selenium UI and Impossible Symbols in `tools/package.py`. Done when: two runs give the same bytes, and leaving out a notice fails. Cheaper substitute: a link.
- [ ] Install, run and remove it on a clean Windows. Done when: nothing is left but what the person made. Cheaper substitute: the developer's machine.
- [ ] Set the version in `app.json` and write `CHANGELOG.md`. Done when: the program's own version equals it. Cheaper substitute: 0.0.0.
- [ ] Commit: `release: endurance, notices and archive`

**Test checkpoint:** `python3 ../SDK/tools/prove.py .`, `python3 tools/soak.py` and `python3 tools/package.py` exit 0 on one commit.

## 28. The operator's look

**Design decisions from §22:** in Settings, "Follows Windows unless you choose one" breaks over three lines beside its list and makes the first card taller than the others, and "Right click goes flag, question mark, empty" reads like a fragment. The approved frames have both. Decide on shorter words, such as "Light, dark or Windows" and "Right click again for a question mark"; another text needs new frames.

**Design decisions from §16:** The inspection proposes a Resume symbol or selected Pause state, dimming flag mode during pause and tinting the plain cover with a hairline border. The approved reference shows the existing controls and solid surface. Changing them requires approval and updated reference frames and layout.

**Design decisions from §9:** The approved frames remain authoritative. At the operator's look, compare a Resume cue while paused, disabling Flag after play, a distinct loss treatment, a pressed Hint and available Undo in practice, and an explicit practice label in the heading. Reversing any of these appearance choices requires approval and refreshing the affected frames and layouts. See the §9 self-review.

The design was approved by eye, so the program is looked at too. No other section waits for this one.

**Phase:** 99
**Needs:** operator
**Surface:** yes
**Fidelity:** `design/SPEC.md` "What is decided" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** judge it as its user will.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; another program holds the clipboard or the files; interrupted writes, truncation, disk-full, access failures, failed replacement and unconfirmed read-back when saving or restoring the extended save file.

**Build order:**

1. Show every state from the archive. Done when: the operator has used it.
2. File what comes of it. Done when: each remark has an owner.

- [ ] Show the program from the archive on the operator's own screen. Done when: `docs/operator-look.md` has Approved or a remark for each state, in the operator's words. Cheaper substitute: a recording.
- [ ] Let the operator hear the four sounds of §22 and ten quick moves behind each other. Done when: `docs/operator-look.md` has Approved or a remark for each, in the operator's words. Cheaper substitute: a look at their waveforms.
- [ ] File each remark as a section with `add-todo`. Done when: `docs/operator-look.md` names the section beside each. Cheaper substitute: a note.
- [ ] Commit: `docs: the operator's look`

**Test checkpoint:** `python3 scripts/todo-graph.py validate` exits 0 with each remark of `docs/operator-look.md` owned by a section.

## 29. Redraw only what changed

> **Started:** 2026-12-23T19:46Z
> **Duration:** 18 h 50 min

**Corrected 2026-12-23:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-22T19:03:44Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s29-chain2.md`. That chain ends complete, but it cannot be stamped: its first plan review, `D01-T01-s29-chain1.md`, had been put aside by hand under the name that only `replan` gives, and then the plan review of the text built has to be one of the very commit that began the build, which it was not. The code stands as it was reviewed there. The text below also says what that chain found out about the load beside a measurement.

A move and a hover are seen at once, on the largest board too.

**Measured 2026-12-22 at 150 percent** on the real window of `3eefee9`, with the computer busy (load 15 on 6 cores), from the input to the end of the paint after it. The operator found Calculator sluggish for the same reason, and the watcher asked for these numbers.

| Board | Hover, median and worst | Flag, median and worst | Whole window again, median |
| --- | --- | --- | --- |
| Easy, 641 by 860 pixels | 54 and 61 ms | 121 and 129 ms | 54 ms |
| Medium, 933 by 1035 | 93 and 115 ms | 202 and 233 ms | 106 ms |
| Hard, 1460 by 1211 | 166 and 187 ms | 354 and 361 ms | 187 ms |

A hover costs as much as the whole window, because `view_draw` draws everything whatever `canvas->dirty_rects` says. The ground is the largest part: `surface_sample` in `src/surface.c` works out the gradient anew for each pixel of the window. A click costs two paints, one after the button goes down and one after it comes up. Both show something, the pressed square and then the move, so both stay, and each has to be small.

**Corrected 2026-12-22 after the plan review:** the first plan compared after an event and drew later, so a save that failed, a tick or a wave in between could change the picture behind the comparison. It is done inside the paint now, at the moment that is drawn.

**How it works:** the SDK keeps the pixels of the window from one paint to the next (`window->buffer` in its `src/window.c`), gives a nested paint a buffer of its own, and gets a new one only for a larger window. `view_paint` of `src/window.c` samples the clock, the theme and the motion once, as today, and hands `view_draw` the last picture if it can be trusted: the same address, width, height and scale as the last one that was drawn whole or in part without a failure. A new `src/damage.c` keeps what that picture was made of: each of `v->items` with bounds, state, colours, symbol and a copy of its text, focus ring, pressed control, scroll, menu, dialog with its page, notice, theme colours, text scale, caption insets and activity. The squares are kept as `tiles` of `BoardCache`. It gives the rectangles in pixels of all that differs, old place and new, with the ring's five DIPs and a hexagon's band. Another number of elements, a dialog, menu or notice that came, went or scrolled, another size, scale, theme, text size, transparency, backdrop or activity is the whole window. Rectangles that overlap or are more than 16 become one box.

`view_draw` draws those rectangles and nothing else, one after the other: the ground of those pixels alone, then the elements that touch them, clipped by `im_layer_push_clip_irect`. A context with a clip is not a backdrop: what asks for `s->layers` in `src/board_view.c`, `src/menus.c` and `src/reading.c` asks for a pushed frame instead. What is copied without the SDK's drawing, the kept squares, the fades and the backdrop, is cut to the rectangle by hand. No difference draws nothing, and the next frame is asked for as before, since `view_paint` still runs.

The window is invalidated whole, as now, so nothing depends on guessing in an event what a later paint will find. Showing an unchanged buffer costs one copy by Windows, which the measurement includes. The capture program and the tests that call `view_draw` themselves get whole pictures.

**Corrected 2026-12-23 after the round** (it asked again for each rectangle that lay outside the part that Windows wanted): a paint cannot tell what Windows will show of it: the update region can have holes, and the canvas gives only the box around it, which can even be the whole window. So nothing is worked out from `canvas->dirty`. The program knows only when the whole window is asked for: after an event that it handled and after `view_tick`. Any other paint that drew a change, in part or whole, asks once for the whole window, and the paint that follows finds nothing changed and ends it. A refusal closes the window with its error. After a changed look of Windows (`IM_THEME_CHANGED`) the SDK does not ask, though the event is handled, so the program does; before, a window at rest kept its old look until the next input.

**A paint within a paint:** `view_paint` counts how deep it is. A nested paint draws everything into the buffer it was given and drops what was kept, squares included, and the outer one drops it again when it ends, because the SDK does not show it. The next paint is whole.

**When memory runs out** in a partial paint, what was kept is dropped and the same paint draws everything. Without room for a fade the motion ends and the settled board is drawn, as §23 has it. If the whole paint fails too, the window closes with its error, as today.

**Corrected 2026-12-22 while building:** a part is drawn into a surface of its own size that begins at the part's corner, not through `im_layer_push_clip_irect`, because the SDK's layers round an edge differently from drawing straight to the window, so a clipped picture differed from a whole one. Parts are merged only where they overlap or when there are more than 256, not 16: a wave on a Custom board has more than 16 squares far apart, and one box around them is the whole board. The kept text is a 64 bit hash and not a copy, because a name can lie in a buffer that is written anew. A menu that changed is its box with its shadow and not the whole window. The caption strip is drawn in whole pictures alone, since nothing in it changes without the activity, the theme or the size. A nested paint draws from a copy of the view that keeps nothing, so the kept squares stay right and only the last picture is forgotten. The strip and the ground live in `src/surface.c` and `src/window.c`; `src/caption.c` did not need a change.

**Found by the twin on 2026-12-22:** over Mica the shadow below a menu and a dialog was drawn on the canvas and then covered by the layer, so it never showed, since those sections were built. `shadow_draw` in `src/menus.c` draws it where the rest of the picture is now, and the part `shadow` of `damage-tests` holds it.

**Found on measuring all boards, 2026-12-23:** the first press after a key drew the whole board, 125 ms on Medium and up to 471 on Custom beside four busy cores, one in 100 and so below what a 95th percentile shows. `src/damage.c` counted the ring of the focus for the board's box as well as for the square that carries it. It counts for the square alone now, and `damage-tests little` goes from the pointer to the keys and back on each level and shape and holds what is drawn to four squares.

**The first opening** deals its board first, which §4 limits to 100 ms on a level and 2 seconds on a Custom board. Its press shows within 50 ms like any other, and the picture of the opening comes within 50 ms after the deal. **Corrected 2026-12-23 after the second plan review:** the tool gave the release the whole time of a deal on top and did not time the press. It times three things now, each against its own limit: the press, the deal, and from the end of the deal to the picture. The program itself says when its deal ended: the clock of a game begins there (`board.resumed` in `src/play.c`), P stops it, and the saved game holds the time in between.

**Found by those three times on 2026-12-23:** the picture came 41 ms after the deal in the median and 72 at the 95th percentile, though the release itself took 3. The square that was held down looks the same when it is open and empty, its neighbours begin 18 ms later, and the first frame of a fade shows nothing yet. §36 had planned and built the answer for its own reasons: a wave starts at the nearest square that shows something new, and each fade one frame in. It is taken over here, because the limit needs it.

**What an input has to show** is what `design/SPEC.md` says of it, read out of its table of colours, not whatever differs from before: below the pointer a ring in `cyan`, pressed the flat `open`, with the focus a ring in primary text. The game that is timed is light, where `open` hides what is below it.

**Which program was timed:** `python3 tools/ci_tests.py handed <commit> <folder>` fetches the program that the green Build of a commit made and tested, and compares each file with the manifest of that Build. `tools/measure_input.py --commit <commit>` times that one and no other, and says its commit and SHA-256.

**The save stays before the picture.** Handling the release of a flag takes 10 ms in the median, 18 at the 95th percentile and 25 at worst on all three levels, nearly all of it the save, and the press before it 0.2 ms. A paint has what is left of the 50 ms. Saving after the picture would be faster still, but a program killed in between would lose the last move, which §21 promises to keep. **Corrected 2026-12-23:** other programs that hold the disk can make the save alone longer than the limit, so §36 puts the picture first and keeps that promise. The limit here stays as it is and is proved beside four busy cores: `Load` in `tools/measure_input.py` looks at the processor in every second of the timing, starts a load of its own when fewer than four cores are busy, and fails the run when one second had fewer.

**Phase:** 2
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Motion and sound" and "Acceptance", `design/frames/`, `design/layout.json`.
**Job:** see at once what the hand did.
**Treatment:** the same pictures; only how much of them is drawn changes.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Corrected 2026-12-23 after the round, on measuring:** a flag or an opening counts from the first picture on the way from a covered look (at rest, below the pointer, pressed) to what stands there in the end; until then a square that was only let go could pass for it. A board over the limit is timed twice more and judged by all its times together, not by the best of three. The display itself has to be at 150 percent, because the SDK draws at its scale whatever a message says. A 95th percentile needs 20 times or more, and `percentile` refuses less: the first opening was timed 5 times a board, so its percentile was its worst time, and one of 153.8 ms on Easy failed the run of that morning however often the board was timed again. It is timed 20 times now, against the same limit. The percentile is also the 95th value of 100, as "95 of 100" says, where it was the 96th.

**Threat model:** Windows 11 on x64 through the pinned SDK, built on Windows and WSL with Python 3.14; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order, several before one paint; theme, contrast, text size, scale, activity and reduced motion change at any moment; a paint comes late, nested or for a part of the window; memory runs out at any allocation; the disk is full, the file is locked or its replacement fails while a move is saved; the computer is busy with other work; the measurement and the tests touch no file outside their own temporary profile.

**Build order:**

1. Measure from input to picture. Done when: `tools/measure_input.py` prints median, 95th percentile and worst for each input, board and shape, and refuses the build of `3eefee9`.
2. Find what differs from the last picture. Done when: every pixel that differs lies in the rectangles.
3. Draw only that. Done when: each partial picture equals a whole one and the limit holds.

- [x] Measure in `tools/measure_input.py`, on a private desktop at 150 percent with `LOCALAPPDATA` and `USERPROFILE` in a new temporary folder, on Easy, Medium, Hard and a kept Custom game of 40 by 24, both shapes: hover, press of a square, flag, opening in play and key, from the message to the end of the paint that shows what was asked for, told by the pixels of that very square or button: hovered, pressed, flagged, or further on the way to open than when released. The first opening of a fresh board is timed apart (**corrected 2026-12-23:** in two times of its own, see the items below). Done when: at least 100 of each are timed, an input that never shows is a failure and not left out, neither a square that is only let go nor a tick of the clock counts, a flag or an opening that is planted to show 60 ms after the release fails, and a planted wait of 60 ms in the paint, in the event and in the save each make it exit 1 by name; a game that lay in the real profile is untouched. Cheaper substitute: timing `view_draw` alone.
- [x] Time the first press, the deal and the picture after it apart, in `tools/measure_input.py`. Done when: 20 of each are timed on each board and shape; the press and the picture after the deal are held to 50 ms and the deal to 100, on Custom 2,000; a program with 60 ms planted in its first press fails by that name, and one with 60 ms planted between the deal and the picture by the other; and an end of the deal that lies outside of the release is a failure. Cheaper substitute: one limit for all three.
- [x] Show something of a wave in its first picture, in `motion_play` and `motion_share` of `src/motion.c`, as the item of §36 asks. Done when: `motion-tests` holds each square's turn and share to a formula of its own and fails when the wave starts at an empty origin; and the picture after the deal keeps its 50 ms beside four busy cores. Cheaper substitute: an allowance on the limit.
- [x] Take only what the design asks for as shown, in `tools/measure_input.py`. Done when: a hover, a press and a key count from the first picture that has the look of `design/SPEC.md` for it, on both shapes; `tests/test_measure_input.py` gives each look the pictures of all others, and each is refused; and a program that draws a pressed square for one below the pointer never shows a hover. Cheaper substitute: any picture that differs.
- [x] Say which program was timed: `handed` in `tools/ci_tests.py` and `--commit` in `tools/measure_input.py`. Done when: a test refuses a folder of another commit, a program with one byte changed, a folder without a manifest and a Build that is not green; and the tool prints the commit and the SHA-256 of what it started. Cheaper substitute: the folder of the last build.
- [x] Find what differs in `src/damage.c`. Done when: a test plays 1,000 random events of every kind on both shapes, light, dark and the four contrast themes, at 100, 125, 150 and 300 percent, and finds every pixel that differs between two whole pictures of a twin inside the rectangles; leaving out any one kept field fails it by name, and what is found is small: a hover no more than its two squares or buttons with their edges, a flag its square and the count, a second its digits, two changes far apart two rectangles (**corrected 2026-12-22:** more than 256 are one, not 16), an unchanged picture none, so that one which always names the whole window fails. Cheaper substitute: the bounding box of all.
- [x] Draw only those rectangles in `view_draw` of `src/window.c`, `surface_rows` of `src/surface.c`, `caption_draw` of `src/caption.c` and `board_draw` of `src/board_view.c`. Done when: over the same events each partial picture equals that of a twin which has caches of its own, the same clock and draws everything, with and without the backdrop; and pixels that a test spoilt outside the rectangles stay spoilt. Cheaper substitute: equal by eye.
- [x] Name the cases that chance can miss, in the same test. Done when: several events before one paint, rectangles that overlap, more than 256, none at all, scrolled content, the caption, a wave at each 16 ms, late by 100 ms and broken off, a win, a loss, the second that turns, reduced motion switched on in a wave, a move between scales, a larger and a smaller window and back, transparency and backdrop switched on and off on one buffer and in a wave, and a paint within a paint, made by a real nested call at the start, in the middle and at the end of the outer one, each give the twin's picture, and so does the partial paint after it. Cheaper substitute: more random events.
- [x] Keep the clockwork going when nothing differs, in `view_paint`. Done when: a test finds the next second, frame of a wave, long press, menu and settled resize asked for after a paint that drew nothing, and F2 held down draws nothing after its first press. Cheaper substitute: a timer that always runs.
- [x] Show again what changed outside a part that Windows asked for. Done when: a test uncovers one square in the middle of a wave and finds the whole window asked for once and the rest of the wave shown, the last frame included, and a refusal of that call closes the window with its error and leaves no old square standing. Cheaper substitute: waiting for the next frame.
- [x] Draw everything when the last picture cannot be trusted. Done when: the memory runs out at each allocation of a partial paint in turn and the same paint gives the twin's picture, that of the settled board where a fade had no room (`motion-tests sparing` still passes), and with no memory at all the window closes with its error as before. Cheaper substitute: trusting the buffer.
- [x] Show a save that fails. Done when: through the callbacks of `src/session.c`, with a locked file, a full disk, a replacement that Windows refuses and one that cannot be read back, after a flag and after a tick, the shown picture is the twin's, its notice and buttons are the ones written in the test for that failure, those after Retry, Play on, Escape and a refused close are right too, and after Retry a new session loads the last move. Cheaper substitute: the picture of the square alone.
- [x] Keep the limit in `tests/test_window.py`. Done when: the 95th percentile of hover, press, flag, opening and key is under 50 ms at 150 percent on every board and shape of the first item with sounds on and four busy cores beside it, and the build of `3eefee9` fails. Cheaper substitute: an idle computer.
- [x] Repair in the SDK what of the time is its own, if the limit needs it: `python3 ../SDK/tools/contribute.py start`, the repair with its test there, `finish <folder>`, then the new pin here (**corrected 2026-12-22:** the limit holds on the pinned commit without one, so none is owed). Done when: the parts of a paint are measured in `docs/performance.md`, and the limit of the item before holds on the pinned commit; an owner in the SDK's plan does not count for it. Cheaper substitute: a cache here that hides it.
- [x] Commit: `window: redraw only what changed`

**Test checkpoint:** `python3 tools/ci_tests.py of <commit>` finds the build of the commit green, whose Windows jobs run `damage-tests`, `session-tests` and `motion-tests`; `python3 tools/measure_input.py --commit <commit> --busy 4 --sounds` exits 0 on each board at 150 percent with four busy cores in every second, on the program of that very build, which no machine of GitHub can tell; and the new tests fail when their production change is reverted. **Corrected 2026-12-23:** it named `python3 ../SDK/tools/prove.py .`, which the SDK keeps for when GitHub cannot answer. Since §33 GitHub runs the same tests on Windows with each push, so that tool was not run for this section.

> **Verified:** 2026-12-25 | §29 | 9cd790c828d80f5c371751f90bc14075986707ed
> **Review:** `docs/reviews/d01-t01-s29.json`

## 30. Speed and resource limits

> **Started:** 2026-12-23T13:32Z

**Corrected 2026-12-23:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-23T13:32:30Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s30-chain1.md`.

Operator, 2026-12-22: "Speed tests and low resource usage tests should be build into all Impossible repos." It follows a Calculator whose keys lit up late, while every test was green.

Impossible SDK owns the check (its D01 T01 §25), its program builder runs it, and it reads the limits from `app.json`. This section sets the limits of this program and keeps them in every build. §29 makes the program fast enough and has its own measurement until then; the SDK's takes its place here. If the pinned SDK has no such check yet, move the pin; if no SDK commit has it, ask `impossible/apps` and go on with the next row.

| Limit | At most | Held by |
| --- | --- | --- |
| Hover, press or key to picture, as the window opens | 50 ms | the SDK's check |
| First picture as the program opens a fresh game, and 10 idle seconds | 500 ms, 10 ms of processor time | the SDK's check |
| Hover, press, flag, opening and key, on every board and shape | 50 ms in 95 of 100 | §29's |
| Start to first picture, with a kept Hard game | 300 ms, and 300 of processor time | the game's |
| Work in 10 seconds while nothing can happen, in five states | no wake-up, no picture | the game's |
| Work in 10 seconds of play with the clock | 15 pictures, 50 ms of processor time | the game's |
| More with every 900 further times of one act | 256 KB, 4 handles, no object | the game's |
| Private memory, as the window opens and with the kept game | 13332 and 16600 KB | the SDK's, the game's |
| Size of `Minesweeper.exe` | 2301 KB | the SDK's check |

**Corrected 2026-12-23, on building the measurements:** the SDK's check, `tools/program_limits.py`, measures the window as it opens and has no way to name another view, so `app.json` cannot hold the heaviest one. What only the game knows is measured by a tool of its own, `tools/measure_use.py`, with the SDK's instrument on a private desktop: a kept Hard game on hexagons, each thing that a player does again and again, and rest in each state. It took 190 ms and 170 of processor time to the first picture, 15064 KB, no wake-up at rest, and 12 pictures with 21 ms of processor time in 10 seconds of the clock. The table says who holds each number; before, it had one column and one tool. The processor time of the clock was "as measured plus a tenth" and is 50 ms, because the same work takes twice as long on a computer whose processors are shared. Memory was to be "what it was after the first 100", which no heap keeps to the byte: 256 KB and 4 handles are what the SDK holds every program to.

**A start is timed from a folder of Windows.** From the disk of WSL the same start takes 0.6 to 1.4 seconds, because Windows loads the program over a network path there, which no player does. Where the time is over its limit and a thread that is ready waits more than 10 ms for a processor, the answer is "not measured" with exit code 2, as the SDK has it, and not a fault; the processor time is judged always.

**How growth is counted:** 100 times come first. A series is the next 900 times, and its growth is what is used after it less what was used before it. Two series in a row within the limits end the count as a pass. Otherwise another follows, up to eight, 7,300 times in all, and the act fails. A store that fills up once has two quiet series after it; a leak has none. One quiet series is not enough: Windows lets go of some six handles of its own once in a run, seen with and without a leak, and that hides a slow one. A shorter series has a smaller limit in the same proportion, so 100 times may leave 28 KB and no handle. `tests/test_use.py` uses series of 100 on GitHub, so one handle in 50 flags, which is 18 in 900, fails there too, and series of 20 for the larger faults.

**What a time says:** the SDK's check takes 40 answers of each input and holds their median, in the best of three rounds, to 50 ms; §29's takes 100 on each board and shape and holds the 95th percentile. The SDK counts an input that nothing answers as one that the program does not know, and passes it; this program knows all three, so `tests/test_use.py` asks for answers to each. The SDK tries up to 120 times for its 40 answers, so their count says nothing of how many were missed. That every input is answered is held by the acts of the game's own tool, each time.

**On GitHub no display is at 150 percent,** so §29's times stay an obligation of the full test run on a computer of our own, before each stamp that changes `src/`. What makes them, the number of pixels that a hover, a press and a turn from keys to pointer draw again, does not depend on a display or a load: `damage-tests little` holds it to four squares on each level and shape, and runs on GitHub with each push.

**Corrected 2026-12-23 after the plan review:** the game that is measured proves that it is the kept one, each state of rest is confirmed from outside after its 10 seconds, an input without an answer fails, what cannot be measured is told apart from what is wrong, and the profile of the player is behind a second one that has to be untouched.

**Corrected 2026-12-23 after the second plan review:** each act is told by two halves, and each half has to show at each time, in the part of the picture where it shows best or in the byte of the saved game that it changes. A share of changed pixels alone took a notice of a failed save for the act. When a half does not show, the tool sets a flag: a flag that shows and is not saved means that the game cannot be saved, and the act is not measured; anything else is a fault of the program. Two games at once each keep their own, and the second profile holds a real game of another size, so a window that reads it is told by its size.

**GitHub held none of it:** the workflow builds with `--no-test`, which leaves the SDK's check out. `--only-limits` runs it on what is built.

**Phase:** 2
**Needs:** windows-host, display-session, limits
**Surface:** no
**Threat model:** Windows 11 on x64 through the pinned SDK, started from Windows and from WSL with Python 3.14, on a private desktop and on GitHub's machines; the computer is busy with other builds, so counts of work decide where a time would blur; the temporary folder cannot be made or written, the disk is full, or another program holds the game's file, which is not measured and never a pass; two runs at once, each with a folder of its own; the profile of the player is neither read nor written; input comes from the check alone and nothing comes from outside.

**Build order:**

1. Measure this program with the SDK's check and with the game's own. Done when: each limit has a number beside it.
2. Repair what is over its limit. Done when: the check passes.
3. Keep it in the build and in CI. Done when: a planted slow draw fails both.

- [x] Write the limits of the SDK in `app.json` and those of the game in `tools/measure_use.py`, each once. Done when: the build stops when one of `app.json` is missing, and each of the game's fails by name when it is set below what was measured. Cheaper substitute: numbers in a document.
- [x] Repeat what a player does 1,000 times: hover and press, flag, question mark and none, open and start again, hint, menus, dialogs, pause and a change of theme. Done when: `tools/measure_use.py --times 1000` finds each act within the limits of growth after the first 100 and sees both halves of it each time; a test build that leaks a picture of a few squares with each input fails by the name of each act, one that keeps a file open in every 50 flags fails, one that fills a store once passes; one that answers no input, one that stops after a while though its window draws again, and one that misses one input in eleven fail by the name of each act; and one whose disk is full, whose file Windows does not replace or whose file another holds ends with "NOT MEASURED" and exit code 2 in the middle of an act. Cheaper substitute: hovers alone.
- [x] Rest when nothing happens, in `view_paint` of `src/window.c`. Done when: `tools/measure_use.py --only rest` counts no switch to a thread that runs the program's own code and no picture in 10 seconds before the first move, in a pause, after the end of a game, minimised and locked, and 9 to 15 pictures in play with the clock; after its 10 seconds each state is confirmed from outside: the file says fresh, in play or lost, the window is minimised, a locked one ignores a key, and a square, Resume, F2, restoring, unlocking and a pause each change the picture; a build that answers no input fails in every state. Cheaper substitute: a slower timer.
- [x] Hold the start and the memory at the heaviest view, a kept Hard game on hexagons, in `tools/measure_use.py`. Done when: `--only start` passes on a real window beside other builds, the window is shown to have the kept game by a flag that is the one square its file then has changed, a build that loses the kept game fails, processor time is judged whatever the load, and a time over its limit on a computer that is too busy, a program that does not open and a folder that cannot be made end with "NOT MEASURED" and exit code 2. A test without a window holds the verdict for a slow start with a processor to spare, one without, and too much processor time in both. Cheaper substitute: an empty window.
- [x] Prove the checks with `tests/limits_fault.c`, the real program with one fault that its argument names, which `CMakeLists.txt` builds as an aid that is not shipped. Done when: `tests/test_use.py` sees a draw that takes 60 ms longer refused by the SDK's check, and a timer that never stops, a leaked picture and a leaked file each refused by name by the game's, the real program pass both and answer hover, press and key where a deaf one answers none, a build that reads the game of the second profile fails, that profile is left as it was, and two games at once each save their own. Cheaper substitute: a check that only prints.
- [x] Hold the limits on GitHub too, in `.github/workflows/build.yml`: `app_build.py . --only-limits` after the Windows build, and the tests of the game's limits as the part `use` of `tools/ci_tests.py`. Done when: a run of `main` is green with both under 20 minutes, and a proof branch whose program draws 60 ms longer is red in the step of the limits. Cheaper substitute: a limit that holds on this computer alone.
- [x] Say in `docs/performance.md` what each tool holds and what was measured, with its command. Done when: every limit is named once in the table of tools, `tests/test_guide.py` holds the commands of that page and of `docs/building.md` to the options that each tool takes and fails for one that it does not, and `tests/test_use.py` starts the commands of the game's limits. Cheaper substitute: two documents that disagree. (**Corrected 2026-12-23:** this item was to take out `tools/measure_input.py` where the SDK's check measures the same. It does not: the SDK times the window as it opens, and only §29's tool knows a flag, an opening and each board.)
- [x] Commit: `tests: limits on speed and resources`

**Test checkpoint:** `python3 ../SDK/tools/app_build.py . --only-limits`, `python3 tools/measure_use.py` and `python3 -m unittest tests.test_use` each exit 0 on the build of the commit; the last one plants the faults and sees each refused by name.

> **Verified:** 2026-12-26 | §30 | 82e547f0b477732de858542a5a635898850b8a25
> **Review:** `docs/reviews/d01-t01-s30.json`

## 31. README, banner and pictures

> **Started:** 2026-12-24T02:32Z

**Corrected 2026-12-24:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-24T02:28Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s31-chain1.md`.

Operator, 2026-12-22 20:53: "For Sudoku, Minesweeper, Calculator, and Screensavers, give their repos the premium treatment like SDK, Fonts, Brand, and OS. Update the README, add branding, add badges, add screenshots, complete the docs, etc." and "For all of this, implement drift detection and automatic repair."

The README of today says that the board is still in development, which has not been true since §11. It gets the form of `../SDK/README.md`: banner for light and dark, badges, links to Impossible OS, SDK, Fonts, Brand and the programs that are public, status, pictures, what works today, build, docs and licence. It says in its first lines that there is no release yet.

**Corrected 2026-12-23:** the SDK is building the tool for this (`tools/program_pages.py`, SDK D01 T01 §26 and §27): it writes the head, status, pictures and licence of a README from `app.json`, takes the pictures from the program's capture build and checks both with every build. So this section waits for it (`readme-kit`) and writes what only this program knows, in place of `tools/make_pictures.py` and most of `tools/check_readme.py`. The reasons not to build them here: two tools for one README would say different things, and the SDK's stops the build of a program whose README is not its own.

**Corrected 2026-12-24:** the kit is there with the pin `8a4589b7`. It names the capture build `Minesweeper-capture.exe` (`<name>-capture`) and asks it for `--scale 200`, which `src/capture.c` does not know yet. `address` in `page` of `app.json` stays null until §34 has a site that answers, so the README has no link to a site that is not there. What the program cannot do yet is named in the README: a Custom board (§17), a larger view (§24) and a screen reader (§25); each of these sections takes its line out when it ships. The words that say what a page promises are held by a test: `tests/test_readme.py` names a test line for each highlight.

**Requests, 2026-12-24:** this section answers two requests on Heliograph, both taken by this repository. `1798015428811629-31cdd2` (`impossible/apps`): the speed and the limits came with the pin 8a4589b7; its pages are this section, §34 and §35, and the rows of `family_sync.py status` are looked at here before it is closed. `1797984485173521-6136c2` (`impossible/brand`): the redrawn banners and the social preview of Impossible Brand 56f9265, answered with the commit that takes them in.

**Phase:** 2
**Needs:** windows-host, readme-kit
**Surface:** no
**Threat model:** Python 3.14 on Windows and WSL, one writer; the pictures come from the program's own capture build, never from the network; a link can be dead and a badge can be down at any moment; the README is read by people and by GitHub alone; no private path, name or address is written into it. **Corrected 2026-12-24 after the plan review:** the disk can be full, a file can be held by another program or refuse to be replaced, and the making of the pictures can end after some of them: that is told, `check` names what is left old, and making them again gives all twelve and leaves the words of the README as they were.

**Build order:**

1. Give the capture build its name and `--scale`, and write the facts in `app.json`. Done when: `app_json.check` of the kit accepts the file; its whole check of the pages wants the pictures and comes after step 2 (**corrected 2026-12-24 after the second plan review**).
2. Make the pictures and take in the banner. Done when: both are there in both themes.
3. Write the rest of the README. Done when: its check passes and finds each planted fault.

- [x] Make the pictures of the program with `tools/program_pages.py screenshots` of the SDK, as `page` of `app.json` names them, from a capture build with the name, the options and the empty profile that the kit asks for: a Medium board in play, hexagons, practice with a hint, a finished game, statistics and settings, each light and dark. Done when: two runs give the same bytes and the kit's `check` fails on a picture that is missing, changed or older than what the program draws. **Corrected 2026-12-24:** the names are `medium`, `hexagon-tiles`, `practice-hint`, `cleared`, `statistics` and `settings`, all scenes of `src/capture.c`, drawn at 200 percent. A change of the look makes them old on purpose, and the message of `tests/test_readme.py` names the command that takes them again. **Corrected 2026-12-24 after the plan review:** the target in `CMakeLists.txt`, `tools/check_native.py`, `docs/building.md`, `tests/test_guide.py` and `tests/test_window.py` take the new name together. A call without `--scale` draws as before, byte for byte as with `--scale 100`; 200 is twice as wide and high, and another size is refused. `tests/test_readme.py` names all six scenes in both themes itself, and holds for each what its `layout.json` shows and what its text says, so that a scene left out and two texts exchanged each fail. **Corrected 2026-12-24 after the second plan review:** the SDK beside this repository can be newer than the pin, so `tools/readme_kit.py` here (first planned as `tools/pages.py`, a name that a module of the SDK has) runs `program_pages.py` of the very commit in `sdk.json`, for making and for checking, and refuses when that one is not there. Cheaper substitute: the frames of `design/`.
- [x] Ask Brand for `identity/banner-light.png` and `identity/banner-dark.png` in the family's style, from this program's icon and a real board, and take them in. Done when: both are there with their source named in `identity/README.md`. **Corrected 2026-12-24:** Brand has made them, with the social preview: `identity/programs/minesweeper/` at `56f92653eeea5dfea6bc304ca1e73db1418d3d8c`. Done when: all three have the SHA-256 of request `1797984485173521-6136c2`, and Brand has our commit. The social preview is set by the owner by hand in the settings on GitHub. Cheaper substitute: a picture of the window as a banner.
- [x] Write `README.md`: what the game is and why no board needs a guess, what works today, what is not there yet, how to build and test it, where the docs are and the licence. The parts that the kit writes stand between its marks. Done when: every feature named is one a test proves, each picture has a text for those who cannot see it, and no sentence speaks of a release. **Corrected 2026-12-24 after the plan review:** the kit's own status says that there is no release yet, and that stays; the words outside its marks may neither claim a release nor offer a download. `tests/test_readme.py` holds each highlight, word for word, against the test that runs it: the name of a test that is there, the file of its checks and the lines in it. A highlight that is reworded has to be looked at again. The three things that are missing stand in the README for as long as the rows of §17, §24 and §25 are open, and no longer. **Corrected 2026-12-24 after the second plan review:** the kit's commands for the build also run the tests, which want more than Python. The words after them say so, name `--no-test` for a build alone and link to the list in `docs/building.md`. The commands are run once in a new folder on Windows and in WSL, and the tools of the page once with Python 3.12, the oldest that the README names. **Done 2026-12-24:** the command of the README, `--no-test`, ended 0 in a new clone in WSL and in one on Windows from PowerShell, and each had `Minesweeper.exe`. Cheaper substitute: a list of features from the plan.
- [x] Show badges for the build of §33, the licence, C23, Windows x64 and Impossible OS. Done when: each badge links to what it claims, and the build badge shows the state of `main`. **Corrected 2026-12-24 after the plan review:** the kit writes four of them; the one of C23 stands below "How is it built and tested?", outside of the kit's marks, links to `include/impossible/base.h` of the SDK, and a README without it or with another address fails. Cheaper substitute: a badge that is always green.
- [x] Set the description and topics of the repository on GitHub from `app.json`. Done when: the kit's `check --live` reads the same words back; the address of the site is set by §34, once it answers. **Corrected 2026-12-24 after the plan review:** `repository` has to be `https://github.com/rizonesoft/Minesweeper`; null or another one fails in `tests/test_readme.py`, and so do words on GitHub that differ and a GitHub that does not answer, each by its own message. Cheaper substitute: typing them once.
- [x] Check in `tests/test_readme.py` what the kit does not. Done when: with the kit's `check`, a file that is linked and missing, a heading that is linked and gone, a picture without a text, a version other than that of `app.json`, a program linked that is not public and a claim of a release each fail by name. **Corrected 2026-12-24 after the plan review:** a picture that is cut short, a replacement that Windows refuses and a stop between the pictures and their record are played as well (**corrected after the second plan review:** `check` takes a picture that is right although its record is old, so `screenshots --check` finds the record; making them again gives the record, the twelve pictures and the same words in the README). Cheaper substitute: a look.
- [x] Commit: `docs: README, banner and pictures`

**Test checkpoint:** `python3 tools/readme_kit.py check --live`, which runs the kit of the pinned SDK and reads the description and topics back from GitHub, and `python3 -m unittest tests.test_readme` exit 0, and the last plants each fault.

> **Verified:** 2026-12-25 | §31 | e6c92eb5f7e4fe29b7cb1e109d26b6932e480193
> **Review:** `docs/reviews/d01-t01-s31.json`

## 32. User guide

> **Started:** 2026-12-23T06:13:08Z
> **Duration:** 2 h 40 min

The program explains its rules in its own Help. What a person looks for outside it is nowhere: every key, every setting, where the files are and how to get rid of them.

**Corrected 2026-12-23 before the plan review:** four facts of the first draft did not hold.

- Keys are handled in `src/dialog.c` and `src/session.c` too, not only in `src/play.c`, `src/menus.c` and `src/window.c`. Up, Down, Home, End, Enter, Space and Escape within a menu are the SDK's (`im_menu_input`), so no source here names them; the test holds a list of those seven and `menu-tests.exe` proves that they work.
- No notice says "Not saved". `present` in `src/session.c` has five: "Damaged save", "Close without retrying?", "Cannot open this game", "Save unconfirmed" and "Game not saved".
- The first settings stand twice, in `view_init` of `src/window.c` and in `file_load` of `src/store_file.c`. The test reads both and fails when they differ.
- Larger text in Windows enlarges the title bar alone. The guide says so and names no more. Zoom does not exist before §24, sounds not before §22, a screen reader not before §25: the guide says of each that it is not there yet, and each of these sections changes its page.

**Corrected 2026-12-23 after the plan review:** what the test holds, page by page.

- **Rows and not names.** `tests/test_guide.py` holds each row of the tables of `keys.md` whole: the keys with Ctrl, Alt or Shift, the place, when it works and what it does, and beside it the line of the source that does it and the test program and part that proves it. The page has exactly these rows in this order. So Undo without its Ctrl, the theme list without its Alt and F with the action of another place each fail.
- **Six sources.** `settings_input` in `src/settings.c` acts on Tab, Shift+Tab, Escape, Enter and Space, so the scan has six sources: `play.c`, `menus.c`, `window.c`, `dialog.c`, `session.c` and `settings.c`. The scan finds a key that no row names; the rows find a wrong word about a key that is there.
- **Pointer, touch and pen** are rows as well, held to `play_down`, `play_combine`, `play_hold` and `play_up`: left, right, middle, both buttons, double click, long press of `HOLD_MS`, barrel button, letting go elsewhere, and that a second button on another square cancels.
- **Notices** are a table: notice, what happened, each button that it has with what it does, Escape. The buttons are Retry, Continue, Go back, Close anyway, Close, Check again and Play on, the last from `src/window.c`. The page says of Play on that the moves are kept only in the open window until a save succeeds, and of Close and Close anyway that moves since the last save are lost.
- **Reset…** clears the four rows of the shape in play, asks first, and Cancel keeps them. The page says that the other shape, the game and the settings stay. The test holds that sentence to `game_forget` and the two texts of `src/dialog.c`.
- **Custom boards** cannot be started yet: §17 owns the dialog and the offer with fewer mines, and changes the page when it ships. The page says that they are not there yet.
- **Accessibility** claims stand in a table with the test program and the function that holds each. The test finds the function defined and called in that program, with a check of the claim's own words in it (a pattern beside the row), and `python3 -m unittest tests.test_window` runs those programs. A row without its function, or a function that is no longer called or no longer checks it, fails.
- **Network:** the page says what can be proved: the program has no function of Windows for a network, because the build refuses every function outside tier 1, and it has no account, no update check and no telemetry. The test holds the tier of `Minesweeper` in `CMakeLists.txt`; `tools/app_build.py` of the SDK checks the program's imports in each build, not this test, so this one needs no built program.
- **Private data:** the test refuses the private paths, an address with an at sign, a computer or user name of the one who builds (`getpass`, `socket`), and I read each page whole before the commit.
- **What the threat model means by "nothing outside the repository is opened":** `tests/test_guide.py`. The commands of `docs/building.md`, which a person runs, use the SDK beside the repository and the build folder.
- **Links:** each link of the guide's index and pages leads to a tracked file and, with `#`, to a heading of it. A missing one, one to another page's name and one out of `docs/` each fail.

**Phase:** 2
**Needs:** windows-host
**Surface:** no
**Threat model:** Python 3.14 on Windows and WSL, one writer; the guide is text and the test reads it beside the sources; nothing outside the repository is opened; no private path, name or address is written into it.

**How the test reads the program:** `tests/test_guide.py` takes each comparison (and each `switch` of `settings_input`) of `k`, `key`, `event->key` and `input->key` with a name, a letter or a number, each `case` of `destination` and each range of names in the six sources, and turns it into the name that the guide uses ("Page Up"). A comparison that it cannot name is a failure, so a new key cannot pass unseen. A table row of `keys.md` holds its keys in backticks, and a key there that no source has is a failure too. Labels, captions, first values, notices, levels and rules are read from the string literals of their sources, and each has to stand in its page word for word. A source without a single match is a failure, so a renamed function cannot empty the test.

**Build order:**

1. Write `tests/test_guide.py`. Done when: it fails for want of the pages.
2. Write the pages of what the program does today. Done when: the test passes and each is linked from `docs/guide/README.md`.
3. Plant each fault of the checkpoint. Done when: each fails by name.

- [x] Write `docs/guide/playing.md`: levels, squares and hexagons, opening, flags, question marks, opening around a number, pausing, practice with hints and Undo, and why no board needs a guess. Done when: the test finds each sentence of `rules` and `moves` in `src/reading.c` and the three rows of levels in `src/menus.c` word for word, and the page says what the clock counts, what a loss shows, what practice leaves out of the statistics and that Custom boards are not there yet. Cheaper substitute: a link to the rules elsewhere.
- [x] Write `docs/guide/keys.md`: each key, mouse button, touch and pen gesture and what it does on the board, in menus and in dialogs. Done when: a test reads the keys that `src/play.c`, `src/menus.c`, `src/window.c`, `src/dialog.c`, `src/session.c` and `src/settings.c` act on and finds each in a row, and the page has the rows of the test word for word; a key planted in a source, one taken out of the page, one that only the page has, a lost Ctrl and an exchanged action each fail by name. Cheaper substitute: the keys one remembers.
- [x] Write `docs/guide/settings.md`: each setting, what it is at first, and what clearing the statistics does. Done when: a test finds each title, caption, theme name and first value of `src/settings.c`, `view_init` and `file_load`, and a changed first value, a new card and an omitted one each fail; a wrong scope of `Reset…` fails. Cheaper substitute: a picture of the dialog.
- [x] Write `docs/guide/files.md`: where the game, the settings and the statistics are, what each holds, that nothing leaves the computer, what each notice means and what to do, and how to remove it all. Done when: the test finds the folder and file names that `src/store_file.c` uses, each notice, reason and button of `src/session.c` with what it does, and a page without Play on or with two buttons exchanged fails; the page says that deleting the folder with the program closed removes everything. Cheaper substitute: "in your profile".
- [x] Write `docs/guide/accessibility.md`: keyboard, contrast themes, text size, reduced motion and scale, that larger text changes the title bar alone, and that the screen reader waits for §25. Done when: each claim stands in a table beside the test that holds it, and `tests/test_guide.py` finds that test called and its check in it; a false claim and a removed check each fail. Cheaper substitute: a promise.
- [x] Write `docs/building.md`: the tools, the pinned SDK, build, tests and capture on Windows and WSL. Done when: its commands, run as written in a fresh clone in a new folder with a clone of the SDK beside it, build the program, run the quick tests that the page names and capture one frame with its layout, in WSL and in PowerShell each; the whole suite, which needs a screen at 150 percent for one test and about an hour, is run in WSL; the test finds each file and option that a command names. Cheaper substitute: the commands of this computer.
- [x] Commit: `docs: user guide`

**Test checkpoint:** `python3 -m unittest tests.test_guide` exits 0 and fails by name with a key, a setting, a notice, a rule or a file name taken out of the guide, with a key planted in each of the six sources, with a lost Ctrl or Alt, an exchanged action, an exchanged button of a notice and a wrong scope of `Reset…`, with a first value changed in one of its two places, with a check of an accessibility claim removed, with a broken link, and with a private path (`/home/`, `/mnt/`, `C:\Users\`) or an address written into a page.

> **Verified:** 2026-12-23 | §32 | 5db5fe34c2ff3cc746b6361161f792943b5ce623
> **Review:** `docs/reviews/d01-t01-s32.json`

## 33. Build and tests on GitHub

> **Started:** 2026-12-23T06:33Z
> **Duration:** 2 h 40 min

**Corrected 2026-12-23:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-23T06:33:29Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s33-chain1.md`.

GitHub checks the form of each commit and nothing else: no build and no test runs there, so a break shows only on the computer that made it, and a badge would have nothing to show.

**Corrected 2026-12-23 before the plan review:** what is there today and what follows from it.

- 65 tests in 9 files of `tests/`, about 40 minutes on a quiet computer here. One Windows machine cannot run them in 20 minutes, so the build is made once and handed to several machines that test it at the same time.
- A hosted Linux machine runs no Windows program, and a hosted Windows machine is no WSL. `test_square_frames`, `test_header` and `test_native_regions` of `tests/test_window.py` and the thirteen tests of `tests/test_check_native.py` are marked for WSL alone. The comparator itself has no such need, because `tools/windows_capture.py` of the SDK runs in Windows too, so they run there once the marks are gone and what is Unix in them is not.
- `test_input_is_seen_at_once` needs a display at 150 percent, and a hosted one is at 100. It is named as not run there. §30 gives GitHub its own limits of speed.
- `test_sdk_faults` builds the fault program in a folder of its own with the CMake of the build before it. Nothing in that needs WSL, so its mark goes too and the machine that runs it has the tools of the SDK.
- `test_page_advances` compares the widths that `appearance-tests.exe` prints with those of Chromium on Linux. The Windows build prints them once into `appearance.txt`, and the Linux machine measures against that file (`IMPOSSIBLE_APPEARANCE`). The other tests of the class run in Windows.
- `tests/caption_guest.py` moves the real pointer and belongs to a guest. It is no test of `tests/` and stays out.

**How the tests are divided:** `tools/ci_tests.py` says for each test on which systems it runs: Windows, unless its table `LINUX` names it for Linux as well or, for `test_page_advances`, instead. The Windows tests are divided into parts by name, and the last part takes every test that no other names, so a new test runs without an edit. Each part writes a report: system, part, commit, and each test with run, failed or skipped and the reason. The last job, `sum`, runs always. It wants a success of every job before it and one whole report of every part, and compares the reports with what `unittest` discovers for each system: a missing, doubled or unexpected test, a failure, and a skip that `NOT_THERE` does not name with that reason each turn it red with the name of the test and of the job.

**A reason that is no longer true:** `test_input_is_seen_at_once` skips on GitHub alone, and only after it has measured that the display is not at 150 percent. On a display that is, it runs, and `sum` then says that `NOT_THERE` is old.

**One build:** the Windows build writes `manifest.json` with the commit of the repository, the SDK commit and the SHA-256 of every file that it hands on. Each part checks the commit and every hash before its first test, and refuses a missing, changed or additional program.

**Which SDK:** `python3 tools/ci_tests.py sdk` reads `sdk.json`, wants exactly 40 hexadecimal digits before it fetches, fetches from `https://github.com/rizonesoft/ImpossibleSDK.git` alone, and then wants that the commit is there, that it is checked out, and that it is on that repository's `main`: GitHub also hands out the commits of forks by their number.

**What is kept between runs:** the tools of the SDK (`IMPOSSIBLE_TOOLS`), under a key of the pinned SDK commit and the system. Another pin has another key and builds anew. GitHub keeps what a pull request or another branch stores out of reach of `main`, and after each restore `tools/bootstrap.py --check` of the SDK compares every tool with its hash. The build of the program is never kept.

**Corrected 2026-12-23 after the second plan review:**

- **A green pull request is no approval.** A pull request can replace the workflow, the script and its test, and GitHub then runs what it brought. The word that counts is that of `python3 tools/ci_tests.py of <commit>`, run from a checkout of `main`: it takes the jobs that have to be there from `main`, and exits 1 with the names of the files when the commit differs from `main` in `.github/`, `tools/ci_tests.py`, `tests/test_ci.py` or `sdk.json`, until a person has read them and says so with `--read`. A test makes such a commit, with every check taken out, and wants the refusal.
- **`of <commit>`** takes the newest run of `build.yml` for exactly that commit and the newest attempt of it. It exits 1 for a run that failed, was cancelled, skipped or timed out, for a missing or skipped job, for an older success behind a newer failure, and for an answer about another commit; it exits 3 for a run that is still going, no run, half an answer or none from GitHub. Each is a test with a made-up answer, and the four red runs are asked for with it as well.
- **The tools after a restore** are checked with `tools/bootstrap.py --check --no-checkout` of the pinned SDK. Then the build itself brings the source trees into the SDK's folder. A run that finds the store filled has to be green on both systems.
- **Every way to fail counts:** a part reads the result of `unittest` itself, so that a failed or broken subtest, a fault in `setUpClass` or in a module that cannot be imported, an expected failure and an unexpected success each make the part and `sum` red. `tests/test_ci.py` runs small test files of each kind through a real part.
- **The skip for the display** is decided by one function that is given the scale and whether this is GitHub. It is tested at 100 and at 150 percent, outside GitHub, where nothing is skipped, and with a scale that cannot be read, which fails.
- **The fault program on another machine:** its paths come from the build's `CMakeCache.txt`. The manifest has the folders of the repository, the SDK and the tools, every machine of the workflow uses the same three, and a part that stands in others refuses before its first test and names both.
- **The manifest** covers the SDK commit, the three folders, every program, `appearance.txt` and `CMakeCache.txt`. A manifest that is missing, cut short or without one of these, another SDK commit, and a missing or changed file of any kind are refused before anything is read.
- **What has to run on Linux too** stands by name in `tests/test_ci.py`, apart from the table of the script: `tests.test_guide`, `tests.test_ci`, `tests.test_check_design`, `tests.test_check_native`, `tests.test_measure_input` and `tests.test_sdk_ready` on both, `test_page_advances` on Linux alone.
- **Triggers:** `push` to `main` and `proof/**`, and `pull_request`. The proofs are pushes to `proof/...`, and `sum` itself has to end as failed in each. A fork gets the same `pull_request` run with less, so the pull request from a branch of this repository is run and followed by a second commit. The one account that there is cannot fork its own repository: that a real fork runs is not proven here, and the record says so.
- **YAML** is read with `PyYAML`, at the version that `tools/ci-requirements.txt` names together with Pillow, NumPy and Playwright. The workflow installs from that file, `docs/building.md` says how, and the test fails with that sentence when the module is missing instead of skipping. It is run once in a new virtual environment that has the file alone.

**Phase:** 2
**Needs:** windows-host
**Surface:** no
**Threat model:** GitHub's Windows and Linux machines and Python 3.14; no second writer, since each run has its own machines and only reads the repository; a machine can die, run out of time or disk, or leave a report or a build half written; a pull request from a stranger can change every file of the repository, runs with a token that can only read, sees no secret and cannot fill what runs of `main` read back; the names and texts of a pull request never become part of a command; actions are pinned by commit; the SDK is fetched from its own repository at the commit of `sdk.json`, which has to be 40 hexadecimal digits, and nothing else; the machine is slow and shared.

**Build order:**

1. Run the tests that were for WSL alone in Windows too. Done when: they pass here from both.
2. Write `tools/ci_tests.py` and `tests/test_ci.py`. Done when: a test that no part ran fails the sum.
3. Write `.github/workflows/build.yml`. Done when: a push to `main` is green.
4. Prove that it can be red. Done when: a planted fault in each kind of job is.

- [x] Let `tests/test_check_native.py`, `test_sdk_faults` and the three comparisons of `tests/test_window.py` run in Windows, not in WSL alone, and `test_page_advances` from `IMPOSSIBLE_APPEARANCE`. Done when: each passes in WSL here and on its machine at GitHub, and of the marks for a system only that of `test_page_advances` is left. Cheaper substitute: a longer list of tests that are not run.
- [x] Divide the tests in `tools/ci_tests.py` as "How the tests are divided", "A reason that is no longer true" and "One build" say. Done when: `tests/test_ci.py` proves with made-up reports that each of these fails the sum by name: a test missing on one of its two systems, one that ran twice, an unexpected one, one that failed, one skipped without a reason or with another, a reason whose test ran, a report that is missing, cut short or of another commit, and a job that failed, was cancelled or was left out; and that a part refuses a build with a missing, a changed and an additional program and one of another commit. Cheaper substitute: `unittest discover` in one job.
- [x] Fetch the SDK as "Which SDK" says. Done when: `tests/test_ci.py` refuses 39 and 41 digits, other letters and a list before any fetch, and, with repositories made for the test, a full number that is not there, one that is on no `main`, and a folder that is checked out at another commit. Cheaper substitute: `actions/checkout` with the number.
- [x] Build on Windows and on Linux with the SDK at the commit of `sdk.json` in `.github/workflows/build.yml`. Done when: both make `Minesweeper.exe`, and the log of each has its size, its SHA-256 and the SDK commit that was checked out. Cheaper substitute: the newest SDK.
- [x] Run it for every push to `main` and every pull request, from a fork too and again with each new commit of it (`push`, `pull_request`). Done when: a run for a push and one for a pull request each end with a `sum` that names every test of both systems, `test_sdk_faults` and `test_page_advances` among those that ran, and a second commit to the pull request starts a second run. Cheaper substitute: the engine alone.
- [x] Keep it under 20 minutes, with the tools of the SDK kept between runs by its commit. Done when: three runs in a row take less from start to end, a run with another pin does not find what was kept, `gh cache list` shows what the pull request stored under its own ref alone, and each job stops by itself after 30 minutes. Cheaper substitute: fewer tests.
- [x] Give strangers nothing: reading alone, actions pinned by commit, no secret, no value of a pull request in a command. Done when: `tests/test_ci.py` reads `build.yml` as YAML and refuses, each planted and by name: no `permissions` at the top or any but `contents: read` there or in a job, an action whose version is not 40 hexadecimal digits, `secrets` anywhere, a trigger other than `push`, `pull_request` and `workflow_dispatch`, any `${{ }}` within a `run` (values come through `env`), a value of the event, of a branch name or of a pull request in `env`, a `continue-on-error`, a store under a key without the pin or with `restore-keys`, a restored store without the check after it, and a job that `sum` does not wait for. Cheaper substitute: the defaults.
- [x] Prove it at GitHub on a branch `proof/...`. Done when: a test that fails, a source that does not compile, a test left out of every part and a job that is stopped by its time each turn the run red by the job that they concern and by `sum`, the four runs are linked in the record with their commits, and the branch is deleted. Cheaper substitute: a green run.
- [x] Say in `docs/building.md` what GitHub runs and what it does not. Done when: `tests/test_guide.py` holds each name of `NOT_THERE` with its reason, how to run it here, and the names of the workflow's jobs with their systems in the page, read from the two files. Cheaper substitute: silence.
- [x] Commit: `ci: build and test every push`

**Test checkpoint:** `python3 -m unittest tests.test_ci` exits 0 and fails with each planted fault of the items above. `python3 tools/ci_tests.py of <commit>` then asks GitHub for the runs of `build.yml` for exactly that commit, as often as one likes, and exits 0 only when the newest is completed with `success` and every job of the workflow ran and succeeded; its answer for the candidate and the links of the four red runs stand in the record.

> **Verified:** 2026-12-23 | §33 | 454a9b98b5c7ad131f05c5227a0f656c4292dec2
> **Review:** `docs/reviews/d01-t01-s33.json`

## 34. Website

> **Started:** 2026-12-26T02:49Z

**Corrected 2026-12-26:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-26T02:40Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s34-chain1.md`.

The operator asked for a site of its own at `minesweeper.impossibleos.co`. GitHub Pages, the address and the DNS are set since 2026-12-22. Impossible SDK makes one kit for the sites of all programs; this section fills it for this one. If no commit of the SDK has the kit, ask `impossible/apps` and go on with the next row.

**Corrected 2026-12-26:** what each page looks like and does is owned by Impossible SDK's site kit (`tools/program_pages.py`, `site/`, `tools/site/a11y/audit.mjs`, `tools/site/live.py`, `.github/workflows/program-site.yml`). To close all 8 plan-review findings from `D01-T01-s34-chain1.md`, this section first contributes the site-kit enhancements to Impossible SDK via `../SDK/tools/contribute.py`: publishing `docs/building.md` locally as `docs/building.html` (mapping `../building.md` links inside `docs/guide/` to `building.html` and linking directly to `docs/building.html` from `index.html` alongside the home-page build commands); adding a polite `aria-live` status region in `site/app.js` announcing search loading, result counts, and errors, `aria-keyshortcuts="/"` on the search input with visible `<kbd>/</kbd>` guidance, delayed-response and Escape/click-outside dismissal checks, and mandatory `.copy` clipboard read-back plus selection fallback on program sites in `tools/site/a11y/audit.mjs`. `docs/guide/README.md` is renamed to `docs/guide/start.md` (`# Start here`) and `docs/guide/playing.md` and `docs/guide/files.md` gain opening summary lines so every guide page renders cleanly under `docs/<stem>.html` alongside `docs/index.html`. In `.github/workflows/site.yml`, `site` (`needs: repair`, `if: ${{ !failure() && !cancelled() }}`) passes `commit: ${{ github.event_name == 'push' && github.sha || '' }}` to `program-site.yml@main`, so failed or cancelled repairs do not deploy and superseded pushes are rejected by `program-site.yml`'s `git rev-parse HEAD` and `git ls-remote` guards. GitHub publishes only what builds and audits cleanly, leaving the last published site untouched on any failure, and any fault found on `main` is recovered by committing the fix or revert to `main`. Final regeneration, `audit.mjs`, deployment, `live.py same`, the three-engine live visit, Claude Opus visual checks (desktop and mobile light/dark PNG captures per the 2026-12-24 visual rule), and family-link checks all run against the final SDK pin after the `site/family.json` contribution lands and publishes on `https://sdk.impossibleos.co/`.

**Corrected 2026-12-26 after plan review:** all 13 findings from the replanned `## Plan review` are addressed here: `program-site.yml` uses one ref concurrency group (`program-site-${{ github.ref }}`), captures `HEAD` SHA for every trigger, and always compares `git ls-remote` before `deploy-pages`; `program_pages.py site --out <dir> --audit` stages beside `<dir>`, runs `audit.mjs <stage> program`, and promotes only on exit 0; `program_site.write` uses a deterministic sibling backup (`.<name>.prev`) with startup `recover()` and rejects symlinks on input assets, ancestors, and output paths plus out-of-boundary outputs; `tools/readme_kit.py` adds `audit` and `live` subcommands extracted from the pinned SDK commit (`app_build.sdk_at`) and records the exercised SHA; `site/app.js` uses `AbortController` to cancel pending `search.json` fetches on Escape/close/query change before assigning `entries`, announces loading/results/errors via `#q-status`, supports `Ctrl+K`/`Cmd+K` alongside `/`, offers an accessible `#q-retry` button retaining the query without reload, and clears `im-theme` when toggling back to system theme; HTML templates clear `dataset.theme` in the blocked-`app.js` `.plain` fallback; `tests/test_readme.py` validates contributed SDK features directly plus an independent expected-page and rendered-content inventory derived from `docs/guide/*.md` and `docs/building.md`, and exercises pre-publish vs post-publish recovery on a local server (`live.py same` exit 3 then restore then exit 0); visitor verification includes Playwright mobile touch (`hasTouch: true`, `isMobile: true`, `tap()`) on Chromium (Android) and WebKit (iOS), `aria-live` announcements, and both WSL and Windows build/audit runs.

**Phase:** 2
**Needs:** site-kit
**Surface:** no
**Threat model:** visitors on Windows, Linux, macOS, Android, or iOS browsers of the last two years (Chromium, Firefox, WebKit; desktop and phone widths) using keyboard, pointer, touch, or screen reader, with scripts enabled, scripts disabled, or `app.js` blocked; build and audit run on GitHub Actions Ubuntu (Python 3.13, Node 24) and locally on WSL Ubuntu (Python 3.12/3.14) and Windows (Python 3.14); concurrent pushes and scheduled repairs serialized by `program-site.yml` and `program-repair.yml` concurrency groups with `inputs.commit` and `git ls-remote` preventing superseded commits from deploying; hostile or special filesystem inputs and failures refused by the kit (non-HTTPS or non-root addresses, non-commit pins, symlinks or paths outside the repo, non-site output folders, missing screenshots, failed audits, interrupted writes, file locks, and full disks), leaving any previous published site or output folder intact; site serves static files only with zero third-party hosts, accepts untrusted visitor search text rendered strictly as text via `textContent` and optional light/dark theme in `localStorage`, and degrades cleanly on delayed, missing, or malformed `search.json`, refused storage or clipboard, or unavailable GitHub or `family.json` without breaking reading or replacing the last good site.

**Build order:**

1. Contribute the site-kit enhancements (`docs/building.md` -> `docs/building.html` plus direct home-page route, polite `aria-live` search announcements, `aria-keyshortcuts="/"`, and program-site `.copy`/delayed-search checks in `audit.mjs`) to Impossible SDK via `../SDK/tools/contribute.py` (with Codex review), and pin the resulting green SDK commit in `sdk.json`. Done when: `python3 tools/sdk_ready.py --pinned site-kit` prints `ready` and the new SDK commit is pinned.
2. Fill `app.json`, `README.md`, `docs/building.md`, `docs/guide/` (`start.md`, `playing.md`, `files.md`), `.github/workflows/site.yml`, and tests (`tests/test_guide.py`, `tests/test_readme.py`, `tests/test_ci.py`). Done when: `python3 tools/readme_kit.py site --out build/site` succeeds, `audit.mjs` passes on `build/site`, and unit/failure tests pass.
3. Publish to `https://minesweeper.impossibleos.co/`, then contribute `"site": "https://minesweeper.impossibleos.co/"` to Impossible SDK `site/family.json` via `../SDK/tools/contribute.py`, wait for `https://sdk.impossibleos.co/` to publish it, pin that final SDK commit in `sdk.json`, push to `main` so `.github/workflows/site.yml` rebuilds and deploys under the final pin, and verify the live site and family links. Done when: all live checks pass against the final pin.

- [x] Write the line, topics, highlights and pictures with their texts and `"address": "https://minesweeper.impossibleos.co/"` in `app.json`. Done when: `python3 tools/readme_kit.py check` exits 0 and `README.md` of §31 takes the same values from `app.json`. Cheaper substitute: words typed twice.
- [x] Open the home page with a real board of the program, as `app.json` names it (`docs/screenshots/medium-light.png` and `medium-dark.png`). Done when: `tests/test_readme.py` (`test_the_website`) and the live page show `img/medium-light.png` and `img/medium-dark.png` byte for byte equal to `docs/screenshots`, with `app.json` alt text, persisting across theme toggle and reload, with no autoplay video/canvas/gif. Cheaper substitute: the banner again. **Corrected 2026-12-26:** the kit shows still pictures and has no moving hero, so nothing moves for anyone.
- [x] Publish the home page (`index.html` with direct link to `docs/building.html` and build commands), `docs/building.html` (from `docs/building.md` with prerequisites and Windows/WSL commands, navigable with scripts disabled), `docs/index.html`, and `docs/<stem>.html` for every file in `docs/guide/` (`start.md`, `playing.md`, `keys.md`, `settings.md`, `files.md`, `accessibility.md`) via `.github/workflows/site.yml` (`needs: repair`, `if: ${{ !failure() && !cancelled() }}`, passing `commit: ${{ github.event_name == 'push' && github.sha || '' }}`). Done when: `https://minesweeper.impossibleos.co/` answers HTTPS with a valid certificate, every built page matches byte for byte (`live.py same` exit 0; 1-byte mutation exits 3 naming the changed file; unreachable host exits 1), an unknown path returns the kit's 404 page, and automated tests prove workflow `commit` and failure guards reject superseded or failed-repair deploys while missing screenshot, unreadable `family.json`, interrupted write, file lock, non-site output folder, and planted `audit.mjs` fault each exit non-zero leaving prior output and published bytes intact. Cheaper substitute: the README as a page.
- [x] Check it as a visitor. Done when: the kit's `audit.mjs` (contrast, keyboard, screen reader, phone width, 4 malformed search indexes, delayed search response and dismissal, `.copy` clipboard read-back and selection fallback on refusal, JS disabled and `app.js` blocked separately) passes on the built site; a live visit to `https://minesweeper.impossibleos.co/` across Chromium, Firefox, and WebKit verifies direct home-page route to `docs/building.html` (also with JS disabled), `/` search shortcut with visible `<kbd>/</kbd>` guidance, search hits for each guide page plus miss, delayed response, query change, Escape and click-outside dismissal, and missing/malformed `search.json` with polite `aria-live` announcements, phone menu open/close/announcement by keyboard alone, Copy exact clipboard read-back and selection fallback after refusal, reading and system theme with JS disabled and `app.js` blocked (no dead controls), every internal and external link answering, social card matching `identity/social-preview.png`, and `sitemap.xml` listing each page once; plus Claude Opus design check on desktop and mobile light/dark PNG captures of the live site. Cheaper substitute: a look at the desktop.
- [x] Link it. Done when: `README.md`, the GitHub repository About box (`homepageUrl`), and Impossible SDK `site/family.json` (`"site": "https://minesweeper.impossibleos.co/"`, contributed via `../SDK/tools/contribute.py` after the live site answers, published on `https://sdk.impossibleos.co/`, and pinned in `sdk.json`) all name `https://minesweeper.impossibleos.co/`, each link answers, and regeneration, `audit.mjs`, GitHub Pages deploy, `live.py same`, and family-link checks all re-run and pass on that final SDK pin. Cheaper substitute: the README alone. **Corrected 2026-12-26:** the About box is the GitHub repository About box (`homepageUrl`), and the family list is `site/family.json` of Impossible SDK.
- [x] Commit: `site: minesweeper.impossibleos.co`

**Test checkpoint:** `python3 tools/readme_kit.py live same build/site --base https://minesweeper.impossibleos.co/` exits 0 on the final-pin published site, exits 3 naming the mutated file against a copy with one changed byte, and exits 1 against an unreachable host; `python3 tools/readme_kit.py audit build/site` (invoking `audit.mjs build/site program` from the pinned SDK) exits 0 and exits non-zero on a planted program-specific fault; `python3 -m unittest tests.test_readme tests.test_guide tests.test_ci` passes on WSL and Windows (including workflow guard, missing-picture, unreadable-family, symlink/boundary refusal, and interrupted-write preservation tests).

> **Verified:** 2026-12-26 | §34 | 3e5b6c96c09f8802982c5cf9ab08709cad31e051
> **Review:** `docs/reviews/d01-t01-s34.json`

## 35. Drift checks and repair

> **Started:** 2026-12-26T09:18Z

**Corrected 2026-12-26:** re-planned with `todo-graph.py replan`; the build first began at 2026-12-26T09:12:03Z; its review chain is kept as `docs/reviews/01-minesweeper/D01-T01-s35-chain1.md`.

What is published goes stale without a sound, as this README did. The kit of the SDK finds it and repairs what a machine can.

**Corrected 2026-12-26 after plan review (`D01-T01-s35-chain1.md`):** All 11 findings (6 P1, 4 P2, 1 P3) from the initial plan review are resolved here. First, `.github/workflows/build.yml` runs on every push and pull request (read-only, without changing GitHub About or the live site), running all source-derived drift checks plus `tests/test_drift.py`; `tools/readme_kit.py check` runs both pinned `program_pages.py check` and `tests.test_guide.Guide(ROOT).check()` (exiting 1 if either fails, printing `error: guide: <fault>` for false guides), while `tools/readme_kit.py guide` runs standalone for `program-repair.yml --check`. Second, shared Impossible SDK changes are contributed via `../SDK/tools/contribute.py` first: (a) `tools/program_site.py` emits `site.json` (`commit` plus SHA-256 digests, listed in `_SITE_STATIC_FILES`) and the footer `Published from <a href="{repository}/commit/{short}"><code>{short}</code></a>` link matching `site/home.html:27` when `.git` exists, failing explicitly with `SiteError` if `.git` exists and `git rev-parse HEAD` fails or is not 40 lowercase hex chars; (b) `tools/program_pages.py` adds `live_site=True` to `check()` and changes `NotLooked` exit output from `error:` to `not known:`; (c) `tools/program_repair.py` adds `OperationalError` (distinguishing operational/safety failures such as proof failure, push refusal, dirty checkout, `sdk.json` mismatch, non-generated byte edit, `--check` mutation/timeout, and `OSError` so they emit `::error::`, keep open issues untouched, and exit 1 blocking `jobs.site` deployment), `--expected-sdk <40-hex>` (verified before the first write and on every retry in `publish()`), `--screenshots` and `--build-cmd` (building the capture binary into a disposable temp dir outside the checkout, comparing via `program_pages.screenshots(..., look=True, write=False)`, regenerating approved-look screenshots when stale, proving with `app_build.py .`, and committing only `docs/screenshots`), raw byte verification outside `<!-- page:NAME -->...<!-- /page:NAME -->` in `README.md` (preserving handwritten prose and exact LF/CRLF line endings), isolated `--check` execution inside a disposable `git archive` temp checkout with snapshot mutation check and process-group/tree kill on timeout (never touching or cleaning the caller's checkout), `sure = not (unknown or operational_error or repaired)` plus `live_site=not repaired` so open issues never close before `jobs.site` deploys and live verification runs, and actionable issue recovery guidance (source, local correction command, and first-seen run URL excluded from unchanged-body comparison); (d) `.github/workflows/program-repair.yml` adds `inputs.check` (passed via `env`, refused with `exit 1` if requested while `pinned/tools/program_repair.py` lacks `"--check"`), verifies `program/sdk.json` matches `EXPECTED_SDK` immediately after checkout, and enables `--screenshots` and `--build-cmd` when supported by the pinned SDK. Third, scheduled repair regenerates `README.md` generated parts, stale `docs/screenshots/` from the approved capture build (`AGENTS.md` prohibits unapproved changes of look, not regenerating an approved look), upstream copied art in `identity/` plus `identity/README.md` family fields, stale SDK pins, and rebuilt website pages.

**Corrected 2026-12-26 after second plan review (ebd4aa1):** All 13 findings (8 P1, 4 P2, 1 P3) are resolved in place without changing the threat model. First, `program_repair.extra_check` writes `git ls-files -z` of the archived commit to a manifest passed via `IMPOSSIBLE_TRACKED_FILES`, and `Guide.links()` in `tests/test_guide.py` reads it (falling back to `git -C str(self.root) ls-files -z docs` instead of hardcoded `ROOT`). Second, `family_sync.py::move_pin` regenerates and verifies `tests/sdk_tiers.json` from the target SDK commit's `abi/tiers.json` atomically alongside `sdk.json` and `README.md`. Third, `family_sync.py repair` and `--pins` accept `--expected-sdk`, isolate writes via `program_repair.publish`, separate operational failures (proof, push, lock, pin mismatch, no-op) from content drift, emit `::error::`, keep open issues (`sure=False`), and exit 1. Fourth, `.github/workflows/program-repair.yml` gates `steps.copies` on `steps.pages.outcome == 'success'` and `steps.pins` on both `steps.pages.outcome == 'success'` and `steps.copies.outcome == 'success'`. Fifth, `.github/workflows/site.yml` adds `jobs.look` (`needs: repair`, `if: ${{ !failure() && !cancelled() }}`, running `python3 tools/readme_kit.py check --no-pictures` and `python3 -m unittest tests.test_guide tests.test_drift`, and on `push` polling `python3 tools/ci_tests.py of <commit>` at 60 s intervals up to 30 tries) so `jobs.site` (`needs: look`, `if: ${{ !cancelled() && needs.look.result == 'success' }}`, `with: commit: ${{ needs.look.outputs.commit }}`) never deploys past failing source checks or stale screenshots. Sixth, `program_repair.publish` clones `origin/main` into a fresh disposable sibling temp dir (`.im-repair-...`, fallback `tempfile.gettempdir()`, removed in `finally`) so the caller's checkout is never modified, reset, or cleaned across success, retry, failure, `OSError`, or `--check` timeout. Seventh, boundary fault injection tests partial writes and `ENOSPC` during `_replace`, git failure after staging, rollback `OSError`, and damaged `.git` in `program_site._git_commit`. Eighth, `program_repair.tell()` fetches `number,title,body,author` and matches only authenticated bot authorship (`author.login` in `{"app/github-actions", "github-actions[bot]"}`), never editing or closing human-authored issues even with identical title and prefix. Ninth, portable drift and repair tests live in `tests/test_drift.py` (`LINUX` and `BOTH`, zero skips on Ubuntu), while the real `Minesweeper-capture.exe` screenshot-repair test lives in `tests/test_drift_capture.py` (Windows `rest` and WSL only). Tenth, the controlled planted `[skip ci]` README drift exercise uses bounded recovery (preserving intervening commits, restoring only the 1-word status edit inside `<!-- page:status -->` in a clean commit, pushing, verifying remote and live bytes, and recording any failed run). Eleventh, the SDK contribution uses `python3 ../SDK/tools/contribute.py start` (retaining `<folder>`) and `python3 ../SDK/tools/contribute.py finish <folder>`. Twelfth, the Claude Opus visual check (`docs/design-check-prompt.md`) compares fresh light/dark desktop (1440x900) and mobile (390x844) captures (including mobile footer wrapping and keyboard focus on `Published from <short>`) against `design/SPEC.md`, the approved `https://sdk.impossibleos.co/` footer (`site/home.html:27`), and pre-change §34 `https://minesweeper.impossibleos.co/` captures. Thirteenth, `program_repair.tell()` includes the affected source URL (`https://github.com/<repo>/blob/main/<path>`), exact local correction command, exact verification command (`python3 tools/readme_kit.py check --live`), and stable first-seen run link (excluded from unchanged-body comparison).

**Phase:** 2
**Needs:** site-kit
**Surface:** no
**Threat model:** GitHub Actions (`windows-latest`, `windows-2025`, `ubuntu-latest`, `ubuntu-24.04`) with Python 3.13/3.14 and Node 24, plus local WSL Ubuntu and Windows 11 x64; concurrent writers serialized by `program-repair` (`cancel-in-progress: false`) and `program-site-${{ github.ref }}` (`queue: max`), with `program_repair.publish` binding to `--expected-sdk` before the first write and on every retry, retrying pushes up to 3 times on a moving `main`, aborting operationally if `sdk.json` moves mid-run, and stopping with no commit after one no-op try; ordinary filesystem and interruption failures (Windows file locks, full disks/`ENOSPC`, interrupted writes or Git operations, and damaged `.git` metadata) handled explicitly with rollback, preserved prior output, no incomplete push, open issues kept untouched (`sure=False`), non-zero exit blocking deployment, and clean recovery on rerun; hostile or special filesystem objects and dirty trees rejected by `must_be_clean`, symlink and out-of-repo checks, raw byte verification outside permitted generated regions (preserving LF/CRLF), isolated `git archive` `--check` execution with snapshot check and process-group/tree teardown on timeout (never touching or cleaning the caller's checkout), and secret-key stripping from `--proof`, `--build-cmd`, and `--check` environments; input origin restricted so `program-repair.yml` runs only on `refs/heads/main` and never on `pull_request`, `inputs.check` flows through `env` instead of shell interpolation (and refuses if the selected SDK lacks `--check`), issue bodies indent every fault line inside a code block to neutralize mentions and markup, and unreachable GitHub API, live site, outward links, or unreadable `family.json` (`NotLooked`) emit `not known:`, exit 1, and never close an open issue or pass as clean.

**Build order:**

1. Contribute `site.json` + footer commit link (`tools/program_site.py`), `live_site` + `not known:` (`tools/program_pages.py`), and `OperationalError`, `--expected-sdk`, `--screenshots`/`--build-cmd`, outside-region byte verification, isolated `--check`, deferred issue closure, and actionable recovery guidance (`tools/program_repair.py`, `.github/workflows/program-repair.yml`) to Impossible SDK via `../SDK/tools/contribute.py` and pin the green commit in `sdk.json`. Done when: `python3 ../SDK/tools/contribute.py start` creates `<folder>` and `python3 ../SDK/tools/contribute.py finish <folder>` succeeds, `sdk.json` names the new commit, and `build/linux` rebuilds cleanly.
2. Add `guide` to `tools/readme_kit.py`, make `readme_kit.py check` consume `Guide(ROOT).check()` alongside pinned `program_pages.py check`, wire `check: python tools/readme_kit.py guide` in `.github/workflows/site.yml`, add `tests/test_drift.py` to `build.yml` (`tools/ci_tests.py` and `tests/test_ci.py`), and update `tests/test_readme.py`, `docs/building.md`, and `tests/test_guide.py`. Done when: `tests.test_drift`, `tests.test_readme`, `tests.test_guide`, `tests.test_ci`, and `tests.test_sdk_facts` pass on WSL and Windows.
3. Run a controlled planted-drift `workflow_dispatch` execution of `.github/workflows/site.yml` on `main`, read back the bot repair commit and live bytes, run a second `workflow_dispatch` verifying 0 new commits and 0 open repair issues, and run the Claude Opus visual check on the footer commit link. Done when: both runs succeed, live checks exit 0, and Claude Opus returns `DESIGN: clean`.

- [x] Contribute `site.json` (plus explicit `SiteError` when `.git` exists and commit lookup fails), footer commit link, `live_site` parameter, `NotLooked` `not known:` diagnostic, `OperationalError`, `--expected-sdk`, `--screenshots`/`--build-cmd`, raw outside-region byte verification, isolated `git archive` `--check` with tree teardown, deferred closure (`sure=not (unknown or operational_error or repaired)`), actionable issue formatting, and `program-repair.yml` `inputs.check` + pin-match + missing-`--check` refusal to Impossible SDK via `../SDK/tools/contribute.py`, then pin the green commit in `sdk.json` (and `tests/sdk_tiers.json` if its commit changes). Done when: SDK `tests.test_program_pages` and `tests.test_family_sync` pass, Codex review passes in the contribution checkout, `contribute.py finish` lands on SDK `main`, `sdk.json` pins it, and `build/linux` rebuilds cleanly. Cheaper substitute: generating `site.json` in a Minesweeper-only post-build script.
- [x] Add `guide` subcommand in `tools/readme_kit.py`, make aggregate `readme_kit.py check` consume `tests.test_guide.Guide(ROOT).check()` (exiting 1 with `error: guide: <fault>` on a false guide) and print `not known:` on `NotLooked`, and document `guide` and `check --live` in `docs/building.md` in lockstep with `COMMANDS["sh"]` in `tests/test_guide.py`. Done when: `python3 tools/readme_kit.py check` exits 0 on `main`, exits 1 naming a planted nonexistent key `J` in an otherwise valid copy of `docs/guide/keys.md`, prints `not known:` and exits 1 on unreadable `family.json`, and `python3 -m unittest tests.test_guide` passes. Cheaper substitute: leaving `check` blind to guide drift.
- [x] Pass `with: check: python tools/readme_kit.py guide` to `jobs.repair` in `.github/workflows/site.yml` and update `test_site_workflow_guards` and `test_the_website` in `tests/test_readme.py` to assert `with.check`, `site.json` commit/SHA-256 digests, and the footer `Published from` commit link. Done when: `tests.test_readme.Readme.test_site_workflow_guards` and `tests.test_readme.Readme.test_the_website` pass and fail when `with.check`, `site.json`, or the footer commit link is removed. Cheaper substitute: running `site.yml` without the guide drift check.
- [x] Add `tests/test_drift.py` (registered in `LINUX` of `tools/ci_tests.py` and `BOTH` of `tests/test_ci.py`) verifying every drift kind against planted faults (generated README part, screenshot, guide key and link, internal link, outward HTTPS link, GitHub About box, live site bytes, `404.html`, and `site.json` digest) and verifying unreachable GitHub API, live site, outward link, and unreadable `family.json` (`NotLooked` via real CLI) emit `not known:`, exit 1, keep existing repair issues open, and never pass as clean. Done when: `tests.test_drift` passes on WSL and Windows and fails for each planted drift. Cheaper substitute: a reminder in the plan.
- [x] Prove end-to-end scheduled repair, publication, and idempotence in `tests/test_drift.py` using a bare remote, clone, and local HTTP server: stale `README.md` generated part (checking exact byte-for-byte preservation outside `<!-- page:... -->` for LF and CRLF), stale `docs/screenshots/medium-dark.png` regenerated from the capture build via `--screenshots`/`--build-cmd` (and proved), stale `identity/` copy plus `identity/README.md` family field via `family_sync.repair` (checking bytes outside `<!-- family ... -->`), and rebuilt site pages plus `site.json` and footer matched by `published(..., digests=True)`; then confirm a 2nd run makes 0 commits and leaves live bytes unchanged. Done when: all repair, publication, byte-preservation, and idempotence tests pass on WSL and Windows. Cheaper substitute: testing only a Brand banner instead of screenshots or testing rendering without publication.
- [x] Prove unrepairable drift handling and deferred closure in `tests/test_drift.py`: run pinned `program_repair.main` with `--check <python> tools/readme_kit.py guide` against a planted gone key (`J`) in `docs/guide/keys.md`, verifying the 1st run opens one issue titled `"The pages of this program are not what the program says"` naming `keys.md`, `J`, a local correction command, and the first-seen run URL (indented in a code block), a 2nd run with a new run ID opens no second issue and performs no needless `edit`, a human-authored issue is untouched, `sure=False` and a repair commit before deployment (`live_site=False`) each keep an existing issue open, and fixing the fault after verified deployment closes it with `"Nothing is left."`. Done when: the issue-lifecycle and deferred-closure tests pass on WSL and Windows. Cheaper substitute: closing the issue before deployment verifies live bytes.
- [x] Prove harmlessness, pin binding, isolation, and operational failure handling in `tests/test_drift.py`: verify `site.yml` and pinned `program-repair.yml` permissions, concurrency groups, `env`-passed `inputs.check`, refusal when `inputs.check` is requested on an SDK lacking `--check`, `--expected-sdk` mismatch before first write and mid-retry, dirty-checkout refusal preserving edits, raw outside-region mutation refusal, isolated `git archive` `--check` preserving concurrent tracked and untracked edits in the caller's checkout across success, refusal, and timeout, `OSError`/locked-file/damaged-`.git`/proof-failure/push-refusal operational failures emitting `::error::`, keeping open issues untouched, exiting 1 so `jobs.site` refuses deployment, stripping `TOKEN`/`SECRET`/`PASSWORD`/`KEY` from `--proof`/`--build-cmd`/`--check` env, retrying cleanly on a concurrent push to `main` (preserving both commits and handwritten regions), and making 0 commits on a no-op try. Done when: all harmlessness and operational-failure tests pass on WSL and Windows. Cheaper substitute: trust or returning exit 0 on operational failures.
- [x] Push to `main`, run a controlled planted-drift `gh workflow run site.yml --ref main` (from a `[skip ci]` commit modifying one word inside `<!-- page:status -->`), read back the bot repair commit (only `README.md` changed, handwritten bytes identical) and live bytes (`python3 tools/readme_kit.py check --live --built build/linux` and `python3 ../SDK/tools/family_sync.py site Minesweeper` both exit 0), run a 2nd `gh workflow run site.yml --ref main` verifying 0 new commits and 0 open issues matching `"The pages of this program are not what the program says"`, and run the Claude Opus visual check (`docs/design-check-prompt.md`) on fresh light and dark desktop and mobile PNG captures of `https://minesweeper.impossibleos.co/` covering the footer commit link. Done when: both run URLs and the bot repair commit SHA are recorded, both live checks exit 0, and Claude Opus returns `DESIGN: clean`. Cheaper substitute: running a no-drift dispatch only without proving planted-drift repair and publication.
- [x] Commit: `ci: drift is found and repaired`

**Test checkpoint:** `python3 tools/readme_kit.py check --live --built build/linux` exits 0 on `main` and 1 with each planted drift (including a false guide key and unreadable `family.json` printing `not known:`); `python3 ../SDK/tools/family_sync.py site Minesweeper` exits 0 (`in step`); `python3 -m unittest tests.test_drift tests.test_readme tests.test_guide tests.test_ci` exits 0 on WSL, Windows, and Ubuntu (`test_drift_capture` exits 0 on Windows and WSL); and both the controlled planted-drift repair+publish `site.yml` run URL (with bot repair commit SHA) and the 2nd no-op run URL are linked in `docs/reviews/01-minesweeper/D01-T01-s35.md`.

> **Verified:** 2026-12-27 | §35 | 49c268a1fde54cb4fe920b759658a67ace7f76da
> **Review:** `docs/reviews/d01-t01-s35.json`

## 36. Show a move before it is saved

A flag and an opening are saved in `event` of `src/session.c` before Windows asks for the picture. On 2026-12-23, over 400 flags beside four busy cores, the paint took 6.5 ms in the median and 10.1 at worst, and the save before it 11.9 in the median, 22.2 at the 95th percentile and 56.5 at worst. When other programs hold the disk, the save alone takes longer than the 50 ms of §29: one suite run had 50.7 ms at the 95th percentile for a flag on Easy, where a quiet one has 25.8. The picture does not need the disk, so it comes first. §21 promises that a killed program comes back with its last move, and that stays: the save follows in the same event, before the message returns.

**Phase:** 2
**Needs:** windows-host, display-session
**Surface:** no
**Threat model:** Windows 11 x64 with a WSL build; another program that holds the disk or the save's lock, a full disk, a paint that fails or asks again within itself, a window that is minimized, hidden or locked, two copies of the program; Python 3.14 in WSL and in Windows for the tests; no input comes from outside. The program killed between the picture and the save loses at most the move whose message has not returned.

**Build order:**

1. Give the SDK a call that paints what is asked for at once. Done when: it is on the SDK's main with its test and review.
2. Paint, then save, in one event. Done when: a save that is held up does not hold up the picture.

- [ ] Add a call to `include/impossible/window.h` of the SDK, via `python3 ../SDK/tools/contribute.py start` and `finish <folder>`, that carries out the paint a window has been asked for before it returns, and does nothing for a window that is hidden, minimized or within a paint. It returns true when the picture has reached the window. It returns false and keeps the request for Windows' own paint when the window is not open, hidden, minimized or painting already, and false when the drawing failed or its callback changed or closed the window. Done when: the SDK's `test_paint_now` in `tests/fixtures/test_windows.c` finds the paint callback run before the call returns, once, and never inside itself; the request of a hidden window painted once it is shown; one that is asked for within a paint painted afterwards; and an outdated or failed picture not reported as one. Cheaper substitute: a message loop within the event.
- [ ] Call it in `event` of `src/session.c` between the move and `save`, with the whole window asked for first, since the SDK asks for it only once the event has returned. Done when: `tests/test_picture_first.py` holds the save's lock for 300 ms on the built program, finds the flag and the opening on the screen before the lock is let go, finds that the message has not returned and the file is unchanged by then, and fails on the build of §29. Cheaper substitute: a save by a timer, which an input can overtake.
- [ ] Do the same in `tick` of `src/session.c`, where the flag of a long press is saved. What a save has to say afterwards gets a request of its own, since the SDK asks for none after a tick. Done when: `tests/session_tests.c` finds the picture painted before the save of a long press, a new picture asked for after a save that failed or found the file busy, with no other input, and the game saved by Retry; and it fails without the call and without the request. Cheaper substitute: the pointer's way alone.
- [ ] Show something of a wave in its first picture, in `motion_play` and `motion_share` of `src/motion.c`: each fade begins one frame of 16 ms in, and the wave starts at the nearest square that shows something new, which is not an empty one that was held down, nor a number that was open. The start by the clock and the length stay, so a win and a loss still take 600 ms from the move, 200 where nothing but the origin changes, and an opening at most 250. Done when: `tests/motion_tests.c` holds each square's turn and share to a formula of its own and the end to the time since the move, and fails when the wave starts at an empty origin; and `tests/test_picture_first.py` sees, before the save, an opening of one square, of many from an empty one, through a number with its flags, and a first one with its deal, on both shapes. Cheaper substitute: a second paint 16 ms later, which waits for the save.
- [ ] Keep what §21 promises. Done when: in `tests/test_picture_first.py` a program killed right after the message of a move has returned has it in its file, 50 times over a flag and the four openings on both shapes, the dealt board included, and one killed while its save is held up has the file it had before, 50 times over the same; in `tests/session_tests.c` the flag of a long press is read back after its tick, and a save that fails, one that finds the file busy and one of a paused game act and tell as before, also when the paint reports that it did not happen. A long press cannot be sent to the built program without moving the real pointer, so its proof is that test. Cheaper substitute: the tests of §21 as they are.
- [ ] Time a flag and an opening while other programs write and flush to the same disk, in `tools/measure_input.py` with `--busy-disk <number>`, each held to 1 GB and ended with its run, and look at the window while the message is still at work. `--move-limit` holds these two alone; the limits of §29 stay for the rest. Done when: the median of both is under 12 ms on each board and the 95th percentile under the 50 ms of §29, the build of §29 fails the same run by the name of a flag or an opening, and a writer that stops early fails it too. Cheaper substitute: busy cores alone. **Corrected 2026-12-23:** the limit was 50 ms, which cannot tell the two builds apart: with 24 writers the build that saves first still had 48.2 ms. With 2 writers it has 23.7 ms for a flag on Easy, and the new one 5.2. **Corrected 2026-12-23, on measuring all boards:** the 95th percentile was to be under 20 ms. Beside other builds the flag on Hard with squares came to 22.5 with a median of 8.2, because its slowest times wait for a processor, which the old build does as well: it has 22.2 there with a median of 15. So the tail does not tell the two apart and the median does: without any disk load the old build has at least 14.4 ms for a flag and 12.6 for an opening on every board.
- [ ] Say in `docs/performance.md` what comes first, the picture or the save, and the measured times. Done when: the page names the call, the promise about a kill and the command that measures it. Cheaper substitute: a comment in the code.
- [ ] Commit: `session: a move shows before it is saved`

**Test checkpoint:** `python3 -m unittest tests.test_picture_first` passes and fails for a build that saves before the picture; `python3 tools/measure_input.py --busy 4 --busy-disk 2 --move-limit 12` exits 0, and exits 1 for that build and names a flag or an opening.

## 37. Direct download from website

Filed from D01 T01 §34 completion/reconciliation gap 4 (`docs/reviews/01-minesweeper/D01-T01-s34.md`). Once the first release exists after §27, publish a direct one-action Windows download button on `https://minesweeper.impossibleos.co/` so visitors do not have to clone and build the source first.

**Phase:** 3
**Needs:** site-kit
**Surface:** no
**Threat model:** release URL, SHA-256 checksum, and signature metadata come from `app.json` and GitHub Releases; static pages serve no untrusted third-party scripts; broken or unverified release links must fail the site build before deployment.

**Build order:**

1. Add release download metadata in `app.json` (and SDK site kit support if missing) after §27 publishes a release. Done when: `python3 tools/readme_kit.py check` validates the release metadata.
2. Render and test the direct download button and SHA-256 link on `index.html`, including with JavaScript disabled. Done when: `audit.mjs` and `live.py same` pass on the published site.

- [ ] Point `app.json` at the published release asset URL, version, and SHA-256 hash after §27 ships a release. Done when: `python3 tools/readme_kit.py check` exits 0 and refuses a mismatched or non-HTTPS URL. Cheaper substitute: a hand-edited link in `README.md`.
- [ ] Show a single-action download button on `index.html` alongside its checksum and release notes link, working with JavaScript disabled. Done when: `tests/test_readme.py` and a live browser visit verify the link returns HTTP 200 and matches the release SHA-256. Cheaper substitute: linking to the GitHub repository root.
- [ ] Confirm `audit.mjs` and `live.py same` pass on the rebuilt site with the release download button. Done when: `.github/workflows/site.yml` deploys cleanly and `live.py same` exits 0. Cheaper substitute: skipping live verification.
- [ ] Commit: `site: link release download`

**Test checkpoint:** `python3 tools/readme_kit.py check && python3 tools/readme_kit.py site --out build/site --audit && python3 tools/readme_kit.py live same build/site --base https://minesweeper.impossibleos.co/` exits 0 with the download link returning HTTP 200 and matching the release SHA-256.

## 38. Site kit inline code wrapping

Filed from D01 T01 §34 completion/reconciliation gap 5 (`docs/reviews/01-minesweeper/D01-T01-s34.md`) and proposal 11 in `docs/design-proposals.md`. Inline `<code>` tokens inside paragraphs and bullet lists can break mid-flag, mid-path, or mid-identifier (`--busy 4 --` / `sounds`, `git -C` / `../SDK fetch`, `tools/ci-` / `requirements.txt`, `...rejects_plan` / `ted_fault`). Changing the shared Impossible SDK site kit look requires operator approval.

**Phase:** 99
**Needs:** operator
**Surface:** yes
**Fidelity:** `docs/design-proposals.md`
**Job:** Keep inline CLI flags, paths, and identifiers readable without mid-token wrapping on desktop and phone pages.
**Treatment:** Update shared Impossible SDK `site/style.css` typography rules so inline `<code>` tokens stay unbroken where they fit without horizontal overflow.
**Chrome:** Impossible SDK shared site kit documentation page (`docs/building.html` and `docs/*.html`).
**Threat model:** CSS-only typography change in Impossible SDK's shared `site/style.css`; must not introduce horizontal overflow on 390 px mobile viewports across desktop and phone browsers.

**Build order:**

1. Obtain operator approval for the typography update to the shared Impossible SDK site kit (`site/style.css`). Done when: approval is recorded and the SDK change lands on main.
2. Adopt the new SDK pin and verify desktop and mobile light/dark renders with Claude Opus. Done when: `audit.mjs` passes with zero horizontal overflow and the Opus check returns `DESIGN: clean`.

- [ ] Contribute the approved `site/style.css` inline `<code>` wrapping fix to Impossible SDK via `../SDK/tools/contribute.py` so flags and short tokens stay unbroken where they fit without overflowing narrow mobile viewports. Done when: SDK `site` and `audit.mjs` pass on desktop and 390 px mobile widths. Cheaper substitute: hiding overflow in CSS.
- [ ] Pin the updated SDK commit in `sdk.json`, rebuild and deploy `https://minesweeper.impossibleos.co/`, and confirm zero mid-flag breaks and zero mobile overflow in Claude Opus desktop/mobile light/dark design checks. Done when: `live.py same` exits 0 and Opus returns `DESIGN: clean`. Cheaper substitute: desktop screenshot only.
- [ ] Commit: `site: adopt SDK inline code wrapping`

**Test checkpoint:** `python3 tools/readme_kit.py site --out build/site --audit && python3 tools/readme_kit.py live same build/site --base https://minesweeper.impossibleos.co/` exits 0, mobile 390 px has zero horizontal overflow, and Claude Opus visual check returns `DESIGN: clean`.

## 39. Report omitted fault counts in repair issues

Filed from D01 T01 §35 completion/reconciliation gap 4 (`docs/reviews/01-minesweeper/D01-T01-s35.md`). Impossible SDK `tools/program_repair.py:437` silently caps automated repair issues at the first 50 faults without telling the reader how many faults were omitted or linking to the complete report.

**Phase:** 3
**Needs:** site-kit
**Surface:** no
**Threat model:** Fault strings remain indented inside code blocks in GitHub issue bodies to neutralize mentions and markup; omitted counts and run links come from the current run's own list and environment without exposing secrets.

**Build order:**

1. Update `tell()` in Impossible SDK `tools/program_repair.py` via `../SDK/tools/contribute.py` to emit the total count, omitted count, and workflow run link whenever `len(faults) > 50`. Done when: SDK `tests.test_program_pages` verifies 50-fault and 55-fault bodies.
2. Pin the updated SDK commit in `sdk.json` and assert the omitted-count line in `tests/test_drift.py`. Done when: `tests.test_drift` passes on WSL and Windows.

- [ ] Contribute omitted-count reporting to Impossible SDK `tools/program_repair.py` via `python3 ../SDK/tools/contribute.py start` and `finish <folder>` so `tell()` prints total faults, omitted count, and a route to the full run log when `len(faults) > 50`. Done when: SDK `tests.test_program_pages` covers both 50 faults (no omission line) and 55 faults (names 5 omitted faults and the run URL). Cheaper substitute: raising the cap from 50 to a larger fixed number.
- [ ] Pin the updated SDK commit in `sdk.json` (regenerating `tests/sdk_tiers.json` if needed) and add a 55-fault assertion in `tests/test_drift.py` confirming code-block indentation and the omitted count. Done when: `python3 -m unittest tests.test_drift tests.test_sdk_facts` passes on WSL and Windows. Cheaper substitute: leaving Minesweeper's test suite blind to truncation.
- [ ] Commit: `ci: report omitted fault counts in repair issues`

**Test checkpoint:** `python3 -m unittest tests.test_drift tests.test_sdk_facts` exits 0 on WSL and Windows with a 55-fault test asserting `5 more` (or exact omitted count) and the full-log link while keeping every fault line indented.

## 40. Issue action to request repair rerun

Filed from D01 T01 §35 completion/reconciliation gap 5 (`docs/reviews/01-minesweeper/D01-T01-s35.md`). Today `.github/workflows/site.yml` requires waiting for the schedule or navigating manually to Actions `workflow_dispatch` to re-verify an open repair issue. Provide one authenticated issue-level action (e.g. a label or slash-comment restricted to repository collaborators) to request a fresh repair run directly from the issue.

**Phase:** 3
**Needs:** site-kit
**Surface:** no
**Threat model:** Only authenticated repository collaborators/owners (`author_association` in `OWNER`/`MEMBER`/`COLLABORATOR`) may trigger a rerun from an issue event; untrusted comments or external users must be ignored with zero workflow writes, zero secret exposure, and `concurrency: { group: program-repair, cancel-in-progress: false }`.

**Build order:**

1. Design and contribute the authenticated issue-rerun trigger to Impossible SDK's reusable repair automation via `../SDK/tools/contribute.py`. Done when: SDK tests verify unauthorized users cannot trigger reruns and authorized requests dispatch one run.
2. Enable it in `.github/workflows/site.yml` and assert permissions and authorization guards in `tests/test_drift.py` and `tests/test_readme.py`. Done when: `tests.test_drift` and `tests.test_readme` pass on WSL and Windows.

- [ ] Contribute an authenticated issue-level rerun trigger (checking collaborator permissions before dispatching and keeping least-privilege permissions) to Impossible SDK via `python3 ../SDK/tools/contribute.py start` and `finish <folder>`. Done when: SDK tests verify an external user comment is ignored and a collaborator trigger dispatches the workflow without passing untrusted comment text into `run:`. Cheaper substitute: allowing any commenter to trigger `workflow_dispatch`.
- [ ] Wire the trigger in `.github/workflows/site.yml`, update `tests/test_drift.py` and `tests/test_readme.py` workflow guards to assert action pinning and permissions, and confirm a controlled collaborator rerun dispatches cleanly. Done when: `python3 -m unittest tests.test_drift tests.test_readme` passes on WSL and Windows and the workflow passes `tests.test_ci`. Cheaper substitute: documenting manual Actions tab navigation only.
- [ ] Commit: `ci: allow authenticated repair rerun from issues`

**Test checkpoint:** `python3 -m unittest tests.test_drift tests.test_readme tests.test_ci` exits 0 on WSL and Windows and confirms untrusted issue events cannot trigger a workflow run.

## 41. Percentage-based mine density in Custom board

Filed from D01 T01 §17 completion gap 5 (`docs/reviews/01-minesweeper/D01-T01-s17.md`). Players who want a specific mine density (for example 20 percent) on a custom board currently have to compute the absolute mine count manually whenever Width or Height changes, unlike Simon Tatham's Portable Puzzle Collection Mines. Because adding a percentage entry changes the operator-approved Custom board dialog layout, it needs design approval before code changes.

**Phase:** 3
**Needs:** display-session, dialog, number
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Dialogs", `design/minesweeper.html`, `design/frames/`, `design/layout.json` (update approved before implementation).
**Job:** pick a custom board's mine density without manual arithmetic.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale and focus change at any moment; invalid, empty, decimal and out-of-range percentage inputs; interrupted writes and corrupted `CST1` payloads on the extended save file.

**Build order:**

1. Obtain operator approval for the density entry layout in `design/SPEC.md` and `design/minesweeper.html` and regenerate reference frames and `design/layout.json`. Done when: approval is recorded and `design/check_design.py` passes on the updated design.
2. Add percentage-based mine density entry and integer clamping up to the 22 percent maximum in `src/custom.c`, keeping `game.custom` persistence and the no-guess proof guarantee intact. Done when: `custom-tests` and `check_native.py "Custom board" --below-title` pass in both themes.
3. Update `docs/guide/playing.md`, `docs/guide/keys.md`, and `tests/test_guide.py` with the new density control and keyboard/pointer behavior. Done when: `tests.test_guide` passes with negative fault coverage.

- [ ] Obtain operator approval and update `design/SPEC.md`, `design/minesweeper.html`, `design/frames/`, and `design/layout.json` for a mine density percentage control in Custom board. Done when: the operator decision is recorded in `docs/design-proposals.md` and `design/check_design.py` passes on light and dark frames. Cheaper substitute: changing `src/custom.c` without updating the approved design.
- [ ] Implement the density percentage input in `src/custom.c` (using integer math only, capped at 22 percent, converting cleanly to whole mines within `[5, (w*h*22)/100]` without losing precision on Width/Height changes or unproved-board offers). Done when: `tests/custom_tests.c` verifies exact conversions, limits, empty/invalid/decimal/negative inputs, live theme/DPI changes, and restart read-back. Cheaper substitute: floating-point rounding inside `engine/`.
- [ ] Verify native layout fidelity, accessibility traversal (`Tab`/`Shift+Tab`, `Enter`, `Escape`, clipboard), and guide documentation in `docs/guide/playing.md`, `docs/guide/keys.md`, and `tests/test_guide.py`. Done when: `python3 tools/check_native.py "Custom board" --below-title` exits 0 in both themes, `tests.test_guide` passes, and Claude Opus visual check returns `DESIGN: clean`. Cheaper substitute: skipping dark-mode or narrow-window checks.
- [ ] Commit: `window: custom board mine density percentage`

**Test checkpoint:** `IMPOSSIBLE_BUILD=build/linux python3 -m unittest tests.test_window.Window.test_custom tests.test_guide` and `python3 tools/check_native.py "Custom board" --below-title` exit 0 in both themes, and Claude Opus visual check returns `DESIGN: clean`.

## 42. Fullscreen board presentation

Filed from D01 T01 §24 completion review gap 5 (`docs/reviews/01-minesweeper/D01-T01-s24.md`). Minesweeper Online offers a direct fullscreen mode to devote more of the display to the board. Because a distraction-free fullscreen toggle changes the operator-approved window presentation, it needs design approval before code changes.

**Phase:** 3
**Needs:** display-session
**Surface:** yes
**Fidelity:** `design/SPEC.md` "Layout", `design/minesweeper.html`, `design/frames/`, `design/layout.json` (update approved before implementation).
**Job:** devote the whole display to the board with one reversible command while preserving zoom and viewport position.
**Treatment:** Impossible UI controls from the SDK; own drawing only where the contract shows it.
**Chrome:** the SDK's Windows 11 window; nothing of it is drawn here.
**Threat model:** Windows 11 on x64 through the pinned SDK; mixed DPI from 100 to 300 percent; pointer, pen, touch and keyboard events in any order; theme, contrast, scale, focus and monitor changes while entering or leaving fullscreen; interrupted writes when persisting normal placement bounds.

**Build order:**

1. Obtain operator approval and update `design/SPEC.md`, `design/minesweeper.html`, `design/frames/`, and `design/layout.json` for fullscreen board presentation. Done when: approval is recorded in `docs/design-proposals.md` and `design/check_design.py` passes on light and dark frames.
2. Add one reversible fullscreen command preserving zoom, scroll offset, and normal restored placement bounds. Done when: `zoom-tests` and live `tests/test_window.py` verify entry, exit, `Escape` handling, and exact viewport preservation across both shapes.
3. Update `docs/guide/keys.md`, `docs/guide/accessibility.md`, and `tests/test_guide.py` and pass Claude Opus visual check. Done when: `tests.test_guide` passes and Opus returns `DESIGN: clean`.

- [ ] Obtain operator approval and update `design/SPEC.md`, `design/minesweeper.html`, `design/frames/`, and `design/layout.json` for a fullscreen board mode. Done when: the operator decision is recorded in `docs/design-proposals.md` and `design/check_design.py` passes on light and dark frames. Cheaper substitute: changing window presentation without updating the approved design.
- [ ] Implement one reversible fullscreen command (menu item and keyboard shortcut) that preserves zoom scale, scroll offset, and normal restored bounds while keeping pause, dialogs, and recovery notices reachable. Done when: `zoom-tests` and live `tests/test_window.py` verify entry, exit, and preserved viewport state on both shapes and across DPI/monitor changes. Cheaper substitute: losing zoom or normal placement bounds on exit.
- [ ] Document the fullscreen command in `docs/guide/keys.md`, `docs/guide/accessibility.md`, and `tests/test_guide.py` and verify light and dark renders with Claude Opus. Done when: `python3 -m unittest tests.test_guide` exits 0 and Opus returns `DESIGN: clean`. Cheaper substitute: undocumented shortcut or skipping dark-mode checks.
- [ ] Commit: `window: fullscreen board presentation`

**Test checkpoint:** `IMPOSSIBLE_BUILD=build/linux python3 -m unittest tests.test_window tests.test_guide` exits 0 on WSL and Windows, and Claude Opus visual check returns `DESIGN: clean`.

## 43. Live 150% DPI hosted runner verification

Filed from D01 T01 §24 reconciliation work. Hosted GitHub Windows runners (`windows-2025`) stay at 96 DPI: `Set-DisplayResolution` changes pixel resolution only, Windows `win32k` silently rejects cross-process `WM_DPICHANGED` (`SendMessageTimeoutW` returns 0 even with a bogus pointer or remote-allocated `RECT`, and `PostMessageW` fails with error 1159 `ERROR_MESSAGE_SYNC_ONLY`, verified live on Windows 11), and there is no supported non-interactive per-monitor DPI scale switch without signing out. CI `Test on Windows (display)` covers live `1280x720` at 96 DPI (Custom `40x24` exact screen and equivalent `1280x720` DIP room for Hard `24x16`) with zero post-selection resize, while `tests/zoom_tests.c:open_corners_matrix` covers exact `1920x1080` at 144 DPI through `fit()`.

**Phase:** 2
**Needs:** windows-host, display-session
**Surface:** no
**Threat model:** Hosted GitHub Windows runners (`windows-2025`) running `tests/test_window.py` with `Set-DisplayResolution` and a supported 150% (144 DPI) display session; no network credentials or persistent OS state outside the ephemeral runner; restore display resolution and DPI cleanly in `finally:`.

**Build order:**

1. Confirm a supported non-interactive 150% (144 DPI) runner mechanism (hosted image, self-hosted 144-DPI Windows runner, or documented Windows API). Done when: `user32.GetDpiForSystem()` returns `144` on a `1920x1080` runner display without signing out.
2. Extend `tests/test_window.py:test_display_corners` and `display_corners` to run live Hard `24x16` corner openings at `1920x1080` and `144 DPI` with zero post-selection resize and restore original display settings in `finally:`. Done when: `test_display_corners` asserts `dpi == 144`, `wr - wl == 1920`, `wb - wt <= 1080`, `side_h < 36`, and all 4 corner openings succeed.
3. Update `.github/workflows/build.yml` and `tests/test_ci.py` (keeping all `test_ci.py` policy checks green) and verify CI runs the live 144-DPI check. Done when: `Test on Windows (display)` passes in GitHub Actions and reports `144 DPI` from Windows directly.

- [ ] Identify and record a supported non-interactive way to run a `1920x1080` display at `144 DPI` (150 percent) on a Windows CI runner without cross-process `WM_DPICHANGED` injection. Done when: `GetDpiForWindow` returns `144` for `Minesweeper.exe` on that runner and the mechanism is documented in `docs/building.md`. Cheaper substitute: faking DPI in a test helper.
- [ ] Extend `Window.test_display_corners` and `Window._run_display_corners` in `tests/test_window.py` to select Hard `24x16` live at `1920x1080` and `144 DPI` with zero post-selection resize, verify `rcWork` containment and `side_h < 36`, open both first and last squares by pointer and keyboard, and restore display settings in `finally:`. Done when: the test passes on the 144-DPI runner and fails if `fit()` does not shrink Hard. Cheaper substitute: resizing the window after choosing Hard.
- [ ] Wire the live 144-DPI check into `tools/ci_tests.py` and `.github/workflows/build.yml` while keeping `tests/test_ci.py` policy rules green, then update the deferral note in §24 when live coverage lands. Done when: `python3 -m unittest tests.test_ci` and GitHub Actions `Build` (`Test on Windows (display)`) exit 0. Cheaper substitute: leaving the 144-DPI check manual only.
- [ ] Commit: `ci: live 150 percent DPI corner verification`

**Test checkpoint:** `python3 -m unittest tests.test_ci && python3 -m unittest tests.test_window.Window.test_display_corners` exits 0 on the 144-DPI `1920x1080` runner with `GetDpiForWindow == 144`, and GitHub Actions `Build` passes.

## Verification

- A whole board of each level is finished by pointer, by touch and by keyboard.
- `python3 tools/check_native.py` passes for every state.
- `python3 scripts/todo-graph.py validate` and `python3 scripts/todo-graph.py plan --check` pass.
