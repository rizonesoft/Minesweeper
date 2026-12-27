# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, at 150 percent on every board, also beside four busy cores. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```sh
python3 tools/measure_input.py --busy 4 --sounds
```

It reads from the pixels of the very square whether an input shows. A hover, a press and a key count from the first picture that looks as `design/SPEC.md` says of them. A hover is a face lighter than any part of it at rest, with cyan all the way around it. A flag and an opening count from the first picture on the way to what stands there in the end, so neither a square that is only let go nor an input that never shows can pass. A board that is over the limit is timed twice more, and the percentile is that of all its times: no slow one is left out. The display has to be at 150 percent. The first opening of a fresh board also deals it. Its press, the deal, and the time from the end of the deal to the picture are timed apart: 50 ms for the first and the last, and for the deal 100 ms on a level and 2 seconds on a Custom board. The game says itself when its deal ended, by the clock that starts there. Each is timed 20 times a board, the least of which 95 percent leaves one out.

With `--commit <commit>` it times the program that the green build of that commit made and tested at GitHub, compared file by file, and no other. It names the SHA-256 of what it started.

## Measured

On 2026-12-25, on `a71f51b` (`Minesweeper.exe` SHA-256 `82a4f2858c8fe837007a64b1f7e2a5fa5dff081fd686ec47611da44436f7b212`, Build `51770936402`; identical binary to `b37fdec` Build `51773789369`), at 150 percent and with sounds on, on a computer with 6 cores and 12 threads that built other programs as well. The tool looks at the processor for as long as the times are taken and starts a load of its own whenever fewer than four cores are busy: 9.7 cores were busy beside the game in the median, 6.8 at least, and fewer than 4 in 0 of 687 seconds. Each number is the median and then the 95th percentile in milliseconds, of 100 inputs for the first table and 20 fresh-board openings for the second, with zero retries.

| Board | Hover | Press | Flag | Opening | Key |
| --- | --- | --- | --- | --- | --- |
| Easy, squares | 3.3, 5.9 | 2.7, 5.1 | 7.4, 12.2 | 7.4, 11.5 | 3.2, 6.5 |
| Easy, hexagons | 2.1, 4.0 | 2.8, 5.7 | 7.7, 12.2 | 7.8, 10.8 | 2.9, 4.4 |
| Medium, squares | 2.0, 4.1 | 3.1, 4.5 | 7.9, 11.4 | 7.6, 11.3 | 3.6, 4.8 |
| Medium, hexagons | 2.8, 4.4 | 2.9, 4.5 | 7.8, 10.9 | 7.7, 10.5 | 3.6, 5.1 |
| Hard, squares | 3.9, 5.4 | 3.2, 4.9 | 8.0, 10.4 | 7.4, 10.3 | 4.2, 5.5 |
| Hard, hexagons | 3.4, 4.6 | 3.3, 4.9 | 8.0, 11.4 | 7.6, 11.5 | 4.4, 6.1 |
| Custom 40 by 24, squares | 3.7, 6.7 | 4.7, 7.5 | 9.9, 12.6 | 8.6, 11.3 | 5.0, 6.1 |
| Custom 40 by 24, hexagons | 4.2, 5.6 | 4.2, 5.9 | 9.0, 11.3 | 8.4, 10.6 | 5.0, 6.6 |

| Fresh board | First press | Deal | First opening after its deal |
| --- | --- | --- | --- |
| Easy, squares | 4.4, 15.4 | 4.3, 5.2 | 12.5, 18.6 |
| Easy, hexagons | 3.9, 13.1 | 4.1, 6.2 | 14.3, 18.2 |
| Medium, squares | 3.4, 6.7 | 4.1, 5.3 | 12.0, 14.7 |
| Medium, hexagons | 3.3, 4.7 | 4.1, 5.0 | 14.0, 16.7 |
| Hard, squares | 3.3, 5.1 | 4.3, 5.0 | 12.7, 18.7 |
| Hard, hexagons | 3.1, 4.2 | 4.2, 4.8 | 15.1, 17.9 |
| Custom 40 by 24, squares | 4.0, 5.4 | 5.1, 5.8 | 13.5, 16.8 |
| Custom 40 by 24, hexagons | 3.8, 4.6 | 4.6, 6.5 | 16.5, 18.9 |

What is left near the limit is the disk and not the drawing: a flag and an opening are saved before they show, and how long that takes changes with what else uses the disk. On one night with other programs building, 400 flags on Easy came to 50.7 ms at the 95th percentile: the paint took 10.1 ms at worst, the save before it 56.5, and a bare write of a file on that disk 54.1. D01 T01 §36 shows a move before it is saved, so that the disk no longer holds up the picture.

The first press with the mouse after a key took up to 471.5 ms on Custom until 2026-12-23, because the ring of the focus made the whole board count as changed. It is drawn as four squares at most now.

Before the program drew only what changed, a hover on Hard took 166 ms and a flag 354.

## Where the time goes

The parts of one paint on Hard at 150 percent, drawn into memory, as the mean of 200 paints (30 for the whole window), in milliseconds.

| Paint | Compare | Ground | Elements and squares | Layer | All |
| --- | --- | --- | --- | --- | --- |
| Hover, squares | 0.03 | 0.04 | 5.6 | 0 | 6.0 |
| Hover, hexagons | 0.01 | 0.04 | 10.0 | 0 | 10.4 |
| Hover, squares, Mica | 0.01 | 0.04 | 5.9 | 0.01 | 6.3 |
| Flag, squares | 0.01 | 0.15 | 7.7 | 0 | 8.3 |
| Flag, hexagons | 0.02 | 0.07 | 10.5 | 0 | 10.8 |
| Whole window, squares | 0.01 | 1.8 | 59.6 | 0 | 61.7 |
| Whole window, squares, Mica | 0.01 | 1.8 | 130.1 | 0.9 | 134.7 |

Nearly all of it is the shapes and the text that the SDK draws, and their number is what the program decides. A flag and an opening also save the game before they show, which takes 10 ms in the median, so that a program that is ended at once loses no move.

## What the program takes

```sh
python3 ../SDK/tools/app_build.py . --only-limits
python3 tools/measure_use.py
```

This plays a kept Hard game on hexagons, the heaviest view of the three levels, in a profile of its own. Each limit has one tool that holds it:

| Limit | At most | Measured 2026-12-25 | Held by |
| --- | --- | --- | --- |
| Hover, press or key to picture, at open | 50 ms, median | 2.4, 2.6, 11.4 | `program_limits.py` of the SDK |
| Each input on each board, at 150 percent | 50 ms, 95 of 100 | the first table | `measure_input.py` |
| Fresh game, start to first picture | 500 ms | 155.5 | `program_limits.py` |
| 10 s idle as the window opens | 10 ms of processor time | 2.9 | `program_limits.py` |
| Start to first picture, with that game | 300 ms | 138 | `measure_use.py` |
| Processor time until then | 300 ms | 185 | `measure_use.py` |
| 10 s idle: fresh, paused, ended, minimised, locked | no picture, no wake-up | none | `measure_use.py` |
| 10 s of play with the clock | 15 pictures, 50 ms of processor time | 11, 20.3 | `measure_use.py` |
| 900 actions at open: growth limits | 256 KB, 4 handles, 0 drawing, 0 window | 0, 0, 0, 0 | `program_limits.py` |
| 900 more times of one act | 256 KB, 4 handles, no other object | the next table | `measure_use.py` |
| Private memory as the window opens | 13332 KB | 11996 | `program_limits.py` |
| Private memory with that game | 16600 KB | 14928 | `measure_use.py` |
| Size of `Minesweeper.exe` | 2649 KB | 2408 (2026-12-27) | `program_limits.py` |

The limits of the SDK's tool are in `app.json`, and every build holds them. The others are in `tools/measure_use.py`, and `tests/test_use.py` holds them with series of 100 and a limit in proportion: 28 KB and no handle, drawing object or window object.

Each act has two halves, such as a menu that opens and closes, and both have to show each time, in the picture or in the saved game. An act that did not happen is a fault. Where the game could not be saved, because the disk is full or another program holds the file, the answer is "NOT MEASURED".

Growth counts when no two consecutive series stay within every limit together, of eight at most. One quiet series is not enough, because Windows lets go of some six handles of its own once in a run, and that hides a slow leak. Memory uses the same two quiet series rule.

A start is timed from a folder of Windows. From the disk of WSL it takes three to seven times as long, because Windows loads the program over a network path there. A time over its limit is not judged on a computer that is too busy: the answer is then "NOT MEASURED" with exit code 2. Processor time, pictures, wake-ups and memory are judged always.

A wake-up is a switch to a thread that runs the program's own code. Windows puts threads of its own into each program with a window, and one of them looks around some five times a second whatever the program does. It is not counted.

| Act (900-time series) | Total | Memory more | Handles | Drawing | Window | Changed | Series |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Hover | 1,900 | 52 KB | 0 | 0 | 0 | 0.17% | 2 (34 s) |
| Flag | 1,900 | 0 KB | 0 | 0 | 0 | 0.04% | 2 (63 s) |
| Deal | 7,300 | 32 KB | 0 | 0 | 0 | 0.84% | 8 (1,317 s) |
| Hint | 1,900 | 68 KB | 0 | 0 | 0 | 16.22% | 2 (619 s) |
| Menu | 1,900 | 128 KB | 0 | 0 | 0 | 5.26% | 2 (56 s) |
| Dialog | 3,700 | 0 KB | 0 | 0 | 0 | 95.63% | 4 (481 s) |
| Pause | 1,900 | 104 KB | 0 | 0 | 0 | 74.06% | 2 (373 s) |
| Theme | 1,900 | 0 KB | 0 | 0 | 0 | 99.40% | 2 (904 s) |

Per-series deltas (memory KB, handles, drawing, window) from the 2026-12-25 run show the common quiet pair: `deal` series 7 and 8 were `-904, 0, 0, 0` and `32, 0, 0, 0`; `dialog` series 3 and 4 were `52, -2, 0, -1` and `-92, 0, 0, 0`.
