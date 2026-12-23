# Accessibility

Each line of this table is held by a test of the program, named beside it.

| What you can count on | Test |
| --- | --- |
| Menus open, move, choose and close with the keyboard alone. | `keyboard` of `menu-tests` |
| A practice game can be finished with the keyboard alone. | `walk` of `hint-tests` |
| The square that has the keyboard shows a ring. | `focus_pixels` of `board-view-tests` |
| In a contrast theme the lines of the squares have the colours that Windows gives. | `contrast` of `board-view-tests` |
| In a contrast theme the ring of a hint has the highlight colour of Windows, on hexagons too. | `contrast` of `hex-view-tests` |
| Squares do not fade when Windows has its animations off. | `followed` of `motion-tests` |
| Squares do not fade when Animations is off in Settings. | `followed` of `motion-tests` |
| From 100 to 300 percent every square has the same size and the same gap. | `geometry` of `board-view-tests` |
| From 100 to 300 percent the texts of the help and the statistics can be scrolled into view in a low window. | `scrolled` of `reading-tests` |

All keys are in [Keys and pointer](keys.md).

## What is not there yet

- A screen reader is not told what is on the board yet.
- Larger text in Windows enlarges the title bar alone. To make everything larger, raise the scale of the display in Windows.
- The board cannot be zoomed yet.
