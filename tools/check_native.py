#!/usr/bin/env python3
"""Capture the Windows build from WSL and compare it with the approved design.

With no states, check every state. Each invocation produces <slug>-<theme>.png
and layout.json containing {slug: {size, items}} with single-theme ink and fill.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from design import check_design as design

TIMEOUT = 30


def run_tree(command, timeout):
    with subprocess.Popen(command, start_new_session=True) as process:
        try:
            status = process.wait(timeout)
        finally:
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
        if status:
            raise subprocess.CalledProcessError(status, command)


def windows_capture(program, state, theme, folder):
    def windows(path):
        return subprocess.check_output(["wslpath", "-w", path], text=True).strip()

    python = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
    launcher = [python] if python else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
    helper = Path(__file__).with_name("windows_capture.py")
    command = [*launcher, windows(helper), str(TIMEOUT), windows(program),
               "--design-state", state, "--theme", theme, "--out", windows(folder)]
    # EOF on the private pipe tells the Windows job owner that WSL went away.
    with subprocess.Popen(command, stdin=subprocess.PIPE) as process:
        try:
            code = process.wait()
        finally:
            process.stdin.close()
        if code == 124:
            raise subprocess.TimeoutExpired(program, TIMEOUT)
        if code:
            raise subprocess.CalledProcessError(code, command)


def capture(program, state, theme, folder):
    if program.suffix.lower() == ".exe":
        windows_capture(program, state, theme, folder)
    else:
        command = [sys.executable, program] if program.suffix == ".py" else [program]
        run_tree([*command, "--design-state", state, "--theme", theme, "--out", folder], TIMEOUT)
    key = f"{state}-{theme}"
    frame = folder / f"{key}.png"
    with frame.open("rb") as stream:
        stream.seek(-12, os.SEEK_END)
        if stream.read() != b"\0\0\0\0IEND\xaeB`\x82":
            raise ValueError("incomplete PNG trailer")
    with design.Image.open(frame, formats=["PNG"]) as image:
        image.verify()
    with design.Image.open(frame) as image:
        image.load()
    layout = json.loads((folder / "layout.json").read_text(encoding="utf-8"))
    if list(layout) != [state]:
        raise ValueError("expected exactly one layout for " + state)
    frame.rename(folder.parent / frame.name)
    return layout[state]


def join(dark, light):
    if dark["size"] != light["size"]:
        raise ValueError("theme sizes differ")
    items = []
    for a, b in zip(dark["items"], light["items"], strict=True):
        colours = {field: [a.pop(field), b.pop(field)] for field in ("ink", "fill")}
        if a != b:
            raise ValueError(f"theme layouts differ at {a['name']}")
        items.append({**a, **colours})
    return {"size": dark["size"], "items": items}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("states", nargs="*", type=design.slug)
    parser.add_argument("--program", type=Path, default=ROOT / "build/linux/window-capture.exe")
    parser.add_argument("--below-title", action="store_true")
    parser.add_argument("--within")
    args = parser.parse_args()
    known = json.loads(design.LAYOUT.read_text(encoding="utf-8"))
    states = list(dict.fromkeys(args.states or known))
    for state in states:
        if state not in known:
            parser.error(f"unknown state {state}")
    try:
        return compare(args, states)
    except OSError as error:
        sys.exit(f"{', '.join(states)}: cannot complete comparison: {error}")


def compare(args, states):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        layouts = {}
        for state in states:
            pair = []
            try:
                for theme in design.THEMES:
                    key = f"{state}-{theme}"
                    folder = root / key
                    folder.mkdir()
                    pair.append(capture(args.program.resolve(), state, theme, folder))
                key = f"{state}-dark and {state}-light"
                layouts[state] = join(*pair)
            except subprocess.CalledProcessError as error:
                sys.exit(f"{key}: capture exited with status {error.returncode}")
            except (OSError, SyntaxError, subprocess.SubprocessError, KeyError, TypeError, ValueError) as error:
                sys.exit(f"{key}: {error}")
        (root / "layout.json").write_text(json.dumps(layouts), encoding="utf-8")
        command = [sys.executable, design.__file__, "--candidate", root, "--states", *states]
        if args.below_title:
            command.append("--below-title")
        if args.within is not None:
            command.extend(["--within", args.within])
        result = subprocess.run(command)
        if result.returncode:
            print("Failed comparison for " + ", ".join(states), file=sys.stderr)
        return result.returncode


if __name__ == "__main__":
    sys.exit(main())
