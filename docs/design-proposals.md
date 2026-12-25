# Design proposals

Approved-design flaws noted by design checks for the operator to consider. None hold a stamp, and none change the approved frames until the operator decides.

- `design/frames/hexagon-tiles-light.png`: covered hexagons are poorly separated from pale gaps; darken the gap or give each covered hexagon a continuous lower edge (noted in D01 T01 §29 Opus design check).
- `design/frames/hexagon-tiles-light.png`: lower shade on covered hexagons appears as small dark ticks at bottom points; carry the shade evenly along both lower sides or remove it (noted in D01 T01 §29 Opus design check).
- `design/frames/hexagon-tiles-dark.png`: empty open hexagons blend into the dark board background; lighten the open fill slightly or add a faint outline (noted in D01 T01 §29 Opus design check).
- `design/frames/cleared-light.png`: flag mode button stays at full strength on a finished board while Pause beside it is dimmed; dim flag mode as well when the game ends (noted in D01 T01 §29 Opus design check; also tracked in D01 T01 §28).
- `design/frames/cleared-dark.png`: flag mode button stays at full strength on a finished board while Pause beside it is dimmed in dark theme; dim both when the game ends (noted in D01 T01 §29 Opus design check; also tracked in D01 T01 §28).
- `design/frames/settings-light.png`, `design/frames/settings-dark.png`: App theme description wraps across three narrow lines with "one" alone on the last line, making the first card ~84 px vs ~56 px for others; shorten to fit one or two lines (e.g. "Follows Windows by default") or narrow the drop-down (noted in SDK d8aee5347 adoption Opus design check).
- `design/frames/settings-light.png`, `design/frames/settings-dark.png`: Question marks description ("Right click goes flag, question mark, empty") reads as a broken sentence; reword to "Right-click cycles through flag, question mark and empty" (noted in SDK d8aee5347 adoption Opus design check).
