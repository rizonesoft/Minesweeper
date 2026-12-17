"""Exercise the SDK's real file replacement and Windows process termination."""
import os
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Storage(unittest.TestCase):
    def test_windows_files(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "file-tests.exe"
        if os.name == "nt":
            command = [sys.executable, __file__, str(exe)]
        else:
            def windows(path):
                return subprocess.check_output(["wslpath", "-w", path], text=True).strip()
            python = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
            launcher = [python] if python else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
            command = [*launcher, windows(Path(__file__).resolve()), windows(exe)]
        with subprocess.Popen(command, stdin=subprocess.PIPE) as child:
            try:
                self.assertEqual(child.wait(timeout=150), 0)
            finally:
                child.stdin.close()

    def exercise(self, exe, folder):
        path = folder / "game.bin"
        shutil.copyfile(Path(exe).with_name("file-faults.exe"), folder / "file-faults.exe")
        exe = shutil.copyfile(exe, folder / "file-tests.exe")

        def run(*args, expected=0):
            result = subprocess.run([exe, *args], cwd=folder, timeout=10)
            self.assertEqual(result.returncode, expected, args)
            return path.read_bytes() if path.exists() else None

        faults = exe.with_name("file-faults.exe")
        subprocess.run([faults], cwd=folder, check=True, timeout=10)
        run("load", expected=1)
        old = run()
        new = run("new")
        self.assertNotEqual(old, new)
        run("load")
        for damage in (b"broken", b"more damage"):
            path.write_bytes(damage)
            self.assertEqual(run(expected=4), damage)
            run("load", expected=2)
            run("load", expected=1)
        self.assertEqual(path.with_suffix(".bin.damaged").read_bytes(), b"broken")
        self.assertEqual(path.with_suffix(".bin.damaged.1").read_bytes(), b"more damage")
        for future in (old[:4]+b"\x06"+old[5:], bytes(107137)):
            path.write_bytes(future)
            run("load", expected=3)
            self.assertEqual(run(expected=3), future)
        path.write_bytes(old)
        path.chmod(0o444)
        try:
            self.assertEqual(run("new", expected=5), old)
        finally:
            path.chmod(0o666)
        self.assertEqual(run("new"), new)
        # A reader without delete sharing blocks replacement and quarantine.
        with path.open("rb"):
            self.assertEqual(run(expected=5), new)
        path.write_bytes(b"locked")
        with path.open("rb"):
            self.assertEqual(run("load", expected=7), b"locked")
        run("load", expected=2)
        self.assertEqual(run(), old)
        rng = random.Random(42)
        observed = set()
        for i in range(200):
            if not i:
                path.unlink()
            with subprocess.Popen([exe, "new", "loop"], cwd=folder, stdout=subprocess.PIPE) as child:
                try:
                    self.assertEqual(child.stdout.readline().strip(), b"ready")
                    # Anchor some kills on each side of a known commit even on slow disks.
                    for _ in range(i % 3):
                        self.assertEqual(child.stdout.readline().strip(), b"saved")
                    if i % 5:
                        time.sleep(rng.random() * 0.009)
                    self.assertIsNone(child.poll())
                finally:
                    child.kill()
                    child.wait(timeout=5)
            saved = path.read_bytes() if path.exists() else None
            self.assertIn(saved, (old, new) if i else (None, old, new))
            observed.add(saved)
            self.assertEqual(run(), old)
        self.assertTrue({old, new} <= observed)


if __name__ == "__main__":
    sys.path.insert(0, str(ROOT / "tools"))
    from windows_capture import own_job, watch_parent
    own_job()
    threading.Thread(target=watch_parent, daemon=True).start()
    with tempfile.TemporaryDirectory() as directory:
        Storage().exercise(sys.argv[1], Path(directory))
