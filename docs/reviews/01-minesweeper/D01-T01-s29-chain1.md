# D01 T01 §29: Redraw only what changed

## Plan self-check:

1. Each check compares pixels or counts against a twin that draws everything, so a paint that ignores the rectangles fails the count and one that leaves something out fails the pixels. The speed limit has to fail on the build of `3eefee9`, which it does today with 166 ms against 50.
2. A paint that fails keeps nothing, and the next one draws everything; the item "Draw everything when the last frame cannot be trusted" lets the memory run out at each allocation. No file is written by this section and the save stays as it is.
3. None known. The earlier wish to save after the picture was taken out, because §21 promises that a killed program comes back with its last move; the save was measured at 10 ms.
4. `im_window_invalidate_rects`, `event_damaged`, `dirty_rects`, `dirty_count`, `full_redraw` and the kept buffer were read in `include/impossible/window.h` and `src/window.c` of the pinned SDK `dbe90a9b`, and `im_layer_push_clip_irect` and `im_layer_draw_bounds` in its `ui/layer.h` and `ui/layer.c`. After an activity change the SDK draws everything whatever the program asks.
5. `view_draw`, `view_event`, `view_tick`, `surface_rows`, `surface_sample`, `caption_draw`, `board_draw`, `BoardCache` and `close_request` were found by name in `src/` on 2026-12-22. `src/damage.c` and `tools/measure_input.py` are new.
6. No file format and no setting changes. The capture program and the tests call `view_draw` without rectangles and have to get the whole picture as before, which `tools/check_native.py` compares.
7. An empty list, rectangles outside the window, more than 16, those that overlap and those of a window smaller than its content are cut to the window or become one box. The 1,000 random events include resize, scale, theme, focus and scrolling.
8. The window belongs to one thread. The first board is made within the event that opens it (`game_first` in `src/play.c`), so no picture is drawn from half of one.
9. The program is for Windows 11 alone; its tests run as Windows programs from WSL and on GitHub's Windows machine, as those of every section do.
10. Nothing outside the build folder and the test's own temporary profile is opened.
11. Each item names one action, its file or symbol, what a test finds and the cheaper thing that does not count.
12. The only call that can fail is an allocation or `im_window_invalidate_rects`; both lead to a whole paint, and the item on the last frame tests it.
13. The threat model names Windows 11, one display thread beside busy cores, no file objects because none is touched, and input by pointer, pen, touch and keyboard.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-22T18:58:52Z
- Candidate: 353df15466f33b4c44677748c77277a4baa033bf
- Effort: medium
- Lenses: plan
- Lines: 30
- Digest: cf36225a3a33d016

1. **P1.** A failed save can leave the recovery dialog invisible. §29 lines 1190, 1203 and 1213 must calculate damage after the session finishes processing the event or tick, including save failures, Retry, Play on, dismissal and close refusal. Extend the threat model to cover full disks, file locks and failed replacement. Path: A player flags a square while the save file is locked. Evidence: traced `src/session.c:198-214,245-250`, where saving follows `view_event` and `view_tick`, and `src/session.c:128-142`, where failure pauses play and presents the recovery dialog. The proposed invalidation can already be limited to the square and counter. Test the resulting displayed frame and recovery actions through the session callbacks.

2. **P1.** The measurement can overwrite the player's saved game. §29 lines 1203, 1211 and 1216 must require an isolated temporary application-data directory for every benchmark, including the historical build and planted-delay run. Verify that the original save remains untouched. Path: The developer runs the benchmark on their Windows account with an existing game. Evidence: traced `src/store_file.c:11-21`, which resolves the profile's `Minesweeper\game.bin` independently of the working directory, and `tests/test_window.py:130-141`, which already redirects `LOCALAPPDATA` and `USERPROFILE`. A private desktop alone does not isolate those files.

3. **P1.** The proposed recovery test assumes a next frame that the live application may never receive. §29 lines 1192 and 1215 must specify recoverable allocation failure handling, invalidate the incomplete caches, schedule a full repaint and verify that the real window remains usable. Include failed invalidation and surface replacement. Path: An allocation fails during a partial paint under memory pressure. Evidence: traced `src/window.c:378-386,681-687`, where drawing failure sets `window->failed`, and pinned SDK `src/window.c:933,2927-2938`, where a failed window loses live status and the run loop exits. Calling `view_draw` again directly would miss this failure.

4. **P1.** Damage can be calculated for a different animation frame from the one painted. §29 lines 1190 and 1212-1214 must synchronize the compared and rendered state or expand damage when paint-time state advances. Require deterministic tests for delayed paints, wave progression, win and loss animation, interrupted motion, clock rollover and reduced-motion changes. Path: A busy computer delays painting after an opening while additional squares enter the wave. Evidence: traced `src/window.c:633-643,646-661` and `src/motion.c:68-89`. The paint samples time again and can advance or end motion after the proposed comparison. `design/SPEC.md:128` requires the resulting motion and immediate interruption to work.

5. **P1.** The clipping design can dereference a nonexistent layer or overwrite undamaged pixels. §29 lines 1192 and 1214 must distinguish a clip context from a populated backdrop layer and constrain direct cache copies, fade writes and final composition to the dirty regions. Path: A player hovers over a board with transparency disabled, or Windows exposes part of an animated board. Evidence: traced pinned SDK `ui/layer.h:46-58`, where initialization attaches a context without pushing a frame, and `src/board_view.c:516,532-549`, where any attached context selects `frames[0]` and direct copies bypass drawing clips. `src/window.c:365-374` also copies the entire backdrop. Test clipping through individual tiles and overlapping hexagon bands with both cache reuse and cache misses.

6. **P2.** A tick with no visible change can stop subsequent scheduled work. §29 lines 1190 and 1213 must preserve timer scheduling independently of whether any pixels need repainting. Path: A resize deadline expires while the displayed second remains unchanged, or a motion tick arrives before the next visible change. Evidence: traced pinned SDK `src/window.c:1939-1944,1969-1975`, which consumes the frame timer before calling `tick`, and `src/window.c:653-666,681-686`, which requests the next timer during paint. Test an empty-damage tick followed by the next required clock, motion, hold or menu update.

7. **P2.** Handled inputs with no damage can still repaint the whole window. §29 lines 1190 and 1213 must define the zero-rectangle case while preserving input handling and verify actual SDK paint requests. Path: A player holds a nonrepeating command key such as F2. Evidence: traced `src/play.c:207-208` and pinned SDK `src/window.c:1530-1537,3520-3528`. A handled event without successful invalidation requests a full repaint, and an empty rectangle list returns false. Counting only rectangles submitted by the application misses this fallback.

8. **P2.** The largest supported board is absent from the performance gate. §29 lines 1178, 1211 and 1216 must include maximum-size Custom boards of both shapes. Path: A player starts a 40 by 24 Custom game. Evidence: traced `design/SPEC.md:97,117,122`. Hard contains 384 cells, while the supported Custom maximum contains 960. The three preset levels cannot establish the section's largest-board promise.

9. **P2.** The latency test can credit the wrong paint or omit slow inputs. §29 lines 1207, 1209, 1211 and 1216 must correlate each input with its expected visible change, distinguish press feedback from the committed move, require the opening's first visible change, and fail on missing, dropped or timed-out samples. Include a delayed save or event-handler negative control alongside the delayed paint. Path: A flag press paints promptly but its release stalls on saving, or a clock repaint arrives before an opening appears. Evidence: traced `src/window.c:495-504,512-518`, `src/session.c:205-214` and `src/window.c:646-655`. The current planted paint delay cannot prove that input dispatch and saving are included.

10. **P2.** The equality checkpoint lacks an independent reference and required transition coverage. §29 lines 1208 and 1212-1215 must compare against a fresh full render with independent caches and identical time, and require named cases for queued events before one paint, overlapping rectangles, overflow beyond 16, mixed-DPI transitions, all four contrast themes, caption and scroll offsets, surface loss and empty damage. Path: Rapid pointer movement crosses several tiles before Windows paints, or a player moves the window between differently scaled monitors. Evidence: traced `src/window.c:328-355`, `src/board_view.c:299-307,532-549`, pinned SDK `src/window.c:1322-1354` and `design/SPEC.md:139`. Random events at three fixed scales and one contrast theme can miss these transitions. A shared stale cache can make both pictures agree incorrectly.

11. **P2.** The SDK escalation step cannot establish that the speed requirement is met. §29 line 1217 must specify the actual contribution commands, adoption of the resulting SDK commit and a rerun of the failed latency gate. Recording an owner cannot satisfy the section's speed requirement. Path: Profiling identifies SDK rendering as the reason the benchmark exceeds 50 ms. Evidence: traced `../SDK/tools/contribute.py:4-12,307-308`, which requires `start` and `finish <folder>`, and `sdk.json:3`, which pins the application to a specific SDK commit.

12. **P3.** The caption drawing function is attributed to the wrong file. §29 line 1214 must name `src/caption.c:101` for `caption_draw`. `board_draw` is in `src/board_view.c:554`.

13. **P3.** The build-order checkpoints are inconsistent. §29 lines 1207-1209 require partial-render equality before the partial renderer is built, and the referenced table omits opening, keyboard and percentile measurements required by line 1211. Make step 2 prove damage coverage, step 3 prove rendering equality and latency, and align the measurement table with the required samples.

LENS plan: findings
HIGHEST: P1
PLAN: gaps
OVERALL: needs-attention

## Writer note: the plan after this review

Findings 1, 4, 5, 6, 7 and 10 had one cause: the plan compared after an event and drew later. The section was planned anew around a comparison inside the paint, with a wider threat model, and got a review of its own in `D01-T01-s29.md`.

- Planned: gap 1, a save that fails is one more difference that the paint finds, with an item of its own through the callbacks of the session
- Planned: gap 2, the measurement runs in a new temporary profile and proves that a real game stays untouched
- Planned: gap 3, a partial paint that runs out of memory draws everything in the same paint; without memory the window closes with its error, as today
- Planned: gap 4, clock, motion and theme are sampled once in the paint, and the comparison uses the same sample
- Planned: gap 5, what asks for a layer asks for a pushed frame, and copies past the SDK's drawing are cut by hand
- Planned: gap 6 and gap 7, the paint always runs and asks for the next frame, and draws nothing when nothing differs
- Planned: gap 8, a kept Custom game of 40 by 24 in both shapes is measured
- Planned: gap 9, an input counts when the pixels of its own square changed, a missing one fails, and waits are planted in paint, event and save
- Planned: gap 10, the twin has caches of its own and the cases are named
- Planned: gap 11, the limit has to hold on the pinned commit
- Planned: gap 12, `caption_draw` is in `src/caption.c`
- Planned: gap 13, each step of the build order proves its own part
