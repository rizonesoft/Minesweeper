"""The sounds of the game: what the script makes, the thread that plays them, and what Windows' mixer hears."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_sounds
import measure_input
from mixer import peaks

NO_DEVICE = "a hosted machine has no sound device"


def written(path):
    """The recording and its table, read from the C file."""
    import re
    text = path.read_text(encoding="ascii")
    table = [(name, int(first), int(count)) for name, first, count in re.findall(r"\[(\w+)\] = \{(\d+),(\d+)\}", text)]
    return [int(n) for n in text.split("sound_samples[] = {")[1].split("}")[0].replace("\n", "").replace(" ", "").strip(",").split(",")], table


def notes(sound):
    """The first and last sample of each note: a note is loud, and between two of them it is quiet."""
    step = make_sounds.samples(5)  # half a turn of the lowest pitch
    loud = [max(map(abs, sound[i:i + step])) > 200 for i in range(0, len(sound), step)]
    found = []
    for i, now in enumerate(loud):
        if now and (not i or not loud[i - 1]):
            found.append([i*step, i*step])
        if now:
            found[-1][1] = min((i + 1)*step, len(sound))
    return found


def pitch(part):
    """Turns a second, from where the wave goes up through zero."""
    up = [i for i in range(1, len(part)) if part[i - 1] < 0 <= part[i]]
    return (len(up) - 1)*make_sounds.RATE/(up[-1] - up[0])


class Made(unittest.TestCase):
    def test_file(self):
        self.assertEqual(make_sounds.main(["--check"]), 0)
        with tempfile.TemporaryDirectory() as folder, mock.patch("sys.stderr"):
            other = Path(folder, "sound_data.c")
            self.assertEqual(make_sounds.main(["--check", "--out", str(other)]), 1)
            self.assertEqual(make_sounds.main(["--out", str(other)]), 0)
            self.assertEqual(other.read_bytes(), make_sounds.TARGET.read_bytes().replace(b"\r\n", b"\n"))
            other.write_bytes(other.read_bytes().replace(b",0,", b",1,", 1))
            self.assertEqual(make_sounds.main(["--check", "--out", str(other)]), 1)
            self.assertEqual([p.name for p in Path(folder).iterdir()], ["sound_data.c"])

    def test_each_sound(self):
        """How long each is, of how many notes, and where its pitch goes."""
        data, table = written(make_sounds.TARGET)
        self.assertEqual([name for name, _, _ in table], ["OPEN_SOUND", "FLAG_SOUND", "WIN_SOUND", "LOSS_SOUND"])
        want = {"OPEN_SOUND": (60, 1), "FLAG_SOUND": (90, 2), "WIN_SOUND": (400, 3), "LOSS_SOUND": (350, 1)}
        end = 0
        for name, first, count in table:
            sound = data[first:first + count]
            self.assertFalse(any(data[end:first]), name)
            self.assertTrue(first == 0 or first - end >= make_sounds.samples(20), name)
            end = first + count
            self.assertEqual((count, len(notes(sound))), (make_sounds.samples(want[name][0]), want[name][1]), name)
            heights = [pitch(sound[a:b]) for a, b in notes(sound)]
            self.assertEqual(heights, sorted(heights), name)
            if name == "WIN_SOUND":
                self.assertGreater(heights[2], heights[0]*1.4)
            if name == "LOSS_SOUND":
                self.assertGreater(pitch(sound[:count//3]), pitch(sound[count//3:2*count//3])*1.2)
                self.assertLess(heights[0], 250)
        self.assertFalse(list(make_sounds.faults(data, table)))

    def test_faults(self):
        data, table = make_sounds.recording()
        name, first, count = table[0]

        def wrong(change, says):
            copy = list(data)
            change(copy)
            self.assertIn(says, " ".join(make_sounds.faults(copy, table)))
        wrong(lambda d: d.__setitem__(first + 300, make_sounds.PEAK + 1), f"{name} is louder")
        wrong(lambda d: d.__setitem__(first, 3), f"{name} does not begin and end at zero")
        wrong(lambda d: d.__setitem__(first + count - 1, -3), f"{name} does not begin and end at zero")
        wrong(lambda d: d.__setitem__(slice(first, first + count), [0]*count), f"{name} is hardly heard")
        self.assertIn(f"{name} is longer", " ".join(make_sounds.faults(data, [(name, 0, make_sounds.samples(400) + 1)])))
        with mock.patch.object(make_sounds, "SOUNDS", [("OPEN_SOUND", 401, 70, [(0, 60, 620, 480)])]), \
                tempfile.TemporaryDirectory() as folder, mock.patch("sys.stderr"):
            self.assertEqual(make_sounds.main(["--out", str(Path(folder, "x.c"))]), 1)
            self.assertFalse(list(Path(folder).iterdir()))


class Played(unittest.TestCase):
    def test_thread(self):
        program = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "sounds-tests.exe"
        for words in ([], ["stuck"]):
            with self.subTest(words):
                subprocess.run([program, *words], check=True, timeout=120)

    def test_real_program(self):
        """Windows' mixer, asked for the sound of one process: two copies run, and only the one with sounds on is heard."""
        program = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "Minesweeper.exe"
        sys.path.insert(0, str(measure_input.sdk_tools(program)))
        try:
            import private_desktop
        finally:
            sys.path.pop(0)

        def windows(path):
            return str(path) if os.name == "nt" else subprocess.check_output(["wslpath", "-w", path], text=True).strip()
        if os.name == "nt":
            python = [sys.executable]
        else:
            found = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
            python = [found] if found else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
        done = private_desktop.run([*python, "-B", windows(Path(__file__).resolve()), windows(program)], timeout=120,
                                   capture_output=True, text=True, force_private=True)
        if done.returncode == 77:
            if os.environ.get("GITHUB_ACTIONS") != "true":
                self.fail("this computer has no sound device")
            self.skipTest(NO_DEVICE)
        self.assertEqual(done.returncode, 0, done.stdout[-2000:] + done.stderr[-2000:])


def observe(program):
    """On Windows, on a desktop of its own. Two copies, with sounds and without."""
    import ctypes as ct
    from ctypes import wintypes as w
    import time
    if peaks() is None:
        return 77
    user = ct.WinDLL("user32")
    user.SendMessageW.argtypes = user.PostMessageW.argtypes = [w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t]
    copies = []
    try:
        for sounds in (1, 0):
            folder = Path(tempfile.mkdtemp(prefix="minesweeper-sound-"))
            (folder / "Minesweeper").mkdir()
            (folder / "Minesweeper/game.bin").write_bytes(measure_input.saved("easy", 0, sounds=sounds))
            app = subprocess.Popen([program], cwd=folder, env=dict(os.environ, LOCALAPPDATA=str(folder), USERPROFILE=str(folder)))
            copies.append((sounds, folder, app))
        handles = {}

        @ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        def visit(handle, _):
            owner = w.DWORD()
            user.GetWindowThreadProcessId(w.HWND(handle), ct.byref(owner))
            if user.IsWindowVisible(w.HWND(handle)):
                handles[owner.value] = handle
            return True
        ids = [app.pid for _, _, app in copies]
        for _ in range(200):
            user.EnumWindows(visit, 0)
            if all(i in handles for i in ids):
                break
            time.sleep(.05)
        assert all(i in handles for i in ids), "no window"
        time.sleep(.5)
        assert not set(ids) & set(peaks()), "a copy has a sound before its first move"
        loudest = dict.fromkeys(ids, 0)
        for _ in range(3):
            for i in ids:
                user.SendMessageW(handles[i], 0x100, ord("F"), 0)
                user.SendMessageW(handles[i], 0x101, ord("F"), 0)
            end = time.perf_counter() + .6
            while time.perf_counter() < end:
                now = peaks()
                for i in ids:
                    loudest[i] = max(loudest[i], now.get(i, 0))
        silent = set(peaks())
        for _, folder, app in copies:
            user.PostMessageW(handles[app.pid], 0x10, 0, 0)
        for sounds, folder, app in copies:
            assert app.wait(20) == 0, "it did not end well"
            assert (folder / "Minesweeper/game.bin").read_bytes()[16] == sounds, "the setting is not what was written"
        print("loudest", loudest)
        assert .02 < loudest[ids[0]] < .3, "the copy with sounds is not heard, or is too loud"
        assert not loudest[ids[1]] and ids[1] not in silent, "the copy without sounds is heard"
        return 0
    finally:
        for _, folder, app in copies:
            if app.poll() is None:
                app.kill()
                app.wait(10)
            shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(observe(sys.argv[1]) if len(sys.argv) == 2 else unittest.main())
