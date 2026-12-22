# D01 T01 §18: Practice in the window

## Plan self-check:

1. The frame checkpoint fails today: squares draw no ring, the message is empty and the scene only reserves its height. Rings are read from pixels, moves are compared with the encoded game, heights with the client of before.
2. Refusals named: a refused solver answer shows the contract's sentence, a full history leaves the game alone, a refused window size scrolls to the message, a failed save shows the notice of §21, a sentence too long fails the frame.
3. No data is lost silently: switching practice goes through `game_replace` as in §15, every move of a hint is one undo step, and statistics are compared byte for byte.
4. Checked in the code: `practice_ask`, `practice_why`, `practice_apply` and `game_undo` in `engine/`, `im_window_set_min_size` and `im_window_set_client_size` in the SDK at 37bea67.
5. `src/window.c`, `play.c`, `menus.c`, `result.c`, `session.c`, `board_view.c`, `capture.c` and `tests/test_window.py` exist. `src/practice_view.c` and `tests/hint_tests.c` are created here and registered in the first build step.
6. The save format does not change: practice and its history are already in it. A hint is never saved.
7. Boundaries: widths 400 and the widest custom board, scales 100, 150 and 300 percent, one square and several, no history and a full one, the state before the first square, unsolvable saved boards, key repeat and double presses.
8. One UI thread owns the state. Saving keeps the lock and atomic replacement of §6 and §21.
9. Built on WSL and Windows with the pinned SDK. Native tests run on the SDK's private desktop with its process-tree teardown.
10. No new file, link or path is opened by this section. Tests use a private profile.
11. Every item names one action, a path or symbol, a check that can fail and a cheaper substitute. Sources are `design/SPEC.md`, `design/layout.json` and the page.
12. Recovery: pause, minimising, a lock, a save notice and an end of the program with a hint open each have a stated result and a test.
13. The threat model names Windows 11 on x64, mixed DPI, events in any order, changes at any moment, other programs and copies, a full disk, an end of the program, and saved games that cannot be solved as the one outside input.

## Plan review: none

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T04:48:51Z
- Candidate: 3bdc3de4837cdef67fc1c4ece95c75b99fba62f9
- Effort: medium
- Lenses: plan
- Skipped: astra (exited 1)
- Lines: 1
- Digest: d0e98b1c73c67d0f

No reviewer returned a plan review. This pass is not an approval.

## Plan review: none

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T04:49:41Z
- Candidate: 3bdc3de4837cdef67fc1c4ece95c75b99fba62f9
- Effort: medium
- Lenses: plan
- Skipped: astra (exited 1)
- Lines: 1
- Digest: d0e98b1c73c67d0f

No reviewer returned a plan review. This pass is not an approval.

## Plan review: none

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T04:50:26Z
- Candidate: 3bdc3de4837cdef67fc1c4ece95c75b99fba62f9
- Effort: medium
- Lenses: plan
- Skipped: astra (exited 1)
- Lines: 1
- Digest: d0e98b1c73c67d0f

No reviewer returned a plan review. This pass is not an approval.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T04:56:27Z
- Candidate: 3bdc3de4837cdef67fc1c4ece95c75b99fba62f9
- Effort: medium
- Lenses: plan
- Lines: 26
- Digest: 45f0d008f37a2732

1. **P1.** The move checkpoint rejects correct openings. §18 line 754 requires exactly the ringed squares to change. Path: A player accepts an opening hint that reveals a zero, or completes the board. Evidence: traced `engine/board.c:88-110,144-150` and `engine/store.c:118-126`. Opening can reveal surrounding squares automatically, and winning flags the remaining mines. Require exactly the indicated direct actions, compare the resulting board against the complete rules including automatic reveals and flags, and verify that one Undo reverses the entire group.

2. **P1.** The plan does not prove that practice moves and Undo survive a restart. §18 lines 754-755, 762, 764 and 766 test immediate reversal, window restoration and mode retention separately. Path: A player accepts a grouped hint, exits or is interrupted, resumes and presses Undo, or restarts after undoing a loss. Evidence: traced `src/session.c:170-197`, `engine/store.c:118-134,159-199,255-274`. Saving depends on the game revision, and the encoded history determines the next Undo. Require native restart tests after grouped moves, terminal moves and Undo, checking the restored history, next Undo, clock, statistics and absence of transient hints. Include failed save, retry and read-back of the recovered game.

3. **P2.** A refused hint action can leave an unusable message. §18 lines 721 and 754 specify unchanged game data when history is full but omit the refusal's visible outcome and recovery. Path: A long practice session has space for one ordinary move but insufficient space for a multi-square hint. Evidence: traced `engine/store.c:101-110` and `engine/practice.c:109-113`. The group can be refused even when `game_full` is false, and `practice_apply` clears the hint on failure. Require an understandable refusal, consistent marks and controls, no partial move, and successful recovery through Undo and another hint. Test both full and partially available history.

4. **P2.** The first hint instruction is wrong for deductions involving multiple numbers or no marked number. §18 lines 719 and 753 prescribe the singular sentence universally. Path: A player requests an overlap deduction or a deduction based on the remaining mine count. Evidence: traced `engine/reason.c:181-196` and `engine/practice.c:66-69`. The engine supplies three distinct instructions according to clue count. Require the window to display the returned instruction and test zero, one and multiple clues against their actual marks.

5. **P2.** The Undo checkpoint requires unavailable controls and conflicting message restoration. §18 line 755 requires each move to be reversed by all three routes and to restore the previous message and buttons. Path: A player undoes an ordinary flag or a hint move during play. Evidence: traced `src/result.c:113-134`, `src/play.c:92-95` and §18 line 721. Result Undo exists only on a result, and an accepted Undo must dismiss the hint. Split the matrix by available route, require both ordinary routes during play and all three on results, and explicitly check that Undo restores gameplay without resurrecting a hint.

6. **P2.** The cancellation checkpoint contradicts the running clock. §18 line 764 demands byte-identical encoded games across Cancel. Path: A player leaves the practice confirmation open while a game is running. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:576,578` and `engine/store.c:268-271`. Elapsed milliseconds are encoded and must advance during the question. Compare against an uninterrupted game at the same time, and separately require unchanged elapsed time for a paused game.

7. **P2.** Shortcut repeat and keyboard focus requirements lack decisive tests. §18 lines 723, 727, 756 and 763. Path: A keyboard player holds Ctrl+Z or H, navigates the hint with Tab and Shift+Tab, or closes a hint whose original control became disabled. Evidence: traced `src/play.c:165-176,190-225` and `src/window.c:408-426`. A single shortcut press and an H/Enter walk can pass with broken repeat handling, inaccessible Close, incorrect tab order or lost focus. Require repeat and release sequences, forward and reverse traversal, fallback focus, empty-history Undo and disabled Hint after either result.

8. **P2.** The practice switch can pass without creating the specified fresh game. §18 lines 717 and 764. Path: A player switches mode with an active timer, flags, undo history or a completed board. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:584`, `src/play.c:26-53` and `engine/store.c:15-25`. The checkpoint checks retained configuration and changed controls but never explicitly requires Ready, zero time, cleared cells and history, cleared result and hint, or a fresh revision saved before the first move. Assert all of these immediately and after relaunch.

9. **P2.** The rendering checkpoint misses pressed tiles and the actual hexagon hint presentation. §18 lines 751 and 753. Path: A player presses a marked square or asks for a hint on a hexagon board. Evidence: traced `design/SPEC.md:92`, `src/board_view.c:69-79,157-159`. Reading logical marks on both shapes and checking square rings cannot detect a missing hexagon fill or a ring left on a pressed tile. Require pixel checks for both hexagon fill states, pressed suppression, cancelled-release restoration and clearing on both shapes.

10. **P2.** The solver timing checkpoint does not exercise the admitted refusal path. §18 lines 719, 731, 757 and 765. Path: A player resumes an accepted practice position requiring more solver work than the configured budget. Evidence: traced `engine/reason.c:240-245`, `engine/practice.c:46-59` and `tests/practice_tests.c:255-258`. Successful generated-board walks and an ambiguous board do not exercise budget exhaustion. Force exhaustion through the window, verify bounded return, the specified refusal, no stale marks or action, unchanged game and continued input. Include a position that reaches the second solver pass.

11. **P3.** The first build milestone depends on later implementation. §18 lines 746-753 require the Practice hint state to pass before the explanation and action card are built. Evidence: traced `design/layout.json:666-669` and `src/result.c:113-134`. The reference already requires the explanation, Close and Open them. Move the real solver capture and minimum working hint card into the first milestone, or move its passing-frame requirement after those steps.

LENS plan: findings
HIGHEST: P1
PLAN: gaps
OVERALL: needs-attention

- Planned: gap 1 in 5703336
- Planned: gap 2 in 5703336
- Planned: gap 3 in 5703336
- Planned: gap 4 in 5703336
- Planned: gap 5 in 5703336
- Planned: gap 6 in 5703336
- Planned: gap 7 in 5703336
- Planned: gap 8 in 5703336
- Planned: gap 9 in 5703336
- Planned: gap 10 in 5703336
- Planned: gap 11 in 5703336

## Round 1: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T05:48:16Z
- Candidate: ebef6ac68e1a539e0c2dd49eadf20df6372df936
- Effort: medium
- Lenses: adversarial, integration, source-defect, consistency, quality, optimization
- Lines: 49
- Digest: 9152a7d24dea4c05

## adversarial: needs-attention

1. **P2.** A double tap can apply a hint unintentionally when the window cannot grow. `src/window.c:540`  
   Path: On a narrow practice board in a height-constrained window, double-tap Why? for a reason that wraps to three lines.  
   Evidence: traced. `src/window.c:327` increases scrolling by 40 logical pixels when the message grows from one to three lines. `src/window.c:540` adds that scroll to the input coordinates before `src/play.c:299` records the first release and `src/window.c:471` checks the second press. The same physical position consequently exceeds the 24-pixel tolerance in `src/dialog.c:115-118`. The action button remains under the finger because scrolling offsets its movement.

## integration: needs-attention

2. **P2.** A long press dismisses the hint without returning the window height. `src/window.c:575`  
   Path: Open a hint in a normal window, then hold a finger or pen on an unmarked covered square until it flags.  
   Evidence: traced. `view_tick` invokes `play_hold` at `src/window.c:575`. `src/play.c:289-292` commits the mark, and `src/play.c:121` closes the hint. This bypasses the height adjustment in `src/window.c:555-568`. The subsequent release sees an already closed hint. `src/session.c:107` then saves the enlarged height because `hint_open` is false.

3. **P2.** Maximizing with a hint open loses the original window height. `src/window.c:323`  
   Path: Open a hint in a normal window, maximize it, close the hint, then restore the window.  
   Evidence: traced. The maximized paint clears `growth` when the client height changes. Closing the hint can therefore return zero height at `src/window.c:559`. The normal placement still contains the enlargement, and `src/session.c:107` no longer subtracts it. The native test at `tests/test_window.py:398-406` maximizes before asking for a hint, missing this ordering.

## source-defect: needs-attention

4. **P2.** A disabled move replaces an existing hint with the full-history warning. `src/play.c:104-107`  
   Path: Fill practice history, request a hint, then attempt to open an already flagged square or chord a number with too few adjacent flags.  
   Evidence: traced. The full-history branch calls `hint_full` before checking whether the move could change anything. `engine/board.c:121-131` rejects these moves independently of capacity. The section's “End of a hint” contract requires a press that changes nothing to preserve the hint.

## consistency: needs-attention

5. **P2.** Switching from pointer to keyboard leaves focus on a removed Why? button. `src/practice_view.c:10-12`  
   Path: Click Hint, click Why?, then press Enter to perform the displayed move.  
   Evidence: traced. `src/window.c:467-474` sets pointer mode and focuses Why?. `src/practice_view.c:72-76` replaces Why? with the action button, but `focus()` skips the update in pointer mode. `src/play.c:246-251` accepts the obsolete focus, and key release invokes Why? again. `engine/practice.c:84-85` rejects the stale stage, causing `src/practice_view.c:79` to dismiss the hint without doing the move.

## quality: needs-attention

6. **P2.** The required walk omits the maximum custom mine density. `tests/hint_tests.c:144`  
   Path: Select the supported maximum custom board of 40 by 24 with 211 mines.  
   Evidence: traced. The walk uses 160 mines for every maximum-size custom board. `design/SPEC.md:97` permits 22 percent, and §18 requires both custom extremes. The timing and solver-budget assertions at `tests/hint_tests.c:154-156` can pass without exercising the densest supported boards.

7. **P3.** The interruption matrix substitutes an unchanged scale for a DPI transition. `tests/hint_tests.c:518`  
   The DPI case sends `.scale=1` against the initial scale and checks the existing message and marks without rendering at a different scale. It cannot detect failures caused by an actual DPI transition.

## optimization: approve

No measured target violation established. This was a read-only static review. I did not execute the Windows suite.

LENS adversarial: findings
LENS integration: findings
LENS source-defect: findings
LENS consistency: findings
LENS quality: findings
LENS optimization: clean
HIGHEST: P2
OVERALL: needs-attention

## Writer note: Round repairs

The tests are in `tests/hint_tests.c`. Repairs 1 to 5 were each taken out again, and the test named there failed. The walk of 6 failed before its repair. 7 was a gap in a test alone.

1. The two taps are compared where they fell on the window, without the page's scroll. `focus` taps Why? twice in a window 300 high, by mouse, touch and pen, and no move is made.
2. A tick sizes the window for what a long press closed. `owed` holds a finger on a square with a hint open.
3. The size of a maximized window no longer counts as the player's own, so the growth is kept, given back at the restore, and left out of the save until then. `owed` maximizes with a hint open, closes it there, saves and restores, also with a second hint open at the restore. The native walk in `test_chosen_sizes` does the first.
4. `board_allows` in `engine/board.c` says whether a move would change the board. `board_move` and the message about a full history both ask it. `full` presses a flagged square, an open one and a number with too few flags, and the hint stays.
5. An answer that replaces the focused button moves the focus on, for a pointer too. `focus` clicks Hint and Why?, then presses Enter, and the move is made.
6. The walk's last board has 211 mines. It found a position without an answer: the search needed 15,441,108 trials of 2,000,000. `reason` now settles what one or two numbers decide before the search. Over 40 such boards of each shape the most is 5,451 trials. `engine-tests` compares its answers with every possible board and catches seven faults planted in the new step.
7. The scale changes to 150 percent and back with a hint open, and both are drawn.

## Done-when check:

- Candidate: ab8ee05db5770b6ba12c5555e23fa375c86d62e1
1. [PASS] Register `src/practice_view.c` in `WINDOW_SOURCES` -> test_window.py test_hints and test_square_frames, test_check_native.py test_hint -> OK; Practice hint is one of 14 frames that match, and a message element moved by a pixel is refused
2. [PASS] Ring squares in `board_tile` and `paint_tile` -> hint-tests.exe through tests/test_window.py test_hints, part ringed -> OK: both rings and both hexagon fills are read from the pixels in both themes and in contrast at three scales, with the focus and a press
3. [PASS] Ask the real solver for the scene practice-hint -> check_native.py "Practice hint" --below-title in test_square_frames -> OK in both themes, with the solver's own marks and text
4. [PASS] Show the three steps of "Hint" above -> hint-tests.exe through tests/test_window.py test_hints, part rules -> OK: single, overlap and exact, opening and flagging, on both shapes, and no target before Why?
5. [PASS] Do the move from the message -> hint-tests.exe through tests/test_window.py test_hints, parts rules and full -> OK: the board of a twin game, one Undo takes it all back, and a full history says so and plays on after Undo
6. [PASS] Undo by button and Ctrl+Z -> hint-tests.exe through tests/test_window.py test_hints, part undone -> OK: opening, flag, chord, hint, loss and win by button, key and the result's Undo
7. [PASS] Answer H and Ctrl+Z in practice -> hint-tests.exe through tests/test_window.py test_hints, part keys -> OK: the same encoded game as the buttons give, and no change where the keys are left alone
8. [PASS] Say what to do before the first square -> hint-tests.exe through tests/test_window.py test_hints, part refusals -> OK: both sentences with Close alone, also for a budget spent in the first and in the second pass
9. [PASS] End a hint as "End of a hint" above says -> hint-tests.exe through tests/test_window.py test_hints, parts ended and owed -> OK: every line of the table with message, marks and height, also from the timer and from a maximized window
10. [PASS] Disable Undo, Hint and the message's buttons in pause -> hint-tests.exe through tests/test_window.py test_hints, part paused -> OK: disabled, skipped by Tab, dead to pointer and keys, and usable after Resume with the same hint
11. [PASS] Hold a reason of any length -> hint-tests.exe through tests/test_window.py test_hints, part lines -> OK: one to three lines inside the card at 400 and at the widest board, and a longer one fails the frame
12. [PASS] Give the message its height for every change -> hint-tests.exe through tests/test_window.py test_hints, parts sized and owed, and the native walk of test_chosen_sizes -> OK: the height of before returns, also when Windows refuses, the player sizes, or the window was maximized
13. [PASS] Save the window's height without a hint -> hint-tests.exe through tests/test_window.py test_hints, part stored, and the native walk of test_chosen_sizes -> OK: ended by close and by termination, it comes back at the height of before
14. [PASS] Keep the moves of hints and Undo through a restart -> hint-tests.exe, part restarted, at 28b8b97 -> OK: board, clock, scores and history equal a copy that never stopped, after the first restart and after a restart behind every Undo, also after a failed save and its retry
15. [PASS] Move the focus as "Focus" above -> hint-tests.exe through tests/test_window.py test_hints, part focus -> OK: a board finished by keys, both directions of Tab, and a double tap that makes no move, also where the page scrolls
16. [PASS] Switch practice from the entry in `choose` -> hint-tests.exe through tests/test_window.py test_hints, part switched, and the native walk of test_chosen_sizes -> OK: on and off from five states by pointer and keys, clients of 400 and 360, and the mode kept after a relaunch
17. [PASS] Finish boards by hints through the window -> hint-tests.exe through tests/test_window.py test_hints, part walk -> OK: 29917 hints followed, the slowest answer 3066 microseconds, the most trials 4727 of 2000000, with 211 mines on the largest board
18. [PASS] Leave practice out of the statistics -> hint-tests.exe through tests/test_window.py test_hints, part counted -> OK: the scores are the same bytes after ten wins, three losses and an undo out of each, and the foot is read back

## Completion review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T06:30:17Z
- Candidate: ab8ee05db5770b6ba12c5555e23fa375c86d62e1
- Effort: low
- Lenses: plan-delivery, record
- Lines: 42
- Digest: 7331383f626aa231

## Part 1: Completeness

Reviewed `ab8ee05db5770b6ba12c5555e23fa375c86d62e1` against D01 T01 §18. Static review only. The Windows tests were not rerun.

1. **present** Registration and frame comparison. `tests/test_window.py:76-93`, `tests/test_check_native.py:156`.
2. **present** Square rings and hexagon fills. `tests/hint_tests.c:837`, `ringed`.
3. **present** Solver-driven capture. `src/capture.c`, `test_square_frames`.
4. **present** Three-stage hint presentation. `tests/hint_tests.c:85-116,165`.
5. **present** Grouped hint actions and full-history refusal. `tests/hint_tests.c:112-115,315`.
6. **present** Undo routes including completed games. `tests/hint_tests.c:363`, `undone`.
7. **present** Keyboard commands and prohibited states. `tests/hint_tests.c:439`, `keys`.
8. **present** First-move, contradiction and exhausted-budget messages. `tests/hint_tests.c:221`, `refusals`.
9. **present** Hint lifecycle across interruptions. `tests/hint_tests.c:513,644`.
10. **present** Paused controls. `tests/hint_tests.c:489`, `paused`.
11. **present** Reason wrapping and overflow rejection. `tests/hint_tests.c:931-965`.
12. **present** Window growth and restoration. `tests/hint_tests.c:583,644`, `tests/test_window.py:376-409`.
13. **present** Saving placement without hint height. `tests/hint_tests.c:684-696`, `tests/test_window.py:375-384`.
14. **missing-in-scope** Restart verification omits scores and the subsequent Undo after restarting an already undone game. `tests/hint_tests.c:16-33,706-739`.
15. **present** Focus traversal and double-activation protection. `tests/hint_tests.c:743`, `focus`.
16. **present** Practice switching and minimum widths. `tests/hint_tests.c:968-1014`, `tests/test_window.py:340-384`.
17. **present** Solver walks and performance thresholds. `tests/hint_tests.c:142-159`.
18. **present** Practice statistics isolation during play. `tests/hint_tests.c:1017-1042`.

The open Commit checkbox and implementation-order stamp are excluded as instructed.

## Part 2: Excellence

**Comparator:** Minesweeper Online's learning and hint experience. Competitive performance and usability comparisons fall outside this pass's scheduled lenses.

1. **in-scope** Demonstrate recovery without losing existing statistics or subsequent undo history. Target byte-identical scores and identical next-Undo results against an uninterrupted game for every required restart scenario.

## Gap list

1. **P2.** Restart evidence overstates the persistence regression coverage. `missing-in-scope`, `in-scope`.
   Class: practice-restart-verification
   Path: A player with existing statistics completes a practice hint, wins or loses, undoes the move, closes the application or experiences termination, then resumes and undoes again.
   Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:767` requires score preservation and equivalent subsequent Undo. `tests/hint_tests.c:16-33` excludes scores from both snapshot and comparison. Lines 724-728 restart after Undo without exercising another Undo against an uninterrupted twin. Lines 729-738 similarly check recovery after retry without comparing scores. The working-tree done-when record claims these comparisons passed. Seed nonzero scores, compare them after each restart and retry, and exercise the next Undo against an uninterrupted twin before awarding the checklist item. This is a confirmed verification gap, not demonstrated runtime data loss.

LENS plan-delivery: findings
LENS record: findings
HIGHEST: P2
COMPLETION: gaps

- Implemented: gap 1, scores and every Undo compared with an uninterrupted twin after each restart and retry, in 877ac44 at tests/hint_tests.c:713 and :734; hint-tests.exe restarted -> exit 0, and lost scores and a lost log planted in engine/store.c are both caught

## Reconciliation review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T06:37:25Z
- Candidate: 877ac446b6a3cf58ada66e19338ec205f249cc62
- Effort: low
- Lenses: adversarial, integration, plan-delivery, record
- Lines: 17
- Digest: 00f735d74a416e15

1. **open, P2.** The post-Undo restart still uses a previously restarted game as its reference (recurring: completion, reconciliation 1).
   
   Class: practice-restart-verification
   
   Path: A player accepts hints, wins or loses, restarts, undoes the last move, restarts again and presses Undo.
   
   Evidence: traced `tests/hint_tests.c:759-762`. The first restart and Undo happen before `copy(&kept)`. Any corruption introduced by that restart or Undo becomes part of the expected state. The subsequent comparison at `tests/hint_tests.c:713-724` cannot distinguish that corruption from correct recovery. The original pre-move comparison was also removed. Preserve an independent twin before the first restart and undo it independently before comparing the second restart. The passing result recorded at `docs/reviews/01-minesweeper/D01-T01-s18.md:260` therefore overstates coverage of the unchanged obligation at `todo/01-minesweeper/TODO-01-minesweeper.md:767`. The score comparisons and retry coverage are improved.

The repair changes only the test file. The section contract is unchanged. No separate production regression was introduced.

LENS adversarial: findings
LENS integration: clean
LENS plan-delivery: findings
LENS record: findings
HIGHEST: P2
RECURRING: 2
RECONCILIATION: gaps

- Implemented: gap 1, one reference taken before the first restart and before a failed save, moved only by the engine after that, with a restart after every Undo, in 28b8b97 at tests/hint_tests.c:717; hint-tests.exe restarted -> exit 0, and four faults planted in engine/store.c and src/play.c are each caught while the unchanged code passes in the same harness

## Writer note: redesign for practice-restart-verification

The first repair took its reference from a game that had restarted already, so whatever that restart lost was expected. `outlived` closes the class: a reference is copied once per game, before anything can go wrong, and no line after that reads the game under test into it.

## Reconciliation review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T06:45:29Z
- Candidate: 28b8b9779ee2a1fbd908024ef0ebe737636da0a5
- Effort: low
- Lenses: adversarial, integration, plan-delivery, record
- Lines: 15
- Digest: 638ac57ae3f91456

1. **closed.** Practice restart verification now uses an uninterrupted reference.
   
   Class: practice-restart-verification
   
   Evidence: `tests/hint_tests.c:709` seeds nonzero scores for both shapes. `tests/hint_tests.c:728-736` establishes an independent twin before restart or failed save. `tests/hint_tests.c:744-750` compares scores, history, encoded game and elapsed time after every restart, advancing the twin independently through every Undo. `tests/harness.h:256-260` confirms the encoded-state and clock comparisons. Both the completion gap and reconciliation 1 gap are closed. The implementation record at `docs/reviews/01-minesweeper/D01-T01-s18.md:291` identifies the resolving commit, passing test and four detected fault injections.

The complete repair changes only `tests/hint_tests.c:706-759`. The obligation at `todo/01-minesweeper/TODO-01-minesweeper.md:767` is unchanged. No new defect or weakened requirement found. Windows execution results were supplied and were not independently rerun.

LENS adversarial: clean
LENS integration: clean
LENS plan-delivery: clean
LENS record: clean
HIGHEST: none
RECURRING: none
RECONCILIATION: complete
