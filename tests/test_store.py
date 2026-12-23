"""Exercise the SDK's real file replacement and Windows process termination."""
from contextlib import ExitStack
import os
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools


class Storage(unittest.TestCase):
    def test_windows_files(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "file-tests.exe"
        self.windows(exe)

    def test_sdk_faults(self):
        # The SDK forbids the fault library in the app's shipping build tree.
        build = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve()
        cache = {line.split(":", 1)[0]: line.split("=", 1)[1]
                 for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines()
                 if line and not line.startswith(("#", "//")) and "=" in line}
        cmake = cache["CMAKE_COMMAND"]
        if os.name == "nt" and cmake.startswith("/"):
            self.skipTest("this build was made in WSL, and its tools run there")
        keys = ("CMAKE_MAKE_PROGRAM", "CMAKE_TOOLCHAIN_FILE", "IMPOSSIBLE_LLVM",
                "IMPOSSIBLE_LLVM_RUNTIMES", "IMPOSSIBLE_SDK_DIR")
        with tempfile.TemporaryDirectory() as out:
            subprocess.run([cmake, "-S", ROOT, "-B", out, "-G", "Ninja",
                            *(f"-D{k}={cache[k]}" for k in keys if k in cache),
                            "-DCMAKE_BUILD_TYPE=Release", "-DMINESWEEPER_FILE_TESTS=ON"], check=True)
            subprocess.run([cmake, "--build", out, "--target", "storage-faults"], check=True)
            self.windows(Path(out) / "storage-faults.exe")

    def windows(self, exe):
        tools = sdk_tools(exe)
        previous = sys.dont_write_bytecode
        sys.dont_write_bytecode = True
        sys.path.insert(0, str(tools))
        try:
            import windows_capture
        finally:
            sys.path.pop(0)
            sys.dont_write_bytecode = previous
        launcher = [sys.executable] if os.name == "nt" else windows_capture.find_windows_python()
        script = windows_capture.to_windows_path(Path(__file__).resolve())
        windows_capture.run_windows_capture(launcher[0], [*launcher[1:], "-B", script,
                                            windows_capture.to_windows_path(exe)], timeout=150)

    def exercise(self, exe, folder):
        path = folder / "Minesweeper/game.bin"
        shutil.copyfile(Path(exe).with_name("file-faults.exe"), folder / "file-faults.exe")
        exe = shutil.copyfile(exe, folder / "file-tests.exe")

        command = [exe, "isolated-profile"]

        def run(*args, expected=0):
            result = subprocess.run([*command, *args], cwd=folder, timeout=10)
            self.assertEqual(result.returncode, expected, args)
            return path.read_bytes() if path.exists() else None

        faults = exe.with_name("file-faults.exe")
        for program in (exe, faults):
            self.assertEqual(subprocess.run([program], cwd=folder, timeout=10).returncode, 24)
        self.assertFalse(path.parent.exists())
        subprocess.run([faults, "isolated-profile"], cwd=folder, check=True, timeout=10)
        run("load", expected=1)
        path.mkdir()
        for args, code in ((["load"], 6), ([], 5)):
            self.assertEqual(subprocess.run([*command, *args], cwd=folder, timeout=10).returncode, code)
            self.assertTrue(path.is_dir())
        path.rmdir()
        old = run()
        new = run("new")
        self.assertNotEqual(old, new)
        run("load")
        other = folder / "other"
        other.mkdir()
        subprocess.run([*command, "load"], cwd=other, timeout=10, check=True)
        self.assertFalse((other / "game.bin").exists())
        self.assertFalse((folder / "game.bin").exists())
        env = dict(os.environ, LOCALAPPDATA=str(other))
        subprocess.run(command, cwd=folder, env=env, timeout=10, check=True)
        self.assertEqual((other / "Minesweeper/game.bin").read_bytes(), old)
        self.assertEqual(path.read_bytes(), new)
        env.pop("LOCALAPPDATA")
        env["USERPROFILE"] = str(other)
        (other / "AppData/Local").mkdir(parents=True)
        subprocess.run(command, cwd=folder, env=env, timeout=10, check=True)
        self.assertEqual((other / "AppData/Local/Minesweeper/game.bin").read_bytes(), old)
        env.pop("USERPROFILE")
        self.assertEqual(subprocess.run(command, cwd=folder, env=env, timeout=10).returncode, 5)
        self.assertFalse((folder / "game.bin").exists())
        with path.with_suffix(".bin.lock").open("rb"):
            self.assertEqual(run("load", expected=9), new)
            self.assertEqual(run(expected=9), new)

        def pair(first, second, snapshots=None):
            with ExitStack() as stack:
                children = []
                try:
                    for mode in (first, second):
                        child = stack.enter_context(subprocess.Popen(
                            [*command, mode, "wait"], cwd=folder, stdin=subprocess.PIPE, stdout=subprocess.PIPE))
                        children.append(child)
                        self.assertEqual(child.stdout.readline().strip(), b"ready")
                    for index, child in enumerate(children):
                        child.stdin.close()
                        if snapshots:
                            self.assertEqual(child.wait(timeout=10), 0)
                            self.assertEqual(path.read_bytes(), snapshots[index])
                    return sorted(child.wait(timeout=10) for child in children)
                finally:
                    for child in children:
                        if child.poll() is None:
                            child.kill()

        pair("old", "new", (old, new))
        pair("new", "old", (new, old))
        # A game chosen from the menu, and the same with the other theme.
        chosen, other_theme = run("chosen"), run("chosen", "new")
        self.assertEqual((chosen[5:7], chosen[8:10], chosen[12]), (bytes([1, 1]), bytes([15, 13]), 0))
        self.assertEqual(len({old, new, chosen, other_theme}), 4)
        # Of two running copies that choose different games the file holds the last one whole.
        pair("chosen", "new", (chosen, new))
        pair("new", "chosen", (new, chosen))
        with path.with_suffix(".bin.lock").open("rb"):
            self.assertEqual(run("chosen", expected=9), chosen)
        for damage in (b"broken", b"more damage"):
            path.write_bytes(damage)
            self.assertEqual(run(expected=4), damage)
            run("load", expected=2)
            run("load", expected=1)
        self.assertEqual(path.with_suffix(".bin.damaged").read_bytes(), b"broken")
        self.assertEqual(path.with_suffix(".bin.damaged.1").read_bytes(), b"more damage")
        path.write_bytes(b"shared")
        self.assertEqual(pair("load", "load"), [1, 2])
        self.assertEqual(path.with_suffix(".bin.damaged.2").read_bytes(), b"shared")
        run("load", expected=1)
        path.write_bytes(b"race")
        result = pair("load", "new")
        self.assertIn(result, ([0, 2], [2, 4]))
        self.assertEqual(path.with_suffix(".bin.damaged.3").read_bytes(), b"race")
        self.assertEqual(path.exists(), 0 in result)
        if 0 in result:
            self.assertEqual(path.read_bytes(), new)
        path.write_bytes(b"retry")
        self.assertEqual(run("new", expected=4), b"retry")
        self.assertEqual(run("new", "retry", expected=25), new)
        self.assertEqual(path.with_suffix(".bin.damaged.4").read_bytes(), b"retry")
        self.assertEqual(run("new", "retry"), new)
        for future in (old[:4]+b"\x06"+old[5:], bytes(107137)):
            path.write_bytes(future)
            run("load", expected=3)
            self.assertEqual(run(expected=3), future)
            self.assertEqual(run("retry", expected=3), future)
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
            self.assertEqual(run("retry", expected=7), b"locked")
        run("load", expected=2)
        self.assertEqual(run(), old)
        rng = random.Random(42)
        observed = set()
        for i in range(200):
            if not i:
                path.unlink()
            mode, results = ("chosen", {chosen, other_theme}) if i % 2 else ("new", {old, new})
            with subprocess.Popen([*command, mode, "loop"], cwd=folder, stdout=subprocess.PIPE) as child:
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
            self.assertIn(saved, {old, *results} if i else {None, old, new})
            observed.add(saved)
            self.assertEqual(run(), old)
        self.assertTrue({old, new, chosen} <= observed)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        os.environ["LOCALAPPDATA"] = directory
        if Path(sys.argv[1]).name == "storage-faults.exe":
            Storage().assertEqual(subprocess.run([sys.argv[1]], cwd=directory, timeout=10).returncode, 24)
            folder = Path(directory) / "Minesweeper"
            folder.mkdir()
            (folder / "game.bin").write_bytes(b"failed recovery write")
            subprocess.run([sys.argv[1], "isolated-profile"], cwd=directory, check=True, timeout=15)
            Storage().assertEqual((folder / "game.bin.damaged").read_bytes(), b"failed recovery write")
            parts = list(folder.glob("game.bin.imtx-*.part"))
            Storage().assertEqual(len(parts), 2)  # one for each write that the program ends in
        else:
            Storage().exercise(sys.argv[1], Path(directory))
