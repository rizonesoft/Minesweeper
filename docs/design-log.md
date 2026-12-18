# Hexagon board

The Windows test program renders these tiles with the production board paths, Bold face and Impossible Symbols. Run `hex-view-tests.exe sheet` in an empty scratch folder to produce `hexagon-states.png`. A pre-existing file is refused.

![Hexagon tile states in dark and light](hexagon-states.png)

Read the dark group first, then the light group. Each group repeats the same three rows from left to right.

1. Covered, open and empty, hovered, pressed, flagged, questioned.
2. One, two, three, four, five, six.
3. Mine, hit mine, wrong flag, keyboard focus, hint clue, hint target.

The pressed tile uses the same flat fill as an empty open tile while the contact is held. A hover outline follows a pen after release until it leaves proximity. A clue has a cyan tint and a target has the flag fill. In Windows contrast mode the target uses the system highlight and highlight text.

## Design inspection, 2026-12-18

The inspection suggested a heavier wrong-flag cross, stronger contrast on clue digits, a second visual cue on the solid target, and a lower shadow following the sloping sides. Each would change the approved design. The current implementation retains the regular SDK Clear symbol in the three colour, the digit roles on a 35 percent cyan clue fill, the solid flag-colour target, and the rectangular inset shadow clipped to the polygon. The light reference has the same short shadow at the bottom point. Changes to these treatments need operator approval.
