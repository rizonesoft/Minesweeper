# Building

Windows 11 or WSL on 64-bit x86, with Python 3.12 or newer and Git. The first build downloads its compiler and the other parts it needs, checks each by its hash and keeps them outside the repository.

## Get the source

The program is built with [Impossible SDK](https://github.com/rizonesoft/ImpossibleSDK), which stands beside it. `sdk.json` names the commit of the SDK that it is built with. Any checkout that has this commit will do: the build takes that commit out of its history.

```sh
git clone https://github.com/rizonesoft/ImpossibleSDK.git SDK
git clone https://github.com/rizonesoft/Minesweeper.git
cd Minesweeper
```

## Build

In Windows, in PowerShell:

```powershell
python ../SDK/tools/app_build.py . --no-test
```

In WSL:

```sh
python3 ../SDK/tools/app_build.py . --no-test
```

`Minesweeper.exe` is then in `build/windows`, or in `build/linux` when you built it in WSL. If the build says that the SDK does not have the pinned commit, run `git -C ../SDK fetch` and build again.

## Run the tests

The tests need to know where the programs are. These take a minute or two.

In Windows:

```powershell
$env:IMPOSSIBLE_BUILD = "build/windows"
python -m unittest tests.test_guide tests.test_engine tests.test_store
```

In WSL:

```sh
IMPOSSIBLE_BUILD=build/linux python3 -m unittest tests.test_guide tests.test_engine tests.test_store
```

Without `--no-test` the build runs all tests. That takes about an hour, and `tests.test_window` needs Pillow, NumPy, Node and a desktop whose main display is at 150 percent.

## Capture a frame

`window-capture.exe` draws one state of the program without opening a window. It writes the picture and the place of every control, `layout.json`, into a folder that is there already.

In Windows:

```powershell
mkdir build/frames
build/windows/window-capture.exe --design-state playing --theme dark --out build/frames
```

In WSL:

```sh
mkdir -p build/frames
build/linux/window-capture.exe --design-state playing --theme dark --out build/frames
```

The picture is `build/frames/playing-dark.png`. The other states are in the table `scenes` of `src/capture.c`, and the theme is `dark` or `light`.
