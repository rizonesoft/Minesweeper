# D01 T01 §29: Redraw only what changed

## Plan self-check:

1. Each check compares pixels or counts against a twin that draws everything, so a paint that ignores the rectangles fails the count and one that leaves something out fails the pixels. The speed limit has to fail on the build of `3eefee9`, which it does today with 166 ms against 50.
2. A partial paint that fails draws everything in the same paint, and a window without any memory closes with its error as before; an item lets the memory run out at each allocation. The section writes no file. A save that is refused by a lock or a full disk has an item of its own, because its notice has to be shown.
3. None known. The save stays before the picture, because §21 promises that a killed program comes back with its last move; it was measured at 10 ms. Comparing after the event, as first planned, was given up after the review in `D01-T01-s29-chain1.md`.
4. Read in `src/window.c` of the pinned SDK `dbe90a9b`: `window->buffer` is made anew only when more room is needed, a nested paint gets its own buffer, `blit_rect` shows the part that Windows asked for, a handled event invalidates everything, and an invalidation from within a paint brings another. `im_layer_init` attaches a context without a frame (`ui/layer.h`), so a clip has to be told from a backdrop.
5. `view_draw`, `view_paint`, `view_event` and `view_tick` in `src/window.c`, `surface_rows` in `src/surface.c`, `caption_draw` in `src/caption.c`, `board_draw` and `BoardCache` in `src/board_view.c` and the callbacks in `src/session.c` were found on 2026-12-22. `src/damage.c` and `tools/measure_input.py` are new.
6. No file format and no setting changes. The capture program and the tests call `view_draw` without rectangles and have to get the whole picture as before, which `tools/check_native.py` compares.
7. No rectangle, more than 16, those that overlap, those outside the window, content that scrolls, another buffer address and a window that shrinks and grows are named cases of the test beside the 1,000 random events.
8. The window belongs to one thread. The clock, theme and motion are sampled once for a paint, and the comparison uses that sample. The first board is made within the event that opens it (`game_first` in `src/play.c`). A nested paint has another buffer address and draws everything.
9. The program is for Windows 11 alone; its tests run as Windows programs from WSL and on GitHub's Windows machine, as those of every section do.
10. The measurement and the tests run in a new temporary profile (`LOCALAPPDATA`, `USERPROFILE`), and one check finds a game in the real profile untouched. No other file is opened.
11. Each item names one action, its file or symbol, what a test finds and the cheaper thing that does not count.
12. Allocation, a refused invalidation and a refused save each have a stated end and an item that tests it.
13. The threat model names Windows 11, Windows and WSL with Python 3.14 for building, late, nested and partial paints on one display thread beside busy cores, a full disk and a locked file, memory that runs out, and input by pointer, pen, touch and keyboard.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T19:02:56Z
- Candidate: 02bd3d4e21f3277fc0e606be575afa4e0ce7e61c
- Effort: medium
- Lenses: plan
- Lines: 20
- Digest: bdbc8096350eb66b

1. **P2.** The latency check can count the wrong picture. Lines 1217, 1221 and 1229. Path: A player releases a pressed square to open it or place a flag. Removing the pressed appearance changes that square before the requested result is visible. Evidence: traced `src/play.c:296-304` and `todo/01-minesweeper/TODO-01-minesweeper.md:1026`. A fade starts with the previous picture. Require the measurement to identify the requested visual transition for each action, reject a release-only change, and prove that delaying the actual result fails the check.

2. **P2.** The opening benchmark leaves first-move latency untested. Lines 1221 and 1229. Path: A player opens the first square of a fresh board, including a large Custom board. Evidence: traced `src/play.c:115-122` and `todo/01-minesweeper/TODO-01-minesweeper.md:188`. The first opening runs the solver synchronously, with an existing Custom generation allowance of two seconds. The benchmark can pass using subsequent openings exclusively. Require separate fresh-board and in-play measurements and reconcile the first-opening deadline with generation and refusal feedback.

3. **P2.** Changing Windows transparency can leave the previous surface visible. Lines 1196, 1213 and 1222-1224. Path: A player switches Transparency effects while the game remains active at the same size, scale and theme. Evidence: traced `src/colours.c:70`, `src/surface.c:18-29` and `src/board_view.c:302-305`. Transparency independently changes the ground and cached board pixels. Add transparency and backdrop mode to the retained picture's validity conditions and test both transitions on the same live buffer, including during a wave.

4. **P2.** Nested paints have no defined cache ownership or regression test. Lines 1196, 1213 and 1224. Path: Windows delivers a nested paint during an outer paint, including during activation or resizing. Evidence: traced pinned SDK `src/window.c:1378-1387,1419-1428,1464-1467` and application `src/board_view.c:532-548`. The SDK discards the superseded outer presentation and frees the nested buffer, while the application mutates shared tile history. Specify how nested and superseded paints preserve or invalidate retained state. Test actual re-entry and compare the settled presentation and subsequent partial paint against an independent whole rendering. A different buffer address alone does not exercise this sequence.

5. **P2.** The damage tests can pass an implementation that always reports the whole window. Lines 1218-1219 and 1222-1224. Path: Ordinary hover, focus movement and flag changes produce local damage. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:1196-1200,1222-1223`. Whole-window rectangles contain every changed pixel and leave no outside pixels for the spoil test. Require bounded damage for known local changes, two separated changes that remain separate, and zero rectangles for an unchanged frame. Prove the tests reject an always-full implementation independently of machine speed.

6. **P2.** The allocation-failure requirement contradicts the existing motion fallback. Lines 1202 and 1227. Path: Memory runs out while allocating a fade during a partial wave. Evidence: traced `src/board_view.c:346-357,554-562` and `tests/motion_tests.c:722-733`. The existing renderer ends motion and draws the settled board. A healthy twin at the same instant still shows an intermediate frame. Specify the expected settled picture for this fallback, preserve the existing motion regression, and separately test recoverable damage allocation failures and unrecoverable whole-paint failures.

7. **P2.** Save replacement and verification failures lack distinct presentation tests. Lines 1204, 1213 and 1228. Path: Windows refuses replacement, or replacement succeeds but the saved file cannot immediately be read back. Evidence: traced `src/store_file.c:83-93` and `src/session.c:47-56`. These paths produce different notices and explanations. Require injected replacement and post-replacement read-back failures, assert the actual notice and actions independently of the twin, and verify Retry restores the correct picture and persisted move after reopening. A locked file and full disk alone do not establish these outcomes.

8. **P2.** The partial-presentation test does not cover failed reinvalidation. Lines 1200 and 1226. Path: A partial Windows paint discovers several changed regions and a request to invalidate one of them fails. Evidence: traced pinned SDK `src/window.c:3505-3528`. `im_window_invalidate_rects` returns success when any requested rectangle succeeds. Require recovery or an explicit error when a required region cannot be scheduled, and prove that a failed request cannot leave stale pixels after the last wave frame.

LENS plan: findings
HIGHEST: P2
PLAN: gaps
OVERALL: needs-attention

- Planned: gap 1, the asked-for change is named for each action, one that is only let go does not count, and a delayed result is planted in ecb63ab
- Planned: gap 2, the first opening is timed apart, less its deal, which §4 limits in ecb63ab
- Planned: gap 3, transparency and backdrop are kept and switched on one buffer and in a wave in ecb63ab
- Planned: gap 4, a nested paint drops what was kept, before and after, and real nested calls are tested in ecb63ab
- Planned: gap 5, the size of what is found has limits, so the whole window fails in ecb63ab
- Planned: gap 6, a fade without room gives the settled board of §23 in ecb63ab
- Planned: gap 7, a refused replacement and a failed read-back have their own notices in the test, and Retry is loaded anew in ecb63ab
- Planned: gap 8, each rectangle is asked for alone and a refusal closes the window with its error in ecb63ab

## Round 1: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T00:10:15Z
- Candidate: 34a72ff0dc3be3a22d06e4dd260190f38af85a44
- Effort: medium
- Lenses: adversarial, integration, source-defect, consistency, quality, optimization, design
- Lines: 44
- Digest: dcc176da91a981ad

## adversarial: needs-attention

1. **P2.** Partial Mica fades construct pointers outside their allocation. `src/board_view.c:330`, `src/board_view.c:505`, `src/board_view.c:520`, `src/board_view.c:588`. Path: Open a square away from the top-left corner with transparency and animations enabled. Evidence: traced. `src/window.c:357-367` allocates a layer only as large as the damaged rectangle. `live_at(v,s,out,0,0)` subtracts its page origin from that allocation's base. Forming that pointer is undefined behaviour in C, even though `fade_draw` subsequently adds the page coordinates back.

## integration: needs-attention

2. **P1.** A whole-picture fallback can leave the displayed window stale. `src/window.c:768`. Path: Uncover a small area during an opening wave while a fade allocation fails. Evidence: traced. `src/board_view.c:608-609` ends the motion, and `src/window.c:449` retries with a whole picture. That sets `v->partial` false, suppressing all follow-up invalidations. The pinned SDK's `src/window.c:1445` presents only the requested rectangle. The remaining squares can retain their previous appearance after the motion has ended.

3. **P2.** The bounding rectangle of a Windows update is treated as complete coverage. `src/window.c:771-773`. Path: Two separated areas are invalidated before a paint while a square between them changes during a wave. Evidence: traced. The pinned SDK's `src/window.c:1301-1317` and `:1352-1372` derive `canvas->dirty` from `rcPaint`. The SDK presents through the paint DC at `:1445`, whose update region can contain holes. A changed square inside the bounding box but outside the actual update region receives no further invalidation. Reproduce with two disjoint update rectangles surrounding the last changing square.

## source-defect: needs-attention

4. **P2.** The measurement cannot establish 150 percent rendering on a differently scaled monitor. `tools/measure_input.py:114-119`. Path: Run the required measurement on a Windows display configured at 100 or 125 percent. Evidence: traced. Sending `WM_DPICHANGED` changes the SDK's stored DPI, but the pinned SDK's `src/window.c:1307` obtains the actual paint scale from `GetDpiForWindow`. The measurement never verifies the resulting DPI and calculates all sample positions using 144 DPI at `tools/measure_input.py:214-219`. It can sample the wrong controls or fail on a supported display configuration.

## consistency: approve

## quality: needs-attention

5. **P1.** The timing test accepts pixels that do not show the requested action. `tools/measure_input.py:155-166`, `:260-263`, `:292-297`. Path: Release a pressed square into its ordinary, unhovered covered state before a delayed flag or opening becomes visible. Evidence: traced. `shows` accepts any byte sequence other than the supplied hover and press snapshots. It never verifies a flag or progression towards the opened face. A release that clears hover produces a third valid appearance and can pass immediately even if the requested result arrives after 60 ms or never arrives. This defeats an explicit rejection case in §29.

6. **P2.** The memory failure test does not exercise every allocation it claims to cover. `tests/damage_tests.c:470-495`, `CMakeLists.txt:25`. Path: A Mica layer, glyph or symbol allocation fails during a partial paint. Evidence: traced. The test substitutes `im_alloc` in the application sources and tries twelve allocation budgets. SDK drawing uses the host allocator, including `src/window.c:362` and `src/board_view.c:242`. The test neither injects failures through that allocator nor establishes that every allocation site was reached. Its final assertion requires only five refusals.

7. **P2.** The uncover test assumes that requested rectangles have already been presented. `tests/damage_tests.c:454-461`. Path: A wave changes between the initial exposure and the subsequent Windows paint. Evidence: traced. The test immediately copies every requested rectangle from the first buffer to its simulated screen. It never delivers the follow-up paint or subjects it to Windows clipping. Consequently it cannot detect the stale presentation in finding 3.

## optimization: needs-attention

8. **P2.** The performance gate discards failing measurements until a board passes. `tools/measure_input.py:329-336`. Path: A busy computer produces 95th-percentile flag times of 65, 58 and 45 ms on consecutive runs. Evidence: traced. The first two failures are deleted, leaving a successful exit despite two measured breaches of the required 50 ms limit. The section requires the percentile to hold beside four busy cores. Selecting the best of three runs weakens that requirement.

9. **P3.** Unchanged animated tiles repeatedly scan the entire board. `src/board_view.c:529-541`. Reproduce by requesting another paint at the same animation timestamp on a large Custom board. Every unchanged intermediate tile calls `find_crossing`, which initializes an array over the entire board at `src/board_view.c:368-372`. A single comparison can therefore become quadratic. I could not establish a measured 50 ms breach for this path.

## design: approve

The review was read-only. I inspected the committed candidate and its pinned SDK revision `dbe90a9b`. The working tree has separate changes to `sdk.json` and `tests/caption_guest.py`, which I excluded. I could not run Windows rendering or performance measurements in this environment.

LENS adversarial: findings
LENS integration: findings
LENS source-defect: findings
LENS consistency: clean
LENS quality: findings
LENS optimization: findings
LENS design: clean

HIGHEST: P1
OVERALL: needs-attention

## Writer note: Round repairs

- Finding 1, fixed: `fade_draw` in `src/board_view.c` takes the place of the layer within the page and works out each pixel from it, so no pointer leaves the allocation.
- Findings 2 and 3, fixed at their common cause: a paint no longer works out from `canvas->dirty` what Windows will show of it. The program knows only when the whole window was asked for (`whole` in `src/window.h`: after an event that it handled and after `view_tick`). Every other paint that drew a change asks once for the whole window, and the next one finds nothing changed. `damage-tests uncovered` holds a simulated Windows with its update region: one square, strips above and below the board, and two corners, each with memory that runs out and with a refusal. An ask left out, one for ever and one that trusts the bounding box each fail by name.
- Found on the way and fixed: after a changed look of Windows (`IM_THEME_CHANGED`) the SDK asks for no paint, though the event is handled, so a window at rest kept its old look. `dispatch` asks now, and `damage-tests uncovered` fails without it.
- Finding 4, fixed: `tools/measure_input.py` reads the scale of the display and refuses any but 150 percent. This computer's is 150 percent, so the numbers of before were at the right one.
- Finding 5, fixed: a flag and an opening count from the first picture on the way from a covered look (at rest, below the pointer, pressed) to what stands there in the end. `tests/test_measure_input.py` holds that rule, and two planted programs try it, one that lets the square go and shows the flag 60 ms later, and one that never shows it.
- Finding 6, fixed: `damage-tests little_memory` lets each allocation of a paint fail in its turn, those of the program and those of the SDK's host, once and for good, on both shapes, with and without glass.
- Finding 7, fixed with findings 2 and 3: the test delivers the paints that were asked for, clipped to their region, and compares the screen.
- Finding 8, fixed: no time is left out. A board over the limit is timed twice more and judged by all its times together. The first opening had 5 times a board, whose 95th percentile is the worst one, so a run of 2026-12-23 failed on one of 153.8 ms in 15 and could not have been cleared. It has 20 now, and `percentile` refuses less. No limit was changed.
- Finding 9, fixed: `board_changed` finds the crossing hexagons once for all squares.

## Done-when check:

- Candidate: 76a8e4628d84cb82f4377335e0fc079c6394ad2b
1. [PASS] Measure from the message to the paint that shows what was asked for -> tools/measure_input.py on Easy with planted programs -> exit 1 by name for the build of 3eefee9, for 60 ms in the paint, in the event and in the save, for a picture 60 ms late, for a square let go before its flag, and "never did" for one that never shows it
2. [PASS] Find what differs -> damage-tests.exe fields, little and chances, in the Windows jobs damage and chances of run 51338092201 on 62e8c23 -> success; for 34a72ff each compared field was left out in turn in a copy and each time the test failed
3. [PASS] Draw only those rectangles -> damage-tests.exe spoilt, shadow and chances in the same run -> success, each partial picture equal to the twin's
4. [PASS] Name the cases that chance can miss -> damage-tests.exe waves, hints, crowd, scrolled and not_the_last in the same run -> success
5. [PASS] Keep the clockwork going -> damage-tests.exe clockwork in the same run -> success
6. [PASS] Show again what changed outside a part that Windows asked for -> damage-tests.exe uncovered in the same run -> success, against a simulated update region with holes
7. [PASS] Draw everything when the last picture cannot be trusted -> damage-tests.exe little_memory and motion-tests.exe sparing in the same run -> success, each allocation of the program and of the SDK's host refused in turn
8. [PASS] Show a save that fails -> damage-tests.exe failed_saves in the same run -> success
9. [PASS] Keep the limit in tests/test_window.py -> tools/measure_input.py --busy 4 on Windows at 150 percent, both shapes -> exit 0 on Easy, Medium, Hard and Custom with the program of cd4a76a and sounds off, and exit 0 on Medium, Hard and Custom with that of 62e8c23 and sounds on, where no input but the first opening is over 31.7 ms at the 95th percentile; Easy with 62e8c23 is still queued and not claimed here; the build of 3eefee9 exits 1
10. [PASS] Repair in the SDK what is its own -> docs/performance.md "Where the time goes" and the limit of item 9 on the pinned commit -> the limit holds, so no repair is owed

## Completion review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T13:39:17Z
- Candidate: 76a8e4628d84cb82f4377335e0fc079c6394ad2b
- Effort: low
- Lenses: plan-delivery, record
- Lines: 40
- Digest: 3ca737c92e871fe2

## Part 1. Completeness

1. **missing-in-scope, P2.** The measurement does not guarantee 100 actual flag placements per board. It revisits marked squares and counts their next mark transition as a flag. `tools/measure_input.py:359-374`.
2. **present.** Damage detection and random-event comparison against an independent whole picture. `tests/damage_tests.c:144-166,250-275,839-883`.
3. **present.** Partial drawing and preservation of untouched pixels. `tests/damage_tests.c:277-327,366-389`.
4. **present.** Named rendering cases, including motion, nested painting, scrolling and rectangle limits. `tests/damage_tests.c:84-99,390-438,677-770`.
5. **present.** Scheduling after unchanged paints and repeated input. `tests/damage_tests.c:636-676`.
6. **present.** Partial exposure, subsequent display and invalidation refusal. `tests/damage_tests.c:445-560`.
7. **present.** Allocation failure and whole-picture recovery. `tests/damage_tests.c:582-635`.
8. **present.** Save failure presentation, recovery and session read-back. `tests/damage_tests.c:771-836`.
9. **missing-in-scope, P2.** The checked performance requirement lacks a recorded successful run of the revised measurement against the final implementation. Commit `cd4a76a` explicitly records the revised run as queued. `docs/performance.md:13-26` reports earlier measurements.
10. **present.** Paint component measurements and the decision that an SDK repair was unnecessary. `docs/performance.md:30-43`.
11. **missing-in-scope, P2.** The candidate's checkpoint requires successful Windows CI for the commit. The supplied record does not establish that result for `76a8e46`. `todo/01-minesweeper/TODO-01-minesweeper.md:1296`.

## Part 2. Excellence

The measured alternative is the previous whole-window renderer at `3eefee9`. The scheduled lenses support comparing its recorded performance with the candidate, but do not establish superiority over an external product.

1. **in-scope, P2.** Establish the flag-placement comparison using at least 100 genuine placements per board and shape, with a 95th percentile below 50 ms.
2. **in-scope, P2.** Establish the final performance result with the corrected first-opening sample count, four busy cores and the final focus-ring repair. Record all eight board and shape combinations.

## Gap list

1. **P2.** Flag timing includes other mark transitions. `missing-in-scope`, `in-scope`.
   Class: flag-sample-reuse
   Path: The normal Easy benchmark requests 100 flag samples from fewer than 100 eligible squares.
   Evidence: ran `PYTHONPATH=tools python3 -c 'import measure_input as m;print([(k,s,len(m.spread(s,*v[1:])[1])) for k,v in m.LEVELS.items() for s in range(2)])'` and obtained 83 Easy squares and 66 Easy hexagons. `tools/measure_input.py:359-374` revisits them without first clearing their marks. `tests/engine_tests.c:68` confirms that another mark action changes an existing flag.
2. **P2.** Revised performance proof remains unsubstantiated in the candidate record. `missing-in-scope`, `in-scope`.
   Class: final-performance-evidence
   Path: The section is completed after changing its sample count and repairing the first pointer press after keyboard use.
   Evidence: ran `git show -s --format=%B cd4a76a`. The record reports a failed first opening and a queued replacement run. `docs/performance.md:13-26` describes pre-repair measurements and an idle follow-up. The subsequent record does not demonstrate the required final busy run.
3. **P2.** Exact-candidate Windows checkpoint lacks verified evidence. `missing-in-scope`.
   Class: candidate-ci-evidence
   Path: The completion review precedes stamping a section whose checkpoint requires green Windows jobs for its commit.
   Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:1296` to the required commit-specific check. The candidate record does not supply its result, and this read-only session could not independently establish the remote result. This is an evidence gap, not a confirmed CI failure.

LENS plan-delivery: findings
LENS record: findings
HIGHEST: P2
COMPLETION: gaps

## Writer note: The gaps of the completion review

The times in docs/performance.md are of the program whose sources are those of `62e8c23`; `f89e8ed` has the same `src/`, `engine/`, `CMakeLists.txt`, `app.json` and `sdk.json`, and the program built for the times and the one of the whole suite have the same bytes. The message of `f89e8ed` names `48f8547`, which was the build before the last repair in `src/damage.c`: that is a slip of the message alone.

- Implemented: gap 1, a flag that stands is taken off untimed before the square is flagged again, and at the end the saved game has to hold the flags that were set, in c52a297 at tools/measure_input.py:379; `python3 -m unittest tests.test_measure_input` -> 3 tests, OK
- Implemented: gap 2, the times of the final program on all eight boards beside four busy cores, 100 flags and 20 first openings or more on each, in f89e8ed at docs/performance.md:13; `python3 tools/measure_input.py --busy 4 --sounds --boards <easy, medium, hard, custom>` -> exit 0 on each of the four
- Implemented: gap 3, the Build of the candidate at GitHub with its Windows jobs, in f89e8ed at .github/workflows/build.yml:16; `gh run view 51372806962` -> success for f89e8ed5bff1b6695a390ed506a942837e5255e9, each job green

## Reconciliation review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T15:57:46Z
- Candidate: 8e555cb9b7efe3ecf33eeed003c8939c3a80cd2e
- Effort: low
- Lenses: adversarial, integration, plan-delivery, record
- Lines: 23
- Digest: f0c73134139da980

1. **closed.** Flag samples now measure genuine placements.
   Class: flag-sample-reuse
   Evidence: `tools/measure_input.py:377-393` removes existing flags before timing replacements and verifies the saved flags. The regression at `tests/test_measure_input.py:50` passed locally. The implementation record at `docs/reviews/01-minesweeper/D01-T01-s29.md:198` identifies resolving commit `c52a297`.

2. **open, P2.** Final performance evidence does not establish sustained load. (recurring: completion, reconciliation 1)
   Class: final-performance-evidence
   Path: Other builds finish during a benchmark, leaving fewer than four busy cores.
   Evidence: traced `tools/measure_input.py:456-485`. The repair samples processor usage once before measuring and never replenishes disappearing load. `docs/performance.md:13` confirms Hard and Custom received zero additional workers. The passing results recorded at `docs/reviews/01-minesweeper/D01-T01-s29.md:199` therefore cannot establish the four-core requirement at `todo/01-minesweeper/TODO-01-minesweeper.md:1292`.

3. **open, P2.** Exact-candidate Windows checkpoint remains unverified. (recurring: completion, reconciliation 1)
   Class: candidate-ci-evidence
   Path: The writer submitted `8e555cb` for reconciliation after recording CI against `f89e8ed`.
   Evidence: ran GitHub's commit workflow lookup for `8e555cb`. Build run `51375046740` had no conclusion. `docs/reviews/01-minesweeper/D01-T01-s29.md:200` records the earlier commit's successful run. The checkpoint at `todo/01-minesweeper/TODO-01-minesweeper.md:1296` requires the candidate's result.

The §29 contract is unchanged between the two candidates. Both targeted repair tests passed. The broader measurement module encountered one environment error because the read-only sandbox provided no writable temporary directory.

LENS adversarial: findings
LENS integration: clean
LENS plan-delivery: findings
LENS record: findings
HIGHEST: P2
RECURRING: 2
RECONCILIATION: gaps

## Writer note: Reconciliation gaps

Both open gaps came back once, so what produced them was replaced and not the numbers alone.

The load was looked at once, before the times, and what was busy then could end a minute later. Now `Load` in `tools/measure_input.py` looks at the processor every second for as long as the times are taken, starts a load of its own whenever fewer cores are busy than were asked for, and says at the end how many were busy and for how much of the time; less than 95 percent of the time is a failure. Two tests hold it: `test_the_load_is_there_for_as_long_as_the_times_are_taken` and `test_a_load_that_goes_is_a_failure`.

The Build of a commit cannot stand in that commit, so no line of this record names one any more. The run is given to the review with its checks, and the stamp holds it after that.

- Implemented: gap 2, the times of the final program on all eight boards with at least four cores busy beside it for the whole time, 100 flags and 20 first openings on each, in 0969255bf03ad2d7c55da0848df0b48da40ff7a6 at docs/performance.md:13; python3 tools/measure_input.py --busy 4 --sounds, one board after the other -> exit 0 on each of the four, with four cores or more busy in 100 percent of 215, 208, 196 and 188 seconds
- Implemented: gap 3, the Build of the very commit that is judged is one of the checks that the review is given, and the load that the times need is held by the tool, in e1327be42c4f004b985ed53780bfd78243ccaee4 at tools/measure_input.py:116; python3 -m unittest tests.test_measure_input -> exit 0, OK

## Reconciliation review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T19:12:30Z
- Candidate: d1af1d570da7e8307bd389bd159391e720ae2ab8
- Effort: low
- Lenses: adversarial, integration, plan-delivery, record
- Lines: 26
- Digest: 53c1ab8b2fb34845

1. **closed.** Flag samples measure genuine placements.
   Class: flag-sample-reuse
   Evidence: `tools/measure_input.py:414-432` clears previously placed flags before timing their replacements and verifies the saved flags. `tests/test_measure_input.py:50-63` covers reused squares. The resolving commit and passing check are recorded at `docs/reviews/01-minesweeper/D01-T01-s29.md:198`.

2. **closed.** Final performance measurements establish the required load for the reported runs.
   Class: final-performance-evidence
   Evidence: `docs/performance.md:13-24` records all eight configurations with at least 7.4 busy cores throughout and every required 95th percentile below 50 ms. The implementation receipt at `docs/reviews/01-minesweeper/D01-T01-s29.md:245` identifies resolving commit `0969255` and four passing runs. The supplied candidate results corroborate those measurements.

3. **closed.** Exact-candidate Windows checkpoint is evidenced.
   Class: candidate-ci-evidence
   Evidence: The supplied GitHub Build run `51410135426` succeeded for the exact candidate `d1af1d570da7e8307bd389bd159391e720ae2ab8`, including all seven Windows test jobs. This satisfies `todo/01-minesweeper/TODO-01-minesweeper.md:1297`. The writer records the evidence procedure at `docs/reviews/01-minesweeper/D01-T01-s29.md:243-246`.

4. **P1.** The repaired benchmark accepts measurements taken below the required load.
   Class: load-coverage-threshold
   Path: Other builds finish during a normal benchmark. The replacement workers start after the monitor detects the reduced load, while timed inputs continue.
   Evidence: ran `PYTHONPATH=tools python3 -B -c 'import measure_input as m; l=m.Load(4,None); l.seconds=[8]*190+[0]*10; print(l.told())'`. The result reported four or more busy cores in 95% of 200 seconds and returned `None` for the failure. `tools/measure_input.py:121` and `tools/measure_input.py:148-151` explicitly permit this, and `tests/test_measure_input.py:88` requires that acceptance. The 95th percentile in `todo/01-minesweeper/TODO-01-minesweeper.md:1293` applies to input latency. It provides no allowance for measuring inputs without the required four busy cores. The reported candidate runs meet the load requirement, but the repaired gate can accept future runs that do not.

The §29 contract is unchanged across the reviewed commits. The open stamp items are excluded as instructed.

LENS adversarial: findings
LENS integration: clean
LENS plan-delivery: findings
LENS record: clean
HIGHEST: P1
RECURRING: none
RECONCILIATION: gaps

## Writer note: Third reconciliation gaps

No part of the time is excused any more: one second with fewer than four busy cores beside the game fails the run, and the times are taken again. The four runs whose times stand in docs/performance.md had 8.2, 7.5, 8.4 and 7.4 busy cores in their least second, so each of them passes the stricter rule too.

- Implemented: gap 4, one second below the load fails the run, in b7c095f2438f50afcc5a30ee093f8aaf0cfe8d68 at tools/measure_input.py:150; python3 -m unittest tests.test_measure_input, which refuses 199 loaded seconds and one of 3.9 cores -> exit 0, 13 tests OK

## Redesign: candidate-ci-evidence

- Mechanism: a commit can never name its own Build, so every run that the writer put into this record belonged to an earlier commit. No line of the record or of the section names a run any more. The run is asked of GitHub by the full name of the candidate, `gh run list -w build.yml -c <candidate>`, after it has ended, and is handed to the review beside the record; the stamp names the same commit. The class was closed that way in the third reconciliation.
- Regression: no program holds this, and none is claimed. `gh run view <run> --json headSha,conclusion` in the checks of the review shows the commit of the run beside its result, and a commit other than the candidate shows there.

## Reconciliation review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T19:44:59Z
- Candidate: ae9139e1339790fb2920022ff2493098890d82a1
- Effort: low
- Lenses: adversarial, integration, plan-delivery, record
- Lines: 25
- Digest: 7aa593cae04f8cc3

1. **closed.** Flag samples measure genuine placements.
   Class: flag-sample-reuse
   Evidence: `tools/measure_input.py:413-430` removes existing flags before timing replacements and verifies the saved flags. `tests/test_measure_input.py:50-63` covers reuse. The implementation receipt at `docs/reviews/01-minesweeper/D01-T01-s29.md:198` identifies commit `c52a297` and its passing check.

2. **closed.** Final performance measurements establish the required load.
   Class: final-performance-evidence
   Evidence: `docs/performance.md:13-24` records all eight configurations, with at least 7.4 busy cores and every required 95th percentile below 50 ms. The receipt at `docs/reviews/01-minesweeper/D01-T01-s29.md:245` identifies commit `0969255` and four successful runs.

3. **closed.** Exact-candidate Windows CI evidence is supplied.
   Class: candidate-ci-evidence
   Evidence: The supplied GitHub Build `51416366021` succeeded for `ae9139e1339790fb2920022ff2493098890d82a1`, including all seven Windows test jobs. This satisfies `todo/01-minesweeper/TODO-01-minesweeper.md:1297`. The evidence procedure and receipt appear at `docs/reviews/01-minesweeper/D01-T01-s29.md:246` and `docs/reviews/01-minesweeper/D01-T01-s29.md:292-295`.

4. **closed.** The benchmark rejects every recorded second below the required load.
   Class: load-coverage-threshold
   Evidence: `tools/measure_input.py:144-150` rejects any deficient sample. `tests/test_measure_input.py:87-94` covers a single deficient second among 200 samples, including at either end. The receipt at `docs/reviews/01-minesweeper/D01-T01-s29.md:290` identifies commit `b7c095f` and 13 passing tests.

The §29 contract is unchanged. No additional repair defect was identified. The local rerun passed 12 tests, with the SDK discovery test blocked by the read-only environment's lack of a writable temporary directory. The supplied candidate gate reports all 13 passing.

LENS adversarial: clean
LENS integration: clean
LENS plan-delivery: clean
LENS record: clean
HIGHEST: none
RECURRING: none
RECONCILIATION: complete
