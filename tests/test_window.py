import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Window(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "preview requires Node")
    def test_preview_surplus(self):
        page = (ROOT / "design/minesweeper.html").read_text(encoding="utf8")
        pad = re.search(r"const pad=.*", page)[0]
        expression = re.search(r"#left'\).textContent=([^;]+)", page)[1]
        script = pad + "\nfor(const left of [14,0,-1,-100,-955]) console.log(" + expression + ")"
        self.assertEqual(subprocess.check_output(["node", "-e", script]).decode().splitlines(),
                         ["014", "000", "−01", "−100", "−955"])

    def test_shell(self):
        subprocess.run([str(Path(os.environ["IMPOSSIBLE_BUILD"]) / "window-tests.exe")], check=True, timeout=30)

    def test_play(self):
        subprocess.run([str(Path(os.environ["IMPOSSIBLE_BUILD"]) / "play-tests.exe")], check=True, timeout=120)

    def test_hex_board(self):
        subprocess.run([str(Path(os.environ["IMPOSSIBLE_BUILD"]) / "hex-view-tests.exe")],
                       check=True, timeout=120)

    def test_square_board(self):
        subprocess.run([str(Path(os.environ["IMPOSSIBLE_BUILD"]) / "board-view-tests.exe")],
                       check=True, timeout=900)

    @unittest.skipUnless(os.name == "posix", "WSL native comparator")
    def test_square_frames(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "window-capture.exe"
        for args in (["Ready", "Playing", "Medium", "--below-title"],
                     ["Lost", "Cleared", "--within", "Game board"]):
            subprocess.run([sys.executable, ROOT / "tools/check_native.py", "--program", exe, *args], check=True)

    def test_launch_and_capture(self):
        build = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve()
        if os.name == "nt":
            command = [sys.executable, __file__, str(build)]
        else:
            def windows(path):
                return subprocess.check_output(["wslpath", "-w", path], text=True).strip()
            python = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
            launcher = [python] if python else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
            command = [*launcher, windows(Path(__file__).resolve()), windows(build)]
        with subprocess.Popen(command, stdin=subprocess.PIPE) as child:
            try:
                self.assertEqual(child.wait(timeout=90), 0)
            finally:
                child.stdin.close()

    def exercise(self, build, folder):
        import ctypes as ct
        from ctypes import wintypes as w
        import json
        import time

        exe = build / "Minesweeper.exe"
        capture = build / "window-capture.exe"
        user = ct.WinDLL("user32")
        windows = []

        @ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        def visit(handle, pid):
            owner = w.DWORD()
            user.GetWindowThreadProcessId(w.HWND(handle), ct.byref(owner))
            if owner.value == pid and user.IsWindowVisible(w.HWND(handle)):
                windows.append(handle)
            return True

        with subprocess.Popen([exe], cwd=folder) as app:
            try:
                for _ in range(100):
                    user.EnumWindows(visit, app.pid)
                    if windows or app.poll() is not None:
                        break
                    time.sleep(.05)
                self.assertTrue(windows)
                # A visible window can still be waiting for its first WM_PAINT.
                self.assertEqual(user.WaitForInputIdle(w.HANDLE(app._handle), 5000), 0)
                self.assertTrue(user.PostMessageW(w.HWND(windows[0]), 0x10, 0, 0))
                self.assertEqual(app.wait(timeout=10), 0)
            finally:
                if app.poll() is None:
                    app.kill()

        def run(program, *arguments):
            return subprocess.run([program, *arguments], cwd=folder, timeout=10).returncode

        saved = folder / "game.bin"
        saved.write_bytes(b"untouched")
        options = ["--design-state", "ready", "--theme", "dark", "--out"]
        self.assertEqual(run(exe, *options, folder), 2)
        self.assertEqual(run(build / "capture-fault.exe", *options, folder), 1)
        for invalid in [[], options, [*options, ""], [*options, folder, "extra"],
                        ["--design-state", "bad", *options[2:], folder],
                        [*options[:3], "bad", "--out", folder]]:
            self.assertEqual(run(capture, *invalid), 2)
        self.assertEqual(run(capture, *options, folder / "missing"), 1)
        self.assertEqual(list(folder.iterdir()), [saved])
        layout = folder / "layout.json"
        with layout.open("wb") as stream:
            stream.write(b"reserved")
            self.assertEqual(run(capture, *options, folder), 1)
        self.assertEqual(layout.read_bytes(), b"reserved")
        self.assertFalse((folder / "ready-dark.png").exists())
        # A process interrupted between publications can leave just the PNG.
        partial = folder / "interrupted"
        partial.mkdir()
        stale = partial / "ready-dark.png"
        stale.write_bytes(b"interrupted")
        self.assertEqual(run(capture, *options, partial), 1)
        self.assertEqual(stale.read_bytes(), b"interrupted")
        self.assertFalse((partial / "layout.json").exists())
        pairs = []
        for index in range(2):
            dest = folder / str(index)
            dest.mkdir()
            self.assertEqual(run(capture, *options, dest), 0)
            self.assertEqual(run(capture, *options, dest), 1)
            pairs.append(tuple((dest / name).read_bytes() for name in ("layout.json", "ready-dark.png")))
        self.assertEqual(pairs[0], pairs[1])
        self.assertEqual(json.loads(pairs[0][0])["ready"]["size"], [427, 573])
        self.assertEqual(saved.read_bytes(), b"untouched")

        # A timed-out capture must take both the program and its child with it.
        kernel = ct.WinDLL("kernel32", use_last_error=True)
        kernel.OpenProcess.restype = w.HANDLE
        fixture = """import os, pathlib, subprocess, sys, time
child = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(15)'])
pathlib.Path('pids').write_text(f'{os.getpid()} {child.pid}')
time.sleep(15)
"""
        with subprocess.Popen([sys.executable, ROOT / "tools/windows_capture.py", "2",
                               sys.executable, "-c", fixture], cwd=folder, stdin=subprocess.PIPE) as helper:
            try:
                self.assertEqual(helper.wait(timeout=10), 124)
            finally:
                helper.stdin.close()
        pids = (folder / "pids").read_text().split()
        self.assertEqual(len(pids), 2)
        for pid in pids:
            handle = kernel.OpenProcess(0x100000, False, int(pid))  # SYNCHRONIZE
            if not handle:
                self.assertEqual(ct.get_last_error(), 87)  # No such process
                continue
            try:
                self.assertEqual(kernel.WaitForSingleObject(w.HANDLE(handle), 1000), 0)
            finally:
                kernel.CloseHandle(w.HANDLE(handle))

    @unittest.skipUnless(os.name == "posix", "WSL native comparator")
    def test_header(self):
        import json
        import numpy as np
        from tools.check_native import capture, design, join

        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "window-capture.exe"
        layouts = json.loads(design.LAYOUT.read_text(encoding="utf8"))
        for state in ("ready", "playing", "medium", "hexagon-tiles", "lost", "cleared", "practice-hint"):
            with self.subTest(state=state), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                pair = []
                for theme in design.THEMES:
                    folder = root / theme
                    folder.mkdir()
                    pair.append(capture(exe, state, theme, folder))
                actual = join(*pair)
                reference = layouts[state]
                self.assertEqual(actual["size"], reference["size"])

                def header(directory, layout, theme):
                    # The full client width from the system title to the board.
                    with design.Image.open(directory / f"{state}-{theme}.png") as image:
                        frame = np.asarray(image.convert("RGB"))
                    self.assertEqual(list(frame.shape[1::-1]), layout["size"])
                    region = {**layout, "size": [layout["size"][0], 134]}
                    return design.part(frame, region, True, None, state, reference)

                for theme in design.THEMES:
                    want, expected = header(design.FRAMES, reference, theme)
                    got, drawn = header(root, actual, theme)
                    self.assertIsNone(design.compare_layout(expected, drawn))
                    self.assertIsNone(design.compare_frame(want, got, expected, (0, 0)))
                    # Compare each tabular slot so one missing digit cannot be
                    # hidden by its two neighbours in the aggregate ink score.
                    slots = []
                    for item in expected["items"]:
                        if item.get("text", "").isdigit():
                            x, y, width, height = item["box"]
                            step = width / len(item["text"])
                            for index, digit in enumerate(item["text"]):
                                slots.append({**item, "name": digit, "text": digit,
                                              "box": [x + index*step, y, step, height]})
                    self.assertEqual(len(slots), 6)
                    digits = {"items": slots}
                    self.assertLessEqual(design.undrawn(want, got, digits)[1], design.LIMITS["drawn"])
                    if state == "ready":
                        # Grey smoothing applies one coverage to all three channels.
                        # Interpolate the gradient between the edges of the clock.
                        bg = np.linspace(got[51:81, 367], got[51:81, 409], 43, axis=1)[:, 1:-1]
                        ink = 255 if theme == "dark" else 0
                        erased = got.copy()
                        erased[51:81, 382:395] = bg[:, 14:27]
                        self.assertGreater(design.undrawn(want, erased, digits)[1], design.LIMITS["drawn"])
                        alpha = (got[51:81, 368:409] - bg) / (ink - bg)
                        self.assertTrue(((alpha > .1) & (alpha < .8)).any())
                        self.assertLess(np.ptp(alpha, axis=2).max(), .01)

    @unittest.skipUnless(os.name == "posix", "WSL native comparator")
    def test_native_regions(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "window-capture.exe"
        for name, states in [("Difficulty", ["ready", "medium", "hexagon-tiles"]),
                             ("Pause (P)", ["ready", "playing"]),
                             ("Flag with a tap (F)", ["ready", "playing"]),
                             ("No guessing needed", ["ready", "playing", "medium", "hexagon-tiles",
                                                     "lost", "cleared", "paused"]),
                             ("Practice: hints and undo, not counted", ["practice-hint"])]:
            subprocess.run([sys.executable, ROOT / "tools/check_native.py", "--program", exe,
                            "--within", name, *states], check=True)


if __name__ == "__main__":
    sys.path.insert(0, str(ROOT / "tools"))
    from windows_capture import own_job, watch_parent
    own_job()
    threading.Thread(target=watch_parent, daemon=True).start()
    with tempfile.TemporaryDirectory() as directory:
        Window().exercise(Path(sys.argv[1]), Path(directory))
