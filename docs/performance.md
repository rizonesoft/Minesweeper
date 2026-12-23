# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, at 150 percent on every board, also beside four busy cores. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```text
python3 tools/measure_input.py --busy 4
```

It reads from the pixels of the very square whether an input shows, so an input that never shows is a failure too. Other work on the computer can only add time, so a board that is over the limit is timed again, three times at most, and fails when it is over it each time. The first opening of a fresh board also deals it, so that one has the deal's own limit on top: 100 ms on a level, 2 seconds on a Custom board.

## Measured

On 2026-12-22, at 150 percent beside four busy cores, on a computer with 6 cores that had other work as well. Each number is the median and then the 95th percentile of 100 inputs, in milliseconds.

| Board | Hover | Press | Flag | Opening | Key |
| --- | --- | --- | --- | --- | --- |
| Easy, squares | 4.5, 5.3 | 2.5, 3.6 | 16.3, 21.5 | 13.6, 20.3 | 7.6, 8.6 |
| Easy, hexagons | 6.4, 7.3 | 4.4, 5.3 | 16.0, 19.8 | 14.8, 18.8 | 8.7, 10.0 |
| Medium, squares | 4.9, 5.4 | 2.8, 3.6 | 16.2, 20.5 | 13.7, 24.1 | 7.9, 8.9 |
| Medium, hexagons | 6.8, 7.8 | 4.5, 5.5 | 16.6, 19.6 | 15.2, 21.4 | 8.8, 9.8 |
| Hard, squares | 5.2, 5.8 | 3.2, 4.0 | 16.0, 21.1 | 13.6, 16.9 | 8.2, 8.9 |
| Hard, hexagons | 7.1, 8.0 | 5.1, 6.3 | 16.8, 20.3 | 15.5, 21.0 | 9.1, 10.2 |
| Custom 40 by 24, squares | 6.0, 6.6 | 4.2, 6.3 | 19.4, 42.8 | 14.8, 19.3 | 9.1, 10.4 |
| Custom 40 by 24, hexagons | 8.0, 9.2 | 5.8, 7.5 | 19.2, 31.4 | 16.6, 22.9 | 9.8, 11.1 |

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
