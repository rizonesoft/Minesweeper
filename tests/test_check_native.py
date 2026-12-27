"""Exercise the real CLI and comparator with a single-capture producer."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch
import contextlib

ROOT = Path(__file__).resolve().parents[1]
CHECK = ROOT / "tools/check_native.py"


def capture():
    import argparse
    import shutil
    from PIL import Image, ImageChops

    parser = argparse.ArgumentParser()
    parser.add_argument("--design-state")
    parser.add_argument("--theme")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    state, theme = args.design_state, args.theme
    key = f"{state}-{theme}"
    with open("calls", "a") as log:
        print(key, file=log)
    mode = os.environ["FAULT"] if key == os.environ["TARGET"] or os.environ["TARGET"] == "*" else ""
    if mode == "hang":
        child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(90)"])
        Path("pid").write_text(str(child.pid))
        time.sleep(90)
    if mode == "missing":
        return
    layout = json.loads((ROOT / "design/layout.json").read_text(encoding="utf-8"))[state]
    for item in layout["items"]:
        for field in ("ink", "fill"):
            item[field] = item[field][int(theme == "light")]
    frame = args.out / (key + ".png")
    shutil.copy(ROOT / "design/frames" / frame.name, frame)
    if mode == "png":
        frame.write_bytes(frame.read_bytes()[:40])
    elif mode == "trailer":
        frame.write_bytes(frame.read_bytes()[:-12])
    elif mode == "oversize":
        image = Image.open(frame).convert("RGB")
        image.crop((0, 0, image.width + 1, image.height)).save(frame)
    elif mode in ("size", "colour", "erase"):
        image = Image.open(frame).convert("RGB")
        if mode == "size":
            image = image.crop((0, 0, 20, 20))
        elif mode == "colour":
            image = ImageChops.add(image, Image.new("RGB", image.size, (3, 3, 3)))
        else:
            image.paste(image.getpixel((47, 8)), (48, 8, 119, 24))
        image.save(frame)
    elif mode == "shift":
        for item in layout["items"][2:5]:
            item["box"][0] += 1
    elif mode == "round":
        layout["items"][13]["box"][0] -= .5
        layout["items"][14]["box"][0] -= 1
    elif mode == "half":
        next(item for item in layout["items"] if item["name"] == "Game board")["box"][0] += .5
    elif mode == "sibling":
        layout["items"][7]["box"][0] += 1
    elif mode == "menu-item":
        next(item for item in reversed(layout["items"]) if item["text"])["box"][0] += 1
    elif mode == "answer":
        next(item for item in layout["items"] if item["name"] == "Open them")["box"][0] += 1
    elif mode.startswith("move:"):
        next(item for item in reversed(layout["items"]) if item["name"] == mode[5:])["box"][1] += 1
    elif mode == "title":
        layout["items"][1]["text"] = "wrong"
    elif mode == "ink":
        layout["items"][3]["ink"] = "wrong"
    (args.out / "layout.json").write_text("{" if mode == "json" else json.dumps({state: layout}), encoding="utf-8")
    if mode == "exit":
        sys.exit(7)


def running(pid):
    """Whether this process is still there and has not ended."""
    if os.name == "posix":
        status = Path(f"/proc/{pid}/stat")
        return status.exists() and status.read_text().split()[2] != "Z"
    import ctypes
    from ctypes import wintypes as w
    kernel = ctypes.WinDLL("kernel32")
    kernel.OpenProcess.restype = w.HANDLE
    handle = w.HANDLE(kernel.OpenProcess(0x100000, False, pid))
    if not handle:
        return False
    try:
        return kernel.WaitForSingleObject(handle, 0) != 0
    finally:
        kernel.CloseHandle(handle)


@unittest.skipUnless(importlib.util.find_spec("PIL") and importlib.util.find_spec("numpy"), "needs Pillow and NumPy")
class Native(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)

    def check(self, *args, fault="", target="ready-light", success=False, ready="ready"):
        result = subprocess.run([sys.executable, CHECK, "--program", Path(__file__).resolve(), *args],
                                cwd=self.root, env=dict(os.environ, **dict.fromkeys(("TMPDIR", "TEMP", "TMP"), str(self.root)),
                                         FAULT=fault, TARGET=target),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(result.returncode == 0, success, result.stdout)
        if not success:
            self.assertIn(ready, result.stdout.lower())
        return result.stdout

    def test_all_and_subset(self):
        self.check(success=True)
        states = json.loads((ROOT / "design/layout.json").read_text(encoding="utf-8"))
        calls = self.root / "calls"
        self.assertCountEqual(calls.read_text().splitlines(), [f"{s}-{t}" for s in states for t in ("dark", "light")])
        calls.unlink()
        self.check("Playing", "Ready", fault="colour")
        self.assertEqual(calls.read_text().splitlines(), ["playing-dark", "playing-light", "ready-dark", "ready-light"])
        self.check("Ready unknown")

    def test_capture_failures(self):
        self.check("Ready", success=True)
        for fault in ("missing", "exit", "png", "json", "size", "erase", "shift", "ink"):
            with self.subTest(fault=fault):
                self.assertIn("ready-light", self.check("Ready", fault=fault))
        self.check("Ready", fault="shift", target="ready-dark")

    def test_difference_survives_cleanup(self):
        from PIL import Image
        output = self.check("Ready", fault="colour", target="*")
        for theme in ("dark", "light"):
            path, = self.root.rglob(f"ready-{theme}.png")
            self.assertIn(str(path), output)
            with Image.open(path) as image:
                self.assertEqual(image.getpixel((100, 100)), (3, 3, 3))

    def test_partial(self):
        self.check("Ready", fault="title", target="*")
        for flags in (("--below-title",), ("--within", "Difficulty")):
            self.check("Ready", *flags, fault="title", target="*", success=True)
            self.check("Ready", *flags, fault="oversize")
            self.check("Ready", *flags, fault="shift", target="*")
            self.check("Ready", *flags, fault="ink", target="*")
        for name in ("unknown", "symbol"):
            self.assertIn("ready:", self.check("Ready", "--within", name))

    def test_trailer(self):
        self.assertIn("ready-light", self.check("Ready", fault="trailer"))

    def test_rounding(self):
        self.check("Ready", "--within", "New game (F2)", fault="round", target="*")

    def test_half_pixel(self):
        self.check("Lost", "--within", "Game board", fault="half", target="*", success=True)

    def test_sibling(self):
        self.check("Ready", "--within", "Difficulty", fault="sibling", target="*", success=True)
        self.check("Ready", "--below-title", fault="sibling", target="*")

    def test_menus(self):
        for state in ("difficulty-menu", "more-menu"):
            self.check(state, "--below-title", target="*", success=True)
            output = self.check(state, "--below-title", fault="menu-item", target="*", ready=state)
            self.assertIn("Failed comparison for " + state, output)

    def test_hint(self):
        self.check("practice-hint", "--below-title", target="*", success=True)
        output = self.check("practice-hint", "--below-title", fault="answer", target="*", ready="practice-hint")
        self.assertIn("Failed comparison for practice-hint", output)

    def test_dialogs(self):
        for state, names in (("statistics", ("41 (64%)", "Reset\u2026")), ("how-to-play", ("Flag", "Close")),
                             ("settings", ("Sounds", "card", "knob")),
                             ("custom-board", ("Width", "5 to 47", "Start"))):
            self.check(state, "--below-title", target="*", success=True)
            for name in names:
                output = self.check(state, "--below-title", fault="move:" + name, target="*", ready=state)
                self.assertIn("Failed comparison for " + state, output)

    def test_full_scratch(self):
        sys.path.insert(0, str(ROOT))
        self.addCleanup(sys.path.pop, 0)
        from tools import check_native
        with contextlib.chdir(self.root), patch.dict(os.environ, FAULT="", TARGET="*"), \
                patch.object(sys, "argv", [str(CHECK), "Ready", "Lost", "--program", str(Path(__file__).resolve())]), \
                patch.object(Path, "write_text", side_effect=OSError("disk full")):
            with self.assertRaisesRegex(SystemExit, "ready, lost: .*disk full"):
                check_native.main()

    def test_tree(self):
        sys.path.insert(0, str(ROOT))
        self.addCleanup(sys.path.pop, 0)
        from tools import check_native
        self.assertEqual(check_native.TIMEOUT, 30)
        start = time.monotonic()
        with contextlib.chdir(self.root), patch.dict(os.environ, FAULT="hang", TARGET="*"), \
                patch.object(check_native, "TIMEOUT", 1), \
                patch.object(sys, "argv", [str(CHECK), "Ready", "--program", str(Path(__file__).resolve())]):
            with self.assertRaisesRegex(SystemExit, "ready-dark: .*timed out"):
                check_native.main()
        self.assertLess(time.monotonic() - start, 45)  # the sleepers sleep for 90
        pid = int((self.root / "pid").read_text())
        for _ in range(100):
            if not running(pid):
                return
            time.sleep(.05)
        self.fail("sleeping child survived")


if __name__ == "__main__":
    capture()
