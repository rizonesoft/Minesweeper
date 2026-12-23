# From an input to the picture

A hover, a press, a flag, an opening and a key are seen within 50 ms in 95 of 100 cases, and half of the flags and openings within 12, at 150 percent on every board, also beside four busy cores and two programs that write to the same disk all the time. `tests/test_window.py` holds that with `tools/measure_input.py`, which plays the real program on a private desktop in a profile of its own:

```text
python3 tools/measure_input.py --busy 4 --busy-disk 2 --move-limit 10 --sounds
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

Nearly all of it is the shapes and the text that the SDK draws, and their number is what the program decides.

## The picture first, then the save

A move is on the screen before it is saved. `event` and `tick` of `src/session.c` call `im_window_paint_now` of Impossible SDK between the two, so a disk that is held up by another program holds up the save and not the picture. The message of the move returns only when the save is done, and the next input waits for that. So a program that is ended at any later moment comes back with the move. One that is ended while the save is still at work comes back with the game of before, and that is the one move that a player can have seen and loses.

Milliseconds from a flag or an opening to its picture, beside four busy cores and two programs that write and flush to the same disk, half of 100 below the first number and 95 of 100 below the second (2026-12-23):

| Board | Flag, squares | Opening, squares | Flag, hexagons | Opening, hexagons |
| --- | --- | --- | --- | --- |
| Easy | 5.1, 23.4 | 4.3, 6.8 | 4.3, 9.9 | 4.2, 6.5 |
| Medium | 4.3, 6.2 | 4.2, 6.4 | 5.3, 8.5 | 4.6, 7.4 |
| Hard | 7.5, 18.9 | 6.5, 15.3 | 6.3, 13.1 | 6.0, 13.9 |
| Custom, the largest | 4.5, 7.0 | 3.9, 6.4 | 4.6, 8.4 | 4.5, 6.9 |
| Easy, saved first | 12.0, 14.7 | 11.8, 15.1 | 12.1, 14.2 | 12.2, 78.9 |

The last row is the program of before, which saved first. The median tells the two apart and the tail does not, because the tail is also of the other programs on the computer. `--move-limit 10` lies between the slowest median of the one, 7.5, and the fastest of the other, 11.8.

`tests/test_picture_first.py` holds up the save of the real program, looks at its window, and ends it 50 times on each side of the save.
