# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, at 150 percent on every board, also beside four busy cores. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```sh
python3 tools/measure_input.py --busy 4 --sounds
```

It reads from the pixels of the very square whether an input shows. A flag and an opening count from the first picture on the way to what stands there in the end, so neither a square that is only let go nor an input that never shows can pass. A board that is over the limit is timed twice more, and the percentile is that of all its times: no slow one is left out. The display has to be at 150 percent. The first opening of a fresh board also deals it, so that one has the deal's own limit on top: 100 ms on a level, 2 seconds on a Custom board. It is timed 20 times a board, the least of which 95 percent leaves one out.

## Measured

On 2026-12-23, at 150 percent beside four busy cores and with sounds off, on a computer with 6 cores that had other work as well (a load of 20 to 30). Each number is the median and then the 95th percentile of 100 inputs, 200 on Hard with hexagons, in milliseconds. The slowest single one was a press that took 471.5 ms, on Custom with hexagons: the first with the mouse after a key, in each run and on each board. The board counted as changed as a whole then, because the ring of the focus was counted for it as well as for its square. That is repaired since, and the slowest press of a run on a computer that is not made busy is 6.2 ms, where it was 49.8 on Hard.

| Board | Hover | Press | Flag | Opening | Key |
| --- | --- | --- | --- | --- | --- |
| Easy, squares | 3.9, 7.3 | 1.8, 3.5 | 16.3, 21.2 | 12.6, 17.6 | 7.0, 8.5 |
| Easy, hexagons | 5.8, 8.1 | 3.9, 5.9 | 18.6, 27.7 | 17.5, 29.4 | 7.9, 9.9 |
| Medium, squares | 4.0, 4.6 | 1.9, 2.3 | 15.2, 19.6 | 13.6, 20.8 | 7.2, 8.3 |
| Medium, hexagons | 5.9, 7.4 | 3.9, 6.0 | 19.3, 32.3 | 17.1, 27.9 | 8.7, 11.3 |
| Hard, squares | 5.1, 7.5 | 2.6, 5.9 | 19.1, 31.4 | 13.9, 26.9 | 7.1, 8.6 |
| Hard, hexagons | 6.1, 7.7 | 4.0, 4.7 | 16.5, 24.5 | 15.3, 23.4 | 8.3, 9.8 |
| Custom 40 by 24, squares | 6.7, 8.9 | 5.4, 9.7 | 20.8, 27.3 | 18.3, 25.9 | 9.7, 10.8 |
| Custom 40 by 24, hexagons | 8.8, 10.3 | 7.0, 13.9 | 25.1, 37.6 | 25.7, 42.3 | 12.1, 21.1 |

Not every run passed. The night before, with other programs building on the same disk, the flags on Easy came to 50.7 ms at the 95th percentile: over 400 flags the paint took 10.1 ms at worst and the save before it 56.5, and a bare write of a file on that disk 54.1. D01 T01 §36 shows a move before it is saved, so that the disk no longer holds up the picture.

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
python3 tools/measure_use.py
```

This plays a kept Hard game on hexagons, the heaviest view of the three levels, in a profile of its own. Each limit has one tool that holds it:

| Limit | At most | Measured 2026-12-23 | Held by |
| --- | --- | --- | --- |
| Hover, press or key to picture, as the window opens | 50 ms, median | 1.1, 1.3, 10.8 | `program_limits.py` of the SDK |
| Each input on each board, at 150 percent | 50 ms, 95 of 100 | the first table | `measure_input.py` |
| Fresh game, start to first picture | 500 ms | to be read | `program_limits.py` |
| 10 s idle as the window opens | 10 ms of processor time | to be read | `program_limits.py` |
| Start to first picture, with that game | 300 ms | 191 | `measure_use.py` |
| Processor time until then | 300 ms | 168 | `measure_use.py` |
| 10 s before the first move, paused, after the end, minimised or locked | no picture, no wake-up | none | `measure_use.py` |
| 10 s of play with the clock | 15 pictures, 50 ms of processor time | 10 to 12, 21 | `measure_use.py` |
| 900 more times of one act | 256 KB, 4 handles, no other object | the next table | `measure_use.py` |
| Private memory as the window opens | 13332 KB | 12120 | `program_limits.py` |
| Private memory with that game | 16600 KB | 15064 | `measure_use.py` |
| Size of `Minesweeper.exe` | 2301 KB | 2150 | `program_limits.py` |

The limits of the SDK's tool are in `app.json`, and every build holds them. The others are in `tools/measure_use.py`, and `tests/test_use.py` holds them with series of 100 and a limit in proportion: 28 KB and no handle.

Each act has two halves, such as a menu that opens and closes, and both have to show each time, in the picture or in the saved game. An act that did not happen is a fault. Where the game could not be saved, because the disk is full or another program holds the file, the answer is "NOT MEASURED".

Growth counts when no two series in a row stay within the limit, of eight at most. One quiet series is not enough, because Windows lets go of some six handles of its own once in a run, and that hides a slow leak.

A start is timed from a folder of Windows. From the disk of WSL it takes three to seven times as long, because Windows loads the program over a network path there. A time over its limit is not judged on a computer that is too busy: the answer is then "NOT MEASURED" with exit code 2. Processor time, pictures, wake-ups and memory are judged always.

A wake-up is a switch to a thread that runs the program's own code. Windows puts threads of its own into each program with a window, and one of them looks around some five times a second whatever the program does. It is not counted.
