# Accessibility

Each line of this table is held by a test of the program, named beside it.

| What you can count on | Test |
| --- | --- |
| Menus work with the keyboard alone. | `keyboard` of `menu-tests` |
| A practice game can be finished with the keyboard alone. | `focus` of `hint-tests` |
| The square that has the keyboard shows a ring. | `focus_pixels` of `board-view-tests` |
| In a contrast theme squares have the line colour of Windows. | `contrast` of `board-view-tests` |
| In a contrast theme a hint has the highlight colour. | `contrast` of `hex-view-tests` |
| Squares do not fade when Windows has animations off. | `followed` of `motion-tests` |
| Squares do not fade when Animations is off. | `followed` of `motion-tests` |
| From 100 to 300 percent all squares have one size. | `geometry` of `board-view-tests` |
| In a low window long texts can be scrolled into view. | `scrolled` of `reading-tests` |
| The board can be zoomed by keys, wheel and pinch. | `zoom_inputs` of `zoom-tests` |

All keys are in [Keys and pointer](keys.md).

## What is not there yet

- A screen reader is not told what is on the board yet.
- Larger text in Windows enlarges the title bar alone. To make everything larger, raise the scale of the display in Windows.
