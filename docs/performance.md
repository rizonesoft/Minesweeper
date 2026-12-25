# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, at 150 percent on every board, also beside four busy cores. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```text
python3 tools/measure_input.py --busy 4 --sounds
```

It reads from the pixels of the very square whether an input shows. A hover, a press and a key count from the first picture that looks as `design/SPEC.md` says of them. A hover is a face lighter than any part of it at rest, with cyan all the way around it. A flag and an opening count from the first picture on the way to what stands there in the end, so neither a square that is only let go nor an input that never shows can pass. A board that is over the limit is timed twice more, and the percentile is that of all its times: no slow one is left out. The display has to be at 150 percent. The first opening of a fresh board also deals it. Its press, the deal, and the time from the end of the deal to the picture are timed apart: 50 ms for the first and the last, and for the deal 100 ms on a level and 2 seconds on a Custom board. The game says itself when its deal ended, by the clock that starts there. Each is timed 20 times a board, the least of which 95 percent leaves one out.

With `--commit <commit>` it times the program that the green build of that commit made and tested at GitHub, compared file by file, and no other. It names the SHA-256 of what it started.

## Measured

On 2026-12-25, on `0fbb862` (`Minesweeper.exe` SHA-256 `82a4f2858c8fe837007a64b1f7e2a5fa5dff081fd686ec47611da44436f7b212`), at 150 percent and with sounds on, on a computer with 6 cores and 12 threads that built other programs as well. The tool looks at the processor for as long as the times are taken and starts a load of its own whenever fewer than four cores are busy: 9.9 cores were busy beside the game in the median, 6.9 at least, and fewer than 4 in 0 of 725 seconds. Each number is the median and then the 95th percentile in milliseconds, of 100 inputs for the first table and 20 fresh-board openings for the second. Medium hexagons took 200 and 40 after an initial 55.7 ms 95th percentile on its first opening after its deal, settling at 20.3 ms across all 40.

| Board | Hover | Press | Flag | Opening | Key |
| --- | --- | --- | --- | --- | --- |
| Easy, squares | 2.2, 3.4 | 2.1, 20.9 | 6.6, 31.2 | 5.6, 8.4 | 3.2, 4.7 |
| Easy, hexagons | 2.6, 10.9 | 2.2, 5.3 | 6.7, 15.2 | 6.3, 14.0 | 3.7, 5.5 |
| Medium, squares | 2.1, 3.1 | 2.4, 4.9 | 6.9, 15.2 | 6.1, 12.6 | 3.4, 9.1 |
| Medium, hexagons | 2.8, 5.5 | 2.5, 7.8 | 7.1, 15.6 | 6.7, 15.5 | 3.7, 6.9 |
| Hard, squares | 2.5, 4.0 | 2.7, 3.9 | 7.1, 10.3 | 7.3, 13.1 | 3.3, 5.7 |
| Hard, hexagons | 2.7, 4.5 | 2.9, 5.5 | 7.5, 10.8 | 6.9, 13.3 | 4.0, 5.4 |
| Custom 40 by 24, squares | 3.6, 6.1 | 3.8, 6.9 | 8.3, 16.2 | 6.8, 10.9 | 3.9, 4.8 |
| Custom 40 by 24, hexagons | 4.3, 6.1 | 3.4, 5.0 | 7.8, 10.8 | 7.6, 13.3 | 5.0, 8.4 |

| Fresh board | First press | Deal | First opening after its deal |
| --- | --- | --- | --- |
| Easy, squares | 2.9, 12.3 | 3.8, 5.0 | 9.9, 25.2 |
| Easy, hexagons | 3.4, 17.1 | 3.6, 4.2 | 12.8, 16.0 |
| Medium, squares | 2.8, 5.5 | 3.6, 4.5 | 11.0, 18.6 |
| Medium, hexagons | 2.8, 14.3 | 3.9, 7.4 | 13.3, 20.3 |
| Hard, squares | 3.2, 5.3 | 4.4, 5.1 | 11.5, 14.0 |
| Hard, hexagons | 2.8, 7.7 | 4.1, 5.1 | 14.3, 24.0 |
| Custom 40 by 24, squares | 3.1, 5.8 | 5.0, 5.6 | 13.3, 18.6 |
| Custom 40 by 24, hexagons | 3.6, 5.3 | 4.8, 7.2 | 15.4, 18.3 |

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
