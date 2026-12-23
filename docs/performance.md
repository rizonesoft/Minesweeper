# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, at 150 percent on every board, also beside four busy cores. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```text
python3 tools/measure_input.py --busy 4 --sounds
```

It reads from the pixels of the very square whether an input shows. A flag and an opening count from the first picture on the way to what stands there in the end, so neither a square that is only let go nor an input that never shows can pass. A board that is over the limit is timed twice more, and the percentile is that of all its times: no slow one is left out. The display has to be at 150 percent. The first opening of a fresh board also deals it, so that one has the deal's own limit on top: 100 ms on a level, 2 seconds on a Custom board. It is timed 20 times a board, the least of which 95 percent leaves one out.

## Measured

On 2026-12-23, at 150 percent beside at least four busy cores and with sounds on, on a computer with 6 cores and 12 threads that built other programs as well. Easy and Medium had four loads added to that work; on Hard and Custom, 87 and 66 percent of the processor were in use already, so `--busy` added none. Each number is the median and then the 95th percentile in milliseconds, of 100 inputs, or of 200 on Medium with squares and 300 with hexagons, where the first 100 flags came to 50.4 and 50.5 ms and more were timed. Each flag is one that is placed on an empty square. The first opening with its deal took 37.5 to 45.4 ms in the median and at most 84.5 at the 95th percentile, of 100 allowed; the slowest single one was 232.3 ms, on Medium with hexagons.

| Board | Hover | Press | Flag | Opening | Key |
| --- | --- | --- | --- | --- | --- |
| Easy, squares | 2.3, 4.3 | 2.4, 4.0 | 16.4, 28.2 | 16.5, 24.7 | 3.1, 4.1 |
| Easy, hexagons | 2.9, 4.5 | 2.9, 4.3 | 21.2, 35.5 | 20.5, 36.6 | 3.6, 4.9 |
| Medium, squares | 3.0, 4.1 | 3.1, 5.5 | 21.5, 41.2 | 18.1, 29.3 | 3.6, 7.0 |
| Medium, hexagons | 3.5, 6.7 | 3.5, 6.1 | 22.8, 49.9 | 24.8, 47.4 | 4.1, 6.2 |
| Hard, squares | 3.7, 4.9 | 4.0, 5.0 | 9.2, 11.7 | 8.5, 10.6 | 4.2, 5.3 |
| Hard, hexagons | 3.8, 4.9 | 3.8, 5.4 | 9.0, 11.2 | 9.0, 21.2 | 7.2, 24.1 |
| Custom 40 by 24, squares | 4.6, 6.1 | 4.9, 6.1 | 10.0, 11.8 | 10.0, 21.0 | 5.5, 7.0 |
| Custom 40 by 24, hexagons | 4.4, 6.1 | 4.5, 6.0 | 9.8, 12.4 | 9.5, 13.2 | 4.8, 5.9 |

What is left near the limit is the disk and not the drawing: a flag and an opening are saved before they show, and that is why they take longer on Easy and Medium, measured while the disk was busy, than on the larger boards. On one night with other programs building, 400 flags on Easy came to 50.7 ms at the 95th percentile: the paint took 10.1 ms at worst, the save before it 56.5, and a bare write of a file on that disk 54.1. D01 T01 §36 shows a move before it is saved, so that the disk no longer holds up the picture.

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
