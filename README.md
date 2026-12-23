# Minesweeper

A program for Windows and, later, Impossible OS, built on Impossible SDK. Status: started, no release yet.

## Build

Clone Impossible SDK beside this folder at the commit in `sdk.json`, then run this in Windows or WSL:

```
python ../SDK/tools/app_build.py .
```

`engine/` has no window and calls no Windows function. `src/` is the program around it.

[docs/guide](docs/guide/README.md) is the guide for players and [docs/building.md](docs/building.md) says how to build, test and capture.

## Design

The Windows build opens the first row, counters, board area and footer. The board and control actions are still in development. From WSL, `python3 tools/check_native.py ready --within Difficulty` compares the native heading in both themes. It uses `window-capture.exe` from the build folder. The release program refuses capture switches.

[design/SPEC.md](design/SPEC.md) is the contract and `design/minesweeper.html` the working design. `python3 design/check_design.py` compares the page with its frames; it needs Playwright with Chromium, Pillow and NumPy.

## License

GPL-3.0-only. See [LICENSE](LICENSE).


