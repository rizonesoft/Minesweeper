<!-- page:head -->

<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="identity/banner-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="identity/banner-light.png">
  <img alt="Minesweeper: A mine-finding puzzle whose boards never need a guess, on squares or hexagons." src="identity/banner-light.png" width="100%">
</picture>

<br>
<br>

[![Build](https://github.com/rizonesoft/Minesweeper/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/rizonesoft/Minesweeper/actions/workflows/build.yml)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)
[![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4)](https://github.com/rizonesoft/ImpossibleSDK/blob/main/abi/tiers.json)
[![For Impossible OS](https://img.shields.io/badge/for-Impossible%20OS-1B6FE0)](https://impossibleos.co/)

[Website](https://minesweeper.impossibleos.co/) · [Impossible OS](https://impossibleos.co/) · [Impossible SDK](https://sdk.impossibleos.co/) · [Impossible Brand](https://brand.impossibleos.co/) · [Impossible Icons](https://icons.impossibleos.co/) · [Impossible Cursors](https://cursors.impossibleos.co/) · [Impossible Wallpapers](https://wallpapers.impossibleos.co/) · [Impossible Sounds](https://sounds.impossibleos.co/) · [Impossible Fonts](https://fonts.impossibleos.co/) · [Impossible Iodine](https://iodine.impossibleos.co/)

</div>

A mine-finding puzzle whose boards never need a guess, on squares or hexagons.

<!-- /page:head -->

<!-- page:status -->

> [!NOTE]
> **Status: no release yet today.** It is being built, and parts of it are missing.

<!-- /page:status -->

## What can it do?

<!-- page:what -->

- No guessing: every board can be solved by reasoning alone, and the first square you open is never a mine.
- Easy, Medium and Hard, each with square or hexagon tiles.
- Practice mode shows a square that can be decided now, says why, and takes moves back, even the one that hit a mine.
- Close it whenever you like: the game waits as you left it.
- Mouse, touch, pen or keyboard alone, with light, dark and contrast themes.
- Everything stays on your computer: the program has no function for a network.

<!-- /page:what -->

<!-- page:screenshots -->

<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/medium-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/medium-light.png">
  <img alt="A Medium game in play: 15 by 13 squares with the middle opened, coloured numbers from 1 to 4, 34 mines to find and 64 seconds on the clock." src="docs/screenshots/medium-light.png" width="622">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/hexagon-tiles-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/hexagon-tiles-light.png">
  <img alt="An Easy game on hexagon tiles: the upper left is open, and each number counts the mines among its six neighbours." src="docs/screenshots/hexagon-tiles-light.png" width="443">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/practice-hint-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/practice-hint-light.png">
  <img alt="Practice mode on an Easy board: a hint rings three squares and says that the 2 beside them already has all its mines, so they are safe. A button opens them." src="docs/screenshots/practice-hint-light.png" width="427">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/cleared-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/cleared-light.png">
  <img alt="A finished Easy game: every safe square is open, all 14 mines are flagged, and a card gives the time and the best Easy time, with a New game button." src="docs/screenshots/cleared-light.png" width="427">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/statistics-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/statistics-light.png">
  <img alt="The statistics: best time for each level, games played, games cleared, current and longest streak, and the average Easy time." src="docs/screenshots/statistics-light.png" width="427">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/settings-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/settings-light.png">
  <img alt="The settings: the theme, question marks, the timer, sounds and animations, each with its switch or list." src="docs/screenshots/settings-light.png" width="427">
</picture>

</div>

<!-- /page:screenshots -->

## How do I get Minesweeper?

<!-- page:get -->

There is no download yet. Build it on Windows or in WSL, with Python 3.12 or newer (in WSL the command is `python3`):

```
git clone https://github.com/rizonesoft/ImpossibleSDK.git SDK
git clone https://github.com/rizonesoft/Minesweeper.git Minesweeper
python SDK/tools/bootstrap.py
python SDK/tools/app_build.py Minesweeper
```

The two folders stand beside each other. The build uses the commit of Impossible SDK that `sdk.json` names.

<!-- /page:get -->

The last command also runs all tests. That takes about an hour and needs Node, a display at 150 percent and a few Python packages. Put `--no-test` behind it to get the program alone. [Building](docs/building.md#run-the-tests) says more.

## Why do you never have to guess?

A board is dealt when you open your first square, and it is kept only if the program can solve it from there without a guess. It thinks as you would: this number has all its mines, these two numbers share a square, only so many mines are left. When you are stuck, there is always a square that you can decide. Practice mode shows it and tells you why.

## What is not there yet?

- Boards of your own size. The menu has the entry, and it does nothing so far.
- A larger view of the board. Until then, raise the scale of the display in Windows.
- A screen reader is not told what is on the board.

The [plan](todo/01-minesweeper/TODO-01-minesweeper.md) names what comes next and what is finished.

## Where is the guide?

[The guide](docs/guide/start.md) has a page each for [playing](docs/guide/playing.md), [keys, mouse and touch](docs/guide/keys.md), [settings and statistics](docs/guide/settings.md), [where your game is kept](docs/guide/files.md) and [accessibility](docs/guide/accessibility.md).

## How is it built and tested?

[![C23](https://img.shields.io/badge/C23-freestanding-262D3A)](https://github.com/rizonesoft/ImpossibleSDK/blob/main/include/impossible/base.h)

It is written in C23 on [Impossible SDK](https://github.com/rizonesoft/ImpossibleSDK), without a C runtime, and it is one file with nothing to install beside it. `engine/` holds the rules and the solver and knows no window. `src/` is the program around it.

[Building](docs/building.md) has the commands for the build, the tests and the pictures, on Windows and in WSL. Every push to `main` and every pull request is tested on GitHub. Two tests need a display or a sound device that is not there, so they run on a computer of our own.

How it looks was drawn first. [design/SPEC.md](design/SPEC.md) is the contract and `design/minesweeper.html` the working design; its pictures in `design/frames` are what the tests compare the program with.

## License

<!-- page:licence -->

GPL-3.0-only. See [LICENSE](LICENSE).

<!-- /page:licence -->
