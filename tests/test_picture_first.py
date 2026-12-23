"""A move shows before it is saved, and it is saved before its message returns: on the real program, with a real lock."""
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import DPI, LEVELS, neighbours, places, saved, sdk_tools, spread  # noqa: E402

HELD = .3  # seconds that the save has to wait
KILLS = 50  # on each side of the save
MINE, OPEN, FLAG = 1, 2, 4  # the bits of a square in the file


@unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
class PictureFirst(unittest.TestCase):
    def test_picture_first(self):
        program = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "Minesweeper.exe"
        tools = sdk_tools(program)
        sys.path.insert(0, str(tools))
        import private_desktop

        def windows(path):
            return str(path) if os.name == "nt" else subprocess.check_output(["wslpath", "-w", str(path)], text=True).strip()
        if os.name == "nt":
            python = [sys.executable]
        else:
            found = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
            python = [found] if found else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
        done = private_desktop.run([*python, "-B", windows(Path(__file__).resolve()), windows(tools), windows(program)],
                                   capture_output=True, text=True, timeout=900, force_private=True)
        self.assertEqual(done.returncode, 0, done.stdout[-3000:] + done.stderr[-3000:])
        self.assertIn("all of it held", done.stdout)


def moves(shape):
    """What a player does, each with its game file, the square to press, the button, and a square that shows it."""
    _, width, height, count = LEVELS["easy"]
    mines, alone = spread(shape, width, height, count)
    plain = saved("easy", shape, mines)
    yield "a flag", plain, alone[40], "right", alone[40]
    yield "an opening", plain, alone[41], "left", alone[41]
    # An empty square looks open as soon as it is held down, so the one beside it has to show it.
    # Mines shut in the last square, so that the game goes on.
    last = width*height - 1
    wall = {last - 1, last - width, last - width - 1}
    yield "an opening of many", saved("easy", shape, {*range(1, count - 2), *wall}), 7*width + 4, "left", 7*width + 5
    # The number itself is open already.
    for i in alone:
        around = neighbours(shape, width, width*height, i)
        near = [n for n in around if n in mines]
        shown = [n for n in around if n in alone and n//width == i//width]  # the nearest, which come first
        if len(near) == 1 and shown and 2 < i//width < height - 1:
            break
    cells = bytearray(plain[:-4])
    cells[250 + i] |= OPEN
    cells[250 + near[0]] |= FLAG
    yield "a number with its flags", bytes(cells) + zlib.crc32(cells).to_bytes(4, "little"), i, "middle", shown[0]
    yield "a first opening with its deal", saved("easy", shape), 5*width + 4, "left", 5*width + 5


def inside(program):
    import ctypes as ct
    import private_desktop
    import program_limits
    private_desktop.require_private_job()
    kernel, user, gdi = ct.WinDLL("kernel32", use_last_error=True), ct.WinDLL("user32"), ct.WinDLL("gdi32")
    kernel.CreateFileW.restype = user.GetDC.restype = ct.c_void_p
    kernel.CreateFileW.argtypes = [ct.c_wchar_p, ct.c_uint32, ct.c_uint32, ct.c_void_p, ct.c_uint32, ct.c_uint32, ct.c_void_p]
    kernel.CloseHandle.argtypes = [ct.c_void_p]
    gdi.GetPixel.argtypes = [ct.c_void_p, ct.c_int, ct.c_int]
    gdi.GetPixel.restype = ct.c_uint32
    home = Path(tempfile.mkdtemp(prefix="minesweeper-first-"))
    target = home / "Minesweeper" / "game.bin"
    target.parent.mkdir()
    buttons = {"left": (0x201, 1), "right": (0x204, 2), "middle": (0x207, 16)}

    class Game(program_limits.Program):
        def __init__(self, data, shape):
            target.write_bytes(data)
            super().__init__([program], home)
            self.open()
            self.settle(.1)
            rect = self.w.RECT()
            self.user.GetClientRect(self.window, self.c.byref(rect))
            # Places are told for the scale of the timing; here every scale will do.
            scale = self.user.GetDpiForWindow(self.window)/DPI
            self.width, self.height = rect.right/scale, rect.bottom/scale
            self.at = {i: tuple(round(v*scale) for v in at) for i, at in places(self, "easy", shape).items()}
            self.screen = user.GetDC(self.window)
            if data[12]:  # one in play is paused, and Resume has the focus
                self.send(0x100, 13, 1)
                self.send(0x101, 13, 1)
            self.settle(.1)

        def press(self, i, button):
            """Held down. Gives what lets it go: sent, so it comes back when the program is done with it."""
            (down, keys), point = buttons[button], self.at[i][0] | self.at[i][1] << 16
            self.send(0x200, 0, point)
            self.send(down, keys, point)
            return lambda: user.SendMessageW(self.window, down + 1, 0, ct.c_ssize_t(point))

        def look(self, i):
            x, y = self.at[i]
            return [gdi.GetPixel(self.screen, x + dx, y + dy) for dx in range(-9, 10, 3) for dy in range(-9, 10, 3)]

    class Held:
        """The lock of the save, as another copy of the program holds it."""

        def __enter__(self):
            for _ in range(500):
                self.handle = kernel.CreateFileW(str(target) + ".lock", 0x40000000, 0, None, 4, 0x80, None)
                if self.handle != ct.c_void_p(-1).value:
                    return self
                time.sleep(.002)
            raise SystemExit("the lock of the save could not be taken")

        def __exit__(self, *_):
            kernel.CloseHandle(self.handle)

    def kept(what, i, button, shown):
        """Whether the file has the move."""
        data = target.read_bytes()
        if button == "right":
            return data[250 + i] & FLAG
        return data[250 + shown] & OPEN if "many" in what or "number" in what else data[250 + i] & OPEN and sum(c & MINE for c in data[250:350]) == 14

    def picture(name, data, shape, i, button, shown):
        game = Game(data, shape)
        try:
            before = target.read_bytes()
            release = game.press(i, button)
            game.settle(.1)
            pressed, ended, seen = game.look(shown), [], None
            with Held():
                began = time.perf_counter()
                thread = threading.Thread(target=lambda: ended.append(release()))
                thread.start()
                while time.perf_counter() - began < HELD:
                    if seen is None and game.look(shown) != pressed:
                        seen = time.perf_counter() - began
                    time.sleep(.002)
                if ended:
                    raise SystemExit(f"{name}: its message returned while its save was still held up")
                if target.read_bytes() != before:
                    raise SystemExit(f"{name}: it was saved against the lock")
            thread.join(10)
            if seen is None:
                raise SystemExit(f"{name}: not on the screen while its save was held up for {HELD} s")
            if not ended or not kept(name, i, button, shown):
                raise SystemExit(f"{name}: its message returned without its save")
            print(f"{name}: on the screen after {seen*1000:.0f} ms, its save held up for {HELD*1000:.0f}", flush=True)
        finally:
            game.close()

    def kill(name, data, shape, i, button, shown, held, wait):
        """Killed after the message has returned, the move is there. Killed before the save, the game is as it was."""
        game = Game(data, shape)
        try:
            before = target.read_bytes()
            release = game.press(i, button)
            if held:
                with Held():
                    thread = threading.Thread(target=release)
                    thread.start()
                    time.sleep(wait)
                    game.close()
                    thread.join(10)
            else:
                release()
                game.close()
        finally:
            if game.child.poll() is None:
                game.close()
        if held and target.read_bytes() != before:
            raise SystemExit(f"{name}: a kill before the save changed the game")
        if not held and not kept(name, i, button, shown):
            raise SystemExit(f"{name}: a kill after the message lost it")

    try:
        every = [(f"{what}, {'hexagons' if shape else 'squares'}", data, shape, *rest) for shape in (0, 1) for what, data, *rest in moves(shape)]
        for one in every:
            picture(*one)
        for held in (False, True):
            for n in range(KILLS):
                kill(*every[n % len(every)], held, .03 + n*.001)
            print(f"{KILLS} kills {'before the save' if held else 'after the message'}", flush=True)
        print("all of it held")
    finally:
        shutil.rmtree(home, ignore_errors=True)


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path.insert(0, sys.argv[1])
    inside(sys.argv[2])
