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
export IMPOSSIBLE_BUILD=build/linux
python3 -m unittest tests.test_guide tests.test_engine tests.test_store
```

Without `--no-test` the build runs all tests. That takes about an hour. It needs Node, a desktop whose main display is at 150 percent, and the packages of `tools/ci-requirements.txt`. In WSL they go into an environment of their own:

```sh
python3 -m venv build/venv
. build/venv/bin/activate
python3 -m pip install -r tools/ci-requirements.txt
python3 -m playwright install chromium
```

## What GitHub runs

Every push to `main` and every pull request is built and tested by `.github/workflows/build.yml`:

| Job | System | What it does |
| --- | --- | --- |
| Build on Windows | Windows | Builds the program and all tests, once, and holds the limits of `app.json` |
| Build on Linux | Linux | Builds the program |
| Test on Windows | Windows | Runs every test in parts, on several machines at once, from the one build |
| Test on Linux | Linux | Runs the tests that need no Windows program |
| Every test ran | Linux | Compares the reports with the list of all tests |

Three tests do not run there. Run them on a computer of your own:

- `test_input_is_seen_at_once`: the display of a hosted machine is not at 150 percent, where the limit is set. Run `python3 tools/measure_input.py --busy 4 --sounds`.
- `test_real_program`: a hosted machine has no sound device. Run `python3 -m unittest tests.test_sounds.Played.test_real_program`.
- `test_production_audit_rejects_planted_fault`: `build.yml` does not install the Node packages of `tools/site/a11y`; `site.yml` audits the site. Run `python3 -m unittest tests.test_readme.Readme.test_production_audit_rejects_planted_fault`.

`tools/ci_tests.py` says what a green run is worth. For a commit that is not on `main` and changes the workflow, a test or a tool, it names the files that a person has to read first:

```sh
python3 tools/ci_tests.py of HEAD
```

## Capture a frame

`Minesweeper-capture.exe` draws one state of the program without opening a window. It writes the picture and the place of every control, `layout.json`, into a folder that is there already.

In Windows:

```powershell
mkdir build/frames
build/windows/Minesweeper-capture.exe --design-state playing --theme dark --out build/frames
```

In WSL:

```sh
mkdir -p build/frames
build/linux/Minesweeper-capture.exe --design-state playing --theme dark --out build/frames
```

The picture is `build/frames/playing-dark.png`. The other states are in the table `scenes` of `src/capture.c`, and the theme is `dark` or `light`.

## Update the README

Impossible SDK writes the banner, status, features, pictures and licence of `README.md` from `page` of `app.json`; the other words are written by hand. After a change of `page` or of the look, build the program and make them again. `tools/readme_kit.py` uses the commit of Impossible SDK that `sdk.json` names, however new the one beside this repository is:

```sh
python3 tools/readme_kit.py screenshots
python3 tools/readme_kit.py readme
python3 tools/readme_kit.py guide
python3 tools/readme_kit.py check
python3 tools/readme_kit.py check --live
```

The build refuses a README that says something else than `app.json`, and `tests/test_readme.py` finds a picture that the program would draw differently.

## Look at the website

Impossible SDK makes [minesweeper.impossibleos.co](https://minesweeper.impossibleos.co/) from `page` of `app.json`, `docs/screenshots`, `docs/building.md` and `docs/guide`. `.github/workflows/site.yml` publishes it after each push to `main` and compares it with what was built. The audit uses the Node packages and browser pinned in the SDK's `tools/site/a11y/package.json`:

```sh
npm ci --prefix ../SDK/tools/site/a11y
npx --prefix ../SDK/tools/site/a11y playwright-core install chromium-headless-shell
python3 tools/readme_kit.py site --out build/site --audit
python3 tools/readme_kit.py audit build/site
python3 tools/readme_kit.py live same build/site --base https://minesweeper.impossibleos.co/
```
