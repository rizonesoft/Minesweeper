# D01 T01 §30: Speed and resource limits

## Plan self-check:

1. Each measurement has a build that must fail it: `tests/limits_fault.c` is the real program with one fault. An act that never reaches the game fails too, because the share of the picture that it changed is counted, and a program that hangs or ended is not taken for one that rests, because it has to answer how many pictures it drew.
2. The tools write nothing but their own temporary folder and remove it. A computer that is too busy ends with exit code 2 and says so; one display at another scale is refused for the first picture alone, where the limit is set at 150 percent.
3. The SDK's check and the game's own do not hold the same number: the table names one tool for each.
4. Read on 2026-12-23 in the pinned SDK `8a4589b7`: `tools/program_limits.py` measures the window as it opens and takes arguments for the program after `--`; `tools/app_build.py` skips it with `--no-test` and runs it alone with `--only-limits`; `NOT_SHIPPED` in `impossible_add_program` marks an aid, without which a second program with a window stops the build.
5. `app.json` holds the eleven limits of the SDK since the pin moved to `8a4589b7`. `tools/measure_input.py` stands as §29 left it.
6. No file of the player and no saved game changes. A checkout of before has no `limits-fault` and is not measured by this test.
7. `--only`, `--times`, `--warm` and `--spans` refuse what they do not know. A list of threads that Windows does not give stops the tool with an error, and no thread of the program found is an error as well.
8. Two runs side by side use a temporary folder each, and neither touches the profile of the player.
9. The tools start from WSL and from Windows. The program is copied to a folder of Windows first, so both time the same start.
10. The copy and the game are made in a new folder of the account's own temporary folder and nothing outside it is opened for writing.
11. Every item has one action, a path, a Done when and a cheaper substitute.
12. Not measured, a program that ends, an act that misses, a busy computer and a display at another scale each have an answer of their own.
13. The line names the system, the busy computer, where the input comes from and what is written. Nothing comes from outside the project.

## Plan review: astra (`gpt-6.3-astra` via `codex`)

- Writer: claude
- Writer model: claude-opus-5-6
- Run: 2026-12-23T13:20:45Z
- Candidate: b6458a67c9d659f28cc74d5c4f5a6d4e7e19bf08
- Effort: medium
- Lenses: plan
- Lines: 20
- Digest: d8d7484e4ed80d1c

1. **P1.** The startup check can pass on the wrong game. Lines 1314 and 1334 require a kept Hard hexagonal game but never require proof that the measured window restored that game. Path: A missing, truncated or locked save produces a fresh board or an error screen, potentially cheaper than the intended view. Evidence: traced `src/session.c:61-81`, where missing, archived and failed loads follow different paths. Require verification of the restored board, shape and progress before accepting measurements, with negative tests for failed restoration.

2. **P1.** The opening-window latency check can accept unanswered input. Lines 1305 and 1335 rely on the SDK's timing result alone. Path: A regression stops hover, press or keyboard feedback from reaching the picture. Evidence: traced pinned SDK `tools/program_limits.py:453-465`, which records zero milliseconds when no timing samples exist and judges the median otherwise. Require meaningful responses for each input and a fault test that suppresses feedback. Define the permitted latency distribution explicitly.

3. **P1.** The threat model omits ordinary storage failures and proof of profile isolation. Lines 1323 and 1332-1335 assume successful temporary storage and confinement. Path: Windows denies a temporary directory, runs out of disk space or encounters a sharing violation while preparing the game or recording measurements. Evidence: traced `tools/measure_input.py:266-269` and `src/session.c:39-53`. Require explicit handling of setup and measurement failures, refusal of incomplete results, isolation of both profile variables, and a regression proving an existing player save remains untouched.

4. **P2.** The growth sampling rule is inconsistent. Lines 1310, 1314 and 1332 specify 1,000 repetitions while requiring eight consecutive growth series without defining their boundaries. Path: Normal heap expansion or a continuing leak changes the verdict depending on the sampling interval. Evidence: traced pinned SDK `tools/program_limits.py:49-50,403-420`, which uses eight spans of 900 actions. Specify the game's exact sample counts, baseline, comparison rule and total repetitions. Test both bounded heap expansion and sustained growth.

5. **P2.** Rest measurements can pass without reaching the requested states. Line 1333 requires silence and responsiveness but gives no proof that pause, game completion, minimisation and locking actually occurred. Path: A failed state transition leaves an already quiet window under measurement. Evidence: traced `src/window.c:494-500,742-754`, where input suppression and painting are distinct behaviours. Require independent state confirmation, responsiveness after each interval and successful resume, restore or unlock. Plant a failed transition and verify rejection.

6. **P2.** Busy-machine classification lacks a negative test. Lines 1316, 1334-1335 and 1340 never require a controlled distinction between a genuinely slow startup and scheduler contention. Path: Concurrent builds delay startup, or an actual processor-time regression occurs during contention. Evidence: traced `todo/01-minesweeper/TODO-01-minesweeper.md:1316,1334-1335,1340`. Require tests for an uncontended wall-time breach, contention above the threshold, and excessive processor time during contention. Verify the exact verdict and exit status in each case.

7. **P2.** CI can omit the board-specific latency limits. Lines 1306, 1336-1337 retain §29's measurement but provide no running CI replacement for its existing exclusion. Path: A flag or opening becomes slow on a particular board while the opening-window SDK check remains green. Evidence: traced `tools/ci_tests.py:51-55` and `tests/test_window.py:121-128`, which exempt the hosted runner because its display lacks the required scale. Add a supported execution route for §29's measurements or explicitly scope and verify the retained local obligation.

8. **P2.** The documentation checkpoint checks the wrong document and cannot establish command execution. Line 1337 adds `docs/performance.md` but directs verification to `docs/building.md`. Path: A published performance command contains an invalid option or silently runs a different measurement. Evidence: traced `tests/test_guide.py:532-557`, which examines paths and recognised arguments in the building guide. Require coverage of the performance document and evidence that its commands exercise the intended measurements.

LENS plan: findings  
HIGHEST: P1  
PLAN: gaps  
OVERALL: needs-attention

- Planned: gap 1, a flag is set on the measured window and has to be the one square that its file has changed; a build that loses the kept game fails in ef01cc7
- Planned: gap 2, `tests/test_use.py` asks for at least 20 answers of 40 to each input, a build that answers none fails, and the distribution that is held is written down in ef01cc7
- Planned: gap 3, the threat model names them, they end as not measured with exit code 2, and a second profile stands before that of the player in ef01cc7
- Planned: gap 4, the series, the baseline, the verdict and the counts of the tests are written down; a store that fills up once passes and a leak fails in ef01cc7
- Planned: gap 5, each state is confirmed from outside after its 10 seconds and goes on from there; a build that answers no input fails in each in ef01cc7
- Planned: gap 6, a test without a window holds the four verdicts in ef01cc7
- Planned: gap 7, the times are an obligation of a computer of our own, and the pixels that make them are held on GitHub by `damage-tests little` in ef01cc7
- Planned: gap 8, `tests/test_guide.py` holds the commands of `docs/performance.md` to the options of the tools and `tests/test_use.py` starts them in ef01cc7
