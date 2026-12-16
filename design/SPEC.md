# Minesweeper visual contract

Approved 2026-12-16. [Playable reference](minesweeper.html) · [Overview](minesweeper.png) · [Native pixel targets](frames/). The offline HTML owns the look and normal-play interactions. The frames record the approved preview states. Ship native Impossible UI and the C engine. The demo's random generator, test data and browser backdrop stay out of the application. Keep the planned reasoning solver and guaranteed solvability. Restrict hints and undo to practice, outside the default view.

## Windows 11 window contract

Every primary window, secondary window and dialog uses the Impossible SDK Windows 11 host and Impossible UI title bar appropriate to its role. Use one caption with SDK icon and title placement, reserved system button bounds, border, corners, backdrop and active, inactive, maximized, restored, theme and DPI states. Follow the host for drag, double-click, resize, system menu, Alt+Space, minimize, maximize, restore and close where supported. Place app actions in SDK title content slots clear of drag and caption hit areas. Preserve their focus order, glyphs, interaction and accessible names. New controls follow the SDK Windows 11 templates. The existing approved Minesweeper controls retain their custom appearance and behaviour.

The preview header occupies y=[0,43), including top padding. Keep the theme and flag-mode actions in order. Easy content measures 427 × 528. Its counters start at client y=15 and its board at y=75. Preserve the counters, reset, tiles, footer and game controls. Coordinates elsewhere in this document refer to the original preview. Map each content point (x,y) to (x,y−43) relative to the first row below the SDK caption at 96 DPI. Scale edges once. Add the measured SDK insets to size the outer window. Preview decoration, title measurements and desktop shadows are illustrative.

The import pin `a5ddf3e5de0a97b91c9dbed7552184d213d7b8f1` lacks the SDK TitleBar from SDK D05 T01 §27. Use the delivered, verified SDK pin and its `tools/winui/pin.json`, WinUI reference cases and gallery metrics when available. Record the revision and state. Continue client work independently. Never draw a substitute caption.

Keep the original PNGs intact. Build deterministic targets from the approved content layer before outer clipping, the approved app actions in their SDK slots and the independently measured SDK window reference. Compare the complete client, SDK chrome and assembled window at native size. Check both seams, corners, caption buttons and hit tests across scales. A one-pixel shift, duplicate title, overlapped action, missing target or stale candidate fails. Require zero differing pixels at 96 DPI for deterministic targets. No masking, scaling or accepting native output as its own reference. Until the SDK references exist, full-window parity stays open.

## Board

![Playing in dark mode](frames/playing-dark.png)

The preview occupies 427 × 571 for Easy at 96 DPI. All coordinates below are relative to the top left, excluding the desktop shadow and external system frame. Keep the 14 px content padding and use SDK window corners. Use Lato metrics as captured, with 13 px regular labels, tabular 23 px bold counters and 19.8 px weight 800 clues. Match the reference's baselines and glyph bounds.

| Element | x, y | Width × height | Layout |
| --- | --- | --- | --- |
| Preview header | 14, 14 | 399 × 29 | 20 px identity icon, 8 px gap, title, theme and flag toggles |
| Counters | 17, 58 | 393 × 42 | Flags left, reset centred in a 42 px circle, time right |
| Board | 14, 118 | 399 × 399 | 11 px radius, 6 px inset |
| First tile | 20, 124 | 36 × 36 | 39 px pitch both axes, 6 px radius |
| Footer | 14, 517 | 399 × 40 | Difficulty, status, question marks |

Keep 3 px gaps and one shared geometry for drawing, hit testing and keyboard focus. Covered tiles use a vertical gradient, 1 px white highlight at 19% opacity and 3 px inset lower edge. Open tiles lose the bevel. Hover brightens to 114% with a 1 px accent outline. Press previews the open surface. Use a 2 px focus outline. Preserve readable numerals and distinct shapes in high contrast. Scale shared edges once at DPI/96. Let larger boards scroll inside the available window and keep counters reachable.

| Role | Dark | Light |
| --- | --- | --- |
| Window / board | #1e2936 / #15212d | #edf2f6 / #cad5df |
| Text / secondary | #edf6ff / #b3c5d6 | #182839 / #54667a |
| Tile top / bottom | #495e73 / #354759 | #ffffff / #f2f5f9 |
| Lower edge / open | #253344 / #233241 | #a4b5c6 / #dfe7ee |
| Accent / flag | #6be4fb / #ffa252 | #007896 / #c45008 |
| Clues 1 / 2 | #68dafe / #7cdfac | #006aaf / #09764c |
| Clues 3 / 4 | #ff9287 / #c1abff | #b82e26 / #6248ab |

Clues 5 through 8 use flag, accent, text and secondary respectively. A hit uses #be3f39 with a white burst. Mark incorrect flags with a cross.

## Shared symbols

Use the pinned Impossible SDK 20 px Impossible Symbols drawings. The offline copy includes the SDK licence. Verify the embedded artwork with `python3 design/check_symbols.py` against the sibling SDK. Keep accessible action names independent of glyphs.

| Action | Native ID | Source |
| --- | --- | --- |
| Switch to light | IM_ICON_BRIGHTNESS | Regular Brightness |
| Switch to dark | IM_ICON_QUIET_HOURS | Regular QuietHours |
| New game | IM_ICON_REFRESH | Regular Refresh |
| Time | IM_ICON_CLOCK | Regular Clock |
| Flag mode, count and tiles | IM_ICON_FLAG | Filled Flag |

The app identity stays in `identity/icon-64.png`. Use the shared SDK render path for control symbols. Avoid font fallback and locally redrawn paths. Keep all eight rays separate from the sun disc.

## Controls and persistence

![Ready in light mode](frames/ready-light.png)

Easy is 10 × 10 with 14, Medium 15 × 13 with 34 and Hard 24 × 16 with 81. The counter equals total minus flags. Start at Ready and 000. The first reveal is safe and starts the clock at 001. Cap at 999. Flood empty regions. Right-click, long press or F cycles flag, question and clear, skipping question when disabled. Flag mode makes primary taps mark. Double-click, middle-click, both buttons or Enter on a numbered tile opens its unflagged neighbours only when the flag count matches. Wrong flags can lose. Use arrows for navigation. Cancelled gestures cannot reveal a tile.

Freeze input and time on Game over or Cleared. Reveal missed hazards and wrong flags on loss. Flag remaining hazards on win. F2 or reset starts a new board. Switching difficulty resets the board. Theme changes preserve play. Persist the board, clock, best times and preferences safely. Verify restore after restart, damaged data recovery, empty state and changing each preference back. Preserve native window commands.

## Pixel acceptance

Use an English 96 DPI sRGB capture with pointer outside, no focus ring, Easy, question marks enabled and flag mode off. Capture only the actual app surface. Originals use Chromium 159.0.8154.6 at scale 1, 551 × 621 viewport and the preview backdrop at rounded corners. The four states have dark and light PNGs under `frames/{ready,playing,lost,won}-{dark,light}.png`.

1. Ready is an unopened board. For the other states use a test-only fixture with zero-based row-major hazard indices 1, 2, 30, 41, 47, 50, 52, 58, 65, 66, 68, 71, 80, 91.
2. Playing opens index 44 and marks 1, 2, 30 and 41. Freeze at 042. Lost opens 47 from Playing. Won instead opens all safe cells from Playing. Render each state in both themes.
3. Compare each native PNG at original dimensions to its assembled target from the Windows 11 window contract with zero differing pixels. Reject missing states, wrong dimensions, colour or typography drift and even a single changed pixel. No masks, tolerance, resizing or browser output as native evidence. Save candidate SHA, DPI, actuals, counts and difference images. Never regenerate targets from implementation output.
4. Separately exercise 125%, 150%, 200% and 300%, high contrast, all difficulties, overflow, keyboard, touch, error recovery and practice. Record geometry, reachability and focus evidence. Only the eight named states carry exact image targets.
