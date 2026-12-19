# Minesweeper design contract

[Live design](minesweeper.html) · [Frames](frames/) · [Every element](layout.json) · [Checker](check_design.py)

Approved by the operator on 2026-12-17: "approve all 3 designs, import the designs for a pixel-perfect 1:1 implementation". It replaces the design of 2026-12-16 whole. 

`minesweeper.html` is the design and works: open it and use it. This file says what in it is binding and what a page cannot show. Where the two disagree about the look, the page wins; about behaviour, this file wins. Either way the other is corrected in the same commit. All measures are pixels at 96 DPI.

## Window

The window is the Windows 11 window that Impossible SDK gives every program. Nothing of it is drawn here.

- Title bar 32 px high; icon 16 x 16 at x = 16; title at x = 48 in 12/16 Regular; at least 48 px of free space to drag by. Values are those of the SDK's `TitleBar`.
- Minimise, maximise, restore and close are Windows' own, 46 x 32 each, with snap choices on the maximise button. The red of close, the rounded corners of 8 px, the border and the shadow are Windows' too.
- In an inactive window the title is `TextFillColorTertiary`, the icon half as strong and the surface `SolidBackgroundFillColorBase`.
- The surface runs at 160 degrees, dark `#1f2936`, `#1b232f` at 55 percent, `#1a2434`; light `#eef4fa`, `#eaf0f7` at 55 percent, `#e6eef8`. With Windows' transparency on, the SDK's Mica lies under it and it covers 80 percent; with transparency off it covers all. Frames are taken with transparency off.
- Flyouts are acrylic where the SDK has it. In a frame they have a plain fill, `#2b323c` in dark and `#f9fbfd` in light.

## Colours

| Name        | Where                              | Dark        | Light       |
| ----------- | ---------------------------------- | ----------- | ----------- |
| `dialogtop` | Dialog, upper part                 | `#ffffff0d` | `#ffffffff` |
| `flyout`    | Flyout, over acrylic               | `#2b323cf7` | `#f9fbfdfa` |
| `frame`     | Window border, drawn by Windows    | `#4a545f80` | `#1c3a5c4d` |
| `cyan`      | Accent: chosen, on, operators      | `#6be4fb`   | `#006a86`   |
| `orange`    | Second accent: the one thing to do | `#ffa95c`   | `#b64d00`   |
| `key`       | Key, number                        | `#ffffff14` | `#ffffffe6` |
| `key2`      | Key, other                         | `#ffffff0b` | `#ffffff8c` |
| `hot`       | Key under the pointer              | `#ffffff1c` | `#ffffff66` |
| `line`      | Hair line                          | `#ffffff17` | `#0b254017` |
| `flag`      | Flag, digit 5                      | `#ffa252`   | `#c45008`   |
| `base`      | Board behind the tiles             | `#0d1520a6` | `#a9bdd066` |
| `open`      | Open square                        | `#ffffff0d` | `#fbfdff`   |
| `t1`        | Covered tile, top                  | `#5a728a`   | `#c3d5e6`   |
| `t2`        | Covered tile, bottom               | `#43586d`   | `#adc3d8`   |
| `shade`     | Covered tile, lower edge           | `#22303f`   | `#8ba3bb`   |
| `one`       | Digit 1                            | `#68dafe`   | `#0062a3`   |
| `two`       | Digit 2                            | `#7cdfac`   | `#0a6b45`   |
| `three`     | Digit 3, wrong flag                | `#ff9287`   | `#b1271f`   |
| `four`      | Digit 4                            | `#c1abff`   | `#5b3fa6`   |

The button that matters most runs from `#ffb267` to `#ff9a3d`, its text is `#231504`. There is at most one in a view. Colours that Windows names are taken from the SDK by name:

| Windows resource                  | Dark        | Light       |
| --------------------------------- | ----------- | ----------- |
| `TextFillColorPrimary`            | `#ffffffff` | `#000000e4` |
| `TextFillColorSecondary`          | `#ffffffc5` | `#0000009e` |
| `TextFillColorTertiary`           | `#ffffff87` | `#00000072` |
| `TextFillColorDisabled`           | `#ffffff5d` | `#0000005c` |
| `SubtleFillColorSecondary`        | `#ffffff0f` | `#00000009` |
| `SubtleFillColorTertiary`         | `#ffffff0a` | `#00000006` |
| `ControlFillColorDefault`         | `#ffffff0f` | `#ffffffb3` |
| `ControlFillColorSecondary`       | `#ffffff15` | `#f9f9f980` |
| `ControlFillColorTertiary`        | `#ffffff08` | `#f9f9f94d` |
| `ControlStrokeColorDefault`       | `#ffffff12` | `#0000000f` |
| `ControlStrokeColorSecondary`     | `#ffffff18` | `#00000029` |
| `ControlStrongStrokeColorDefault` | `#ffffff8b` | `#00000072` |
| `ControlAltFillColorSecondary`    | `#00000019` | `#00000006` |
| `SolidBackgroundFillColorBase`    | `#202020ff` | `#f3f3f3ff` |
| `CardBackgroundFillColorDefault`  | `#ffffff0d` | `#ffffffb3` |
| `CardStrokeColorDefault`          | `#00000019` | `#0000000f` |
| `DividerStrokeColorDefault`       | `#ffffff15` | `#0000000f` |
| `SurfaceStrokeColorFlyout`        | `#00000033` | `#0000000f` |
| `SurfaceStrokeColorDefault`       | `#75757566` | `#75757566` |
| `SmokeFillColorDefault`           | `#0000004d` | `#0000004d` |

The theme follows Windows until the person chooses one. In a Windows contrast theme only system colours are used: text on window, highlight for what is chosen, button colours for keys and buttons, grey text for what is disabled. Nothing may be told by colour alone. Covered squares have a border and open ones none.

## Type and symbols

- Selenium UI in Light, Regular, Semibold and Bold, embedded from Impossible Fonts. Body is 14/20, small 12/16, the first row's heading 18/24 Semibold, a dialog's heading 20/28 Semibold. All numbers that change have digits of one width.
- Every symbol is an Impossible Symbol of the pinned SDK, 16 px in menus and buttons, 18 px in the first row. `check_design.py --symbols` compares the page with the SDK commit it names. The program's own icon comes from Impossible Brand through `identity/`.

## Controls

Buttons, switches, fields, menus, dialogs and cards are the SDK's, with the measures of WinUI: button 32 high, radius 4; menu item 32 high in a flyout of radius 8 that opens 4 px below its button and stays inside the window; dialog at most 360 wide over a smoke layer, with its buttons sharing the width. Rest, pointer over, pressed, disabled and focus come with them. Focus is a 2 px ring, 1 px outside, shown for the keyboard only.

Escape closes what was opened last: menu, then dialog. A click beside a menu closes it. After closing, the focus is back where it was.

## Layout

From the top: a row of 40 with the level as heading and menu, flag mode, pause and More, and in practice Undo and Hint before them; the counters (flags left, new game, time) of 62; the board with 14 at its sides; the message, when there is one; a foot of 40.

The window is as wide as its board and 28 more, at least 360 and 400 in practice. Easy is 427 x 573. A message makes the window taller and never moves the board. Tiles are 36 with gaps of 3 and a margin of 6. Where the screen is too small they shrink, to no less than 28, or 24 from 16 columns on; what still does not fit scrolls. Maximised, tiles grow up to 52 and the board stands in the middle.

## Board

- Covered tile: radius 5, from `t1` to `t2`, a light upper edge of 1 and a lower one of 3 (2 in light). Under the pointer it is lighter with a cyan ring. Pressed and open: `open`, flat.
- Digits are Bold, 0.55 of the tile; 1 to 4 have their colours, 5 is `flag`, 6 `cyan`, 7 primary and 8 secondary text. The digit itself tells them apart without colour.
- Flag: the filled symbol, half the tile, in `flag` in dark and `#a83f00` in light for contrast on the covered tile. Question mark: ?. After a loss the mines show, the one that was hit on `#c42b1c`, and a wrong flag becomes ✕ in `three`.
- Hint: the numbers to look at have a cyan ring of 2, the squares it is about an orange ring of 3. On hexagons the fill says it.
- Hexagons stand on their point, rows shifted by half, 1.155 times as high as wide, gaps of 2, digits 0.48 of the width. A square has the six beside it as neighbours. Hit testing follows the hexagon, not its box.

## Rules

- Easy 10 x 10 with 14 mines, Medium 15 x 13 with 34, Hard 24 x 16 with 81. Custom: 8 to 40 wide, 8 to 24 high, 5 mines up to 22 percent of the squares; a value outside is moved to the nearest one inside.
- The board is made after the first square is opened. That square and all its neighbours are free.
- Every board can be finished by reasoning. No board is played that was not proved, so "No guessing needed" stands in the foot of every game but practice. When a custom board cannot be proved after the first square, the message is "No board with 211 mines can be solved here without a guess." with Play with 180 (the number that can) and Change.
- The clock starts with the first open square, shows 000 to 999 and stops at the end and in pause. The counter goes below zero with a true minus sign.
- A win flags what is left. A loss shows the mines.
- Opening around a number works only when as many flags as its number touch it. A wrong flag can lose.

## Messages

Under the board, never over it, with the button that goes on at the right.

- Win: "Cleared in 00:42." and "That is your best Easy time.", "Your best Easy time is 00:38." or "Practice games are not counted." A non-practice Custom win shows only the elapsed time. Only a strictly faster time replaces a previous best for that shape and level.
- Loss: "That was a mine." and "Every board can be solved by reasoning. Practice mode shows you how.", or in practice "Undo takes the move back."
- Hint: "Look at the marked number.", then the reason with Open it, Open them, Flag it or Flag them. With contradicting flags: "Check your flags: something here does not add up." Before the first square: "Open any square first. The first one is never a mine."
- Pause covers the board with the plain surface: "The board is hidden while you are away." and Resume.

Reasons name numbers, not names of techniques: the flags a 2 has and the squares it has left, or what two numbers say together, or how many mines are left for how many squares.

## Menus

- Level: Easy, Medium and Hard with size and mines, Custom…, Square tiles, Hexagon tiles. It asks before it ends a running game.
- More: Practice mode, Statistics, How to play, Settings.

## Dialogs

- Custom board: three number boxes with their limits, Start and Cancel.
- Statistics: best time of each level, then games played, cleared with percent, current and longest streak, average time. Square and hexagon games are counted apart; the dialog shows those of the shape in play. Reset… asks first. "Not yet" stands where there is nothing.
- Settings: theme, Question marks, Show the timer, Sounds (off at first), Animations. Each acts at once.

## Motion and sound

Opening squares fade in as a wave from the one that was opened, at most 250 ms for any number. Mines after a loss and flags after a win take 600 ms. Any input ends a motion and counts at once. None of it happens with Animations off or with Windows' animations off. Sounds are made by a script in this repository, short and quiet, one for a move however many squares it opens.

## Keyboard, touch and screen reader

- Click, tap, Space or Enter opens. Right click, long press of 470 ms or F flags. Double click, middle click, both buttons or Enter on a number opens around it; the squares concerned look pressed while held. Leaving a square before release does nothing.
- Arrows move over the board, Home and End along the row, Page Up and Page Down along the column. F2 new game, P pause, H hint and Ctrl+Z undo in practice. F outside the board is flag mode, in which a tap flags. Ctrl with plus, minus, 0 and the wheel, and a pinch, zoom.
- A square is told as "Row 3, column 5, covered". An opening is told as the number of squares, a hint as its text, the end as its message.


## Scale and contrast

Right from 100 to 300 percent, on screens of unlike scale and in all four Windows contrast themes. A box is its measure times the scale, rounded once at its edges, so that neighbours never overlap or part. Lines stay at least one real pixel. Text is laid out at its real size and never stretched. Larger text in Windows makes rows grow; nothing is cut.

## Keeping

Everything is kept in one file in the person's own program folder, saved as it happens and replaced in one step. A damaged file is set aside, told once and never in the way of a start. Nothing is sent anywhere.

## Left out on purpose

A board of the day, and sharing a board by a code. The operator left both out on 2026-12-17.

## Acceptance

`python3 tools/check_native.py <state...>` draws the built program in each state and both themes, with the clock stopped, transparency off, reduced motion, 96 DPI and grey text smoothing, and gives frames and layout to `design/check_design.py --candidate`. A state passes when all four parts pass:

1. **Layout is exact.** Every element of `design/layout.json` is there and no other. Its box is within half a pixel; its text, size, weight, radius, ink and fill are equal.
2. **Every text and symbol is drawn.** Of the ink of each one that nothing covers, at most 60 percent may be missing or strange; an erased one measures 73 percent and more, a correct one at most 43.
3. **Fills are exact.** Away from text, symbols and edges no more than 0.05 percent of the pixels differ by more than 2 of 255.
4. **The whole frame is equal but for the smoothing of text.** At most 6.5 percent of the pixels differ by more than 16, 3.5 percent by more than 48 and 1 percent by more than 96, and the mean is at most 3.5.

Two correct renderers never smooth a letter alike, so a demand for zero different pixels can only be met by shipping the picture. The limits are about 1.5 times the most that was measured between Chromium on Linux and Edge on Windows with Windows' own text, over every state and both themes on 2026-12-17. All 28 Windows frames pass them. They are never raised to let a frame pass. The checker first proves itself: the same frame moved by one pixel, made three steps lighter, with a text erased, or with an element moved, missing or added has to be refused. The system buttons (138 x 32, top right) are Windows' and are left out.

While the program is being built, `--below-title` leaves out the title bar until the SDK's is hosted, and `--within` compares one element whose neighbours do not exist yet. The finished program passes every state without either.

Motion, sound, speed, scales, contrast and the screen reader are proved by the tests that `todo/` names.

| State | What it shows |
| --- | --- |
| Playing | Easy after one opening and four flags, 42 seconds |
| Ready | A new Easy board |
| Lost | The same board, a mine opened |
| Cleared | The same board, finished |
| Practice hint | The reason, with the squares marked |
| Hexagon tiles | Easy with the 14 mines of the HF deal on hexagons, one opening, 27 seconds |
| Medium | 15 x 13 after one opening |
| Paused | The board hidden |
| Difficulty menu | Levels and shapes |
| More menu | Practice, statistics, help and settings |
| Custom board | Three number boxes |
| Statistics | Numbers of a fixture |
| How to play | Rules and keys |
| Settings | All five |

The states are fixtures for the checker. A new person never sees their numbers, times or entries, and a release cannot be started in one.

## How to change the design

Change `minesweeper.html`, look at it, run `python3 design/check_design.py --write`, correct this file and commit the three together. A change of look needs the operator. `python3 design/check_design.py` replays the page and has to pass before and after.

## Licences

Selenium UI is under the SIL Open Font License 1.1, Impossible Symbols and the measures of WinUI under the MIT licence. Their notices go into the archive. The design itself is GPL-3.0-only, like the program.
