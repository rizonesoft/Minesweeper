# D01 T01 §15: Level and More menus

## Plan self-check:

1. The frame checkpoint fails today: `src/capture.c` lists both states but opens no menu, so every flyout element is missing. The behaviour tests compare with a twin game and read back native client sizes.
2. Refusals named: a failed glyph or menu open fails the frame or leaves the menu closed, a refused resize keeps the game and fits it on restore, and a failed save shows the notice of §21 instead of starting a game.
3. No data is lost silently: the only destructive step, ending a running or paused game, asks first, and Cancel is compared byte for byte.
4. Checked at SDK 37bea67: `ui/controls/menu.h`, `ui/controls/content_dialog.h`, `im_win_event_to_menu_input` in `src/host.c`, and `tools/sdk_ready.py --pinned`, which reads the stamp of the pinned commit.
5. `src/window.c`, `play.c`, `pause.c`, `session.c`, `capture.c` and `tests/test_window.py` exist. `src/menus.c`, `src/dialog.c` and `tests/menu_tests.c` are created here.
6. The save format does not change. Level, shape and practice are already in it, and an older save opens as before.
7. Boundaries: smallest window of 360 x 182, scales 100, 150 and 300 percent, key repeat, double clicks, an entry chosen again, and Ready, Paused, Cleared and Game over.
8. One UI thread owns the state. Saving keeps the lock and atomic replacement of §6 and §21.
9. Built on WSL and Windows with the pinned SDK. Native tests run on the SDK's private desktop with its process-tree teardown.
10. No file, link or path is opened by this section. Tests use a private profile.
11. Every item names one action, a path or symbol, a check that can fail and a cheaper substitute. Sources are `design/SPEC.md`, `design/layout.json` and the page.
12. Recovery: interruptions close the menu and cancel the question, and a maximised or refused resize is retried on restore. Each has a test.
13. The threat model names Windows 11 on x64, mixed DPI, events in any order, changes at any moment and another program holding the files. No outside input is parsed.

## Plan review: none

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T01:55:42Z
- Candidate: e9469370eac11ea728dfd1b340e207b285a12b34
- Effort: medium
- Lenses: plan
- Skipped: astra (exited 1)
- Lines: 1
- Digest: d0e98b1c73c67d0f

No reviewer returned a plan review. This pass is not an approval.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T02:01:48Z
- Candidate: e9469370eac11ea728dfd1b340e207b285a12b34
- Effort: medium
- Lenses: plan
- Lines: 26
- Digest: 9e220c25df955dea

1. **P1.** The confirmation dialog can let gameplay commands through. Section lines 574-576, 605 and 607 define dialog navigation but never require exclusive input ownership. Path: A player presses F2 while deciding whether to abandon a game, or releases an earlier board gesture after the question appears. Evidence: traced `src/play.c:110-119` handles pause and restart before its held-input guard, and `src/play.c:40-43` restarts immediately when saved. Require modal routing, cancellation of outstanding gestures and tests proving background commands and delayed releases cannot change the game.

2. **P1.** Custom can bypass the abandonment question. Section lines 570, 602 and 605 hand Custom to §17 without specifying who confirms replacement. Path: A player selects Custom during a running or paused game and presses Start. Evidence: traced `design/SPEC.md:117`, `design/minesweeper.html:275` and `todo/01-minesweeper/TODO-01-minesweeper.md:674-678`. The Custom dialog starts a replacement game directly and §17 never requires the confirmation. Assign the confirmation explicitly and test cancellation at both stages, including preservation of the existing game and saved custom values.

3. **P1.** The save-failure guard does not explicitly cover every replacement route. Section lines 578, 605 and 608 specify choosing a level after a failed save but leave shape changes and acceptance of an already displayed question ambiguous. Path: A player continues after a failed save, then selects Hexagon tiles, or a save fails while the question is open. Evidence: traced `src/session.c:111-120` retains an unsaved state while continuing, and `src/play.c:40-43` protects the existing restart route. Require one shared replacement guard for every level and shape, checked again at acceptance, with failure, retry and explicit abandonment tests.

4. **P1.** The threat model omits common storage failures during replacement. Section lines 590 and 606 cover held files and successful relaunch only. Path: The disk fills or the application terminates while saving a newly selected level. Evidence: traced `src/session.c:188-193` saves after the game revision changes, `design/SPEC.md:141-143` requires atomic keeping, and `todo/01-minesweeper/TODO-01-minesweeper.md:779-781` defines the existing recovery obligations. Include interrupted writes, disk-full conditions and crashes in the model. Exercise the menu transition through the existing recovery machinery and verify the recovered game is complete.

5. **P2.** The new-game checks cannot detect an incorrect or incomplete reset. Section lines 580 and 605-606 check the selected level, shape and window dimensions without requiring the actual resulting board state. Path: A player changes shape on a custom board, reselects the current preset, or starts over after a loss. Evidence: traced `design/minesweeper.html:237,248` preserves the independent selection and resets game state, while `src/play.c:14-31` clears outstanding offers and interaction state. Assert exact dimensions, mine count, retained shape or level, Ready state, zero clock, cleared marks, history, result and offers, preserved settings, practice and statistics, and first-cell focus. Verify these after relaunch too.

6. **P2.** The confirmation test does not prove when the question appears. Section line 605 can pass tests for both answers while asking unnecessarily in Ready or terminal states, or skipping confirmation for the current selection. Path: A player selects the same difficulty during play or changes shape after clearing a board. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:570,605-606` and `design/SPEC.md:117`. Require an explicit state-by-selection test matrix asserting question presence or absence before any mutation, including running, paused, Ready, Cleared and Game over.

7. **P2.** The confirmation dialog has no visual or interaction acceptance test. Section lines 568, 596, 605 and 612 check answers and two menu frames only. Path: A player opens the question at high DPI, in a contrast theme or in a small window. Evidence: traced `design/SPEC.md:77-79,139` requires the smoke layer, width limit, shared button widths, focus treatment and unclipped text. Add a live dialog layout and rendering test covering its message, Start and Cancel, keyboard focus, pointer and touch activation, scaling, contrast and resize. Both menu frames can currently pass with an unusable question.

8. **P2.** Focus restoration is incomplete. Section lines 574-578 and 605 specify the keyboard menu exit but leave pointer dismissal and question cancellation without a verified return target. Path: A player opens a menu while focused on a board cell, cancels the question and continues with the keyboard. Evidence: traced `design/SPEC.md:79` requires previous focus restoration, while `todo/01-minesweeper/TODO-01-minesweeper.md:605` compares encoded game bytes, which cannot establish view focus. Specify the return target for every dismissal and test the next keyboard action on that target.

9. **P2.** Window fitting has no refusal or recovery contract. Section lines 580 and 606 cover successful resizing only. Path: Windows refuses a requested size or constrains the restored window on another monitor. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:536` already requires resize-refusal handling for result transitions, and `src/session.c:100-108` samples actual placement. Require the new game to remain usable when resizing fails, reconcile layout and hit testing with actual bounds, and verify subsequent restore and relaunch.

10. **P2.** The menu appearance test accepts incorrect states. Section line 603 requires different rows for interaction states without checking the intended geometry or colours, and omits disabled presentation. Path: A keyboard or pointer user navigates the menus with Windows contrast or enlarged text enabled. Evidence: traced `design/SPEC.md:77,139` specifies the focus ring, control states, all four contrast themes and growing rows. Require independent assertions for the applicable state colours, ring dimensions, disabled behavior and enlarged-text layout. A row that merely changes to an arbitrary colour currently satisfies the stated distinction.

11. **P2.** The build order requires tests before their registration and input implementation. Section lines 595-597 require passing menu states and both confirmation answers before the keyboard and pointer work, while line 609 introduces the test program and frame registration afterward. Path: The implementer follows the numbered build order and reaches the dialog checkpoint without a registered executable or complete activation path. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:594-609`. Register the production sources, capture states and test target alongside their first implementation, then require the integrated acceptance checks after input routing exists.

LENS plan: findings  
HIGHEST: P1  
PLAN: gaps  
OVERALL: needs-attention

- Planned: gap 1 in the re-planned section
- Planned: gap 2 in the re-planned section
- Planned: gap 3 in the re-planned section
- Planned: gap 5 in the re-planned section
- Planned: gap 6 in the re-planned section
- Planned: gap 7 in the re-planned section
- Planned: gap 8 in the re-planned section
- Planned: gap 9 in the re-planned section
- Planned: gap 11 in the re-planned section
- Planned: gap 4 in the re-planned section, with the wider threat model
- Planned: gap 10 in the re-planned section; larger text stays with §26, which owns it for every control, and no menu entry is ever disabled
