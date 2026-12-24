"""What tools/measure_input.py takes for a move that shows."""
import ast
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from measure_input import NO_SCALE, Load, after_deal, again, arrives, colours, looks_of, percentile, picture_at, placements, sdk_tools, why_not


def tile(ground, ink):
    """A square whose middle third has another colour."""
    return bytes([ground]*100 + [ink]*100 + [ground]*100)


def between(a, b, part):
    return bytes(round(x + (y - x)*part) for x, y in zip(a, b))


class Alone(unittest.TestCase):
    def test_no_test_needs_the_sdk_named(self):
        """docs/building.md runs a test with IMPOSSIBLE_BUILD alone: the SDK is the one that built the program."""
        for path in sorted(Path(__file__).parent.glob("test_*.py")):
            for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
                if isinstance(node, ast.Subscript) and ast.unparse(node) == "os.environ['IMPOSSIBLE_SDK_DIR']":
                    self.fail(f"{path.name}:{node.lineno} stops where only IMPOSSIBLE_BUILD is set: ask measure_input.sdk_tools")


class Arrives(unittest.TestCase):
    looks = [tile(90, 90), tile(100, 100), tile(70, 70)]  # at rest, below the pointer, pressed
    final = tile(30, 200)

    def test_steps(self):
        for part in (.1, .5, 1):
            self.assertTrue(arrives(between(self.looks[2], self.final, part), self.looks, self.final), part)

    def test_let_go(self):
        for look in self.looks:
            self.assertFalse(arrives(look, self.looks, self.final))

    def test_something_else(self):
        self.assertFalse(arrives(tile(200, 30), self.looks, self.final))
        self.assertFalse(arrives(tile(85, 85), self.looks, self.final))

    def test_never(self):
        self.assertFalse(arrives(self.looks[1], self.looks, self.looks[1]))


def square(face, ring=None, width=1, mark=None, side=63, tile=54):
    """A picture as the tool reads one: a square with a ring of its own, the ground around it and a mark in its middle."""
    first, last = (side - tile)//2, (side - tile)//2 + tile
    pixels = []
    for y in range(side):
        for x in range(side):
            inside = first <= x < last and first <= y < last
            edge = inside and min(x - first, y - first, last - 1 - x, last - 1 - y) < width
            middle = abs(x - side//2) < 9 and abs(y - side//2) < 9
            pixels.append((217, 226, 236) if not inside else ring if ring and edge else mark if mark and middle else face(y - first))
    return bytes(p[2] for p in pixels) + bytes(p[1] for p in pixels) + bytes(p[0] for p in pixels)


def hexagon(face, ring=None, width=1, mark=None, side=63):
    """The same of a hexagon that stands on its point, 54 wide and 62 high, between its neighbours."""
    pixels = []
    for y in range(side):
        for x in range(side):
            a, b = abs(x - side//2), abs(y - side//2)
            deep = min(27 - a, (31.2 - b)*.866 - a/2)  # how far inside of the nearest edge
            middle = a < 9 and b < 9
            pixels.append(Looks.covered(y//2) if deep < -2 else (217, 226, 236) if deep < 0 else ring if ring and deep < width else
                          mark if mark and middle else face(y*54//side))
    return bytes(p[2] for p in pixels) + bytes(p[1] for p in pixels) + bytes(p[0] for p in pixels)


class Looks(unittest.TestCase):
    """The colours stand here a second time on purpose: they are those that a player is promised."""
    CYAN, INK, OPEN, MARK, DIGIT = (0, 106, 134), (27, 27, 27), (251, 253, 255), (168, 63, 0), (0, 98, 163)

    @staticmethod
    def covered(y):
        return tuple(a + (b - a)*y//54 for a, b in zip((195, 213, 230), (173, 195, 216)))

    def lighter(self, y):
        return tuple(min(255, c*112//100) for c in self.covered(y))

    def pictures(self, square):
        def plain(y):
            return self.OPEN

        def half(picture):  # the ring is there above alone
            below = square(self.lighter)
            return b"".join(picture[at:at + 32*63] + below[at + 32*63:at + 63*63] for at in range(0, 3*63*63, 63*63))
        return {
            "a cyan ring on a face as at rest": square(self.covered, self.CYAN), "cyan in the middle": square(self.covered, mark=self.CYAN),
            "cyan in the middle of a lighter one": square(self.lighter, mark=self.CYAN), "half a ring": half(square(self.lighter, self.CYAN, 3)),
            "rest": square(self.covered), "hover": square(self.lighter, self.CYAN), "press": square(plain),
            "key": square(self.covered, self.INK, 3), "key on an open one": square(plain, self.INK, 3),
            "flag": square(self.covered, mark=self.MARK), "flag below the pointer": square(self.lighter, self.CYAN, mark=self.MARK),
            "opening": square(plain, mark=self.DIGIT), "a lighter one without its ring": square(self.lighter),
            "a ring around a pressed one": square(plain, self.CYAN),
        }

    def test_each_look_and_no_other(self):
        right = {"hover": {"hover"}, "press": {"press"}, "key": {"key", "key on an open one"},
                 "flag": {"flag", "flag below the pointer"},
                 "opening": {"press", "opening", "key on an open one", "a ring around a pressed one"}}
        looks = looks_of(colours())
        self.assertEqual(set(looks), set(right))
        for shape in (square, hexagon):
            pictures = self.pictures(shape)
            for name, look in looks.items():
                self.assertEqual({shown for shown, picture in pictures.items() if look(picture)}, right[name], (shape.__name__, name))

    def test_the_colours_are_those_of_the_design(self):
        found = colours()
        self.assertEqual((found["cyan"], found["open"]), (self.CYAN, self.OPEN))
        self.assertEqual(colours("| `cyan` | Accent | `#6be4fb` | `#006a86` |\n| `line` | Hair | `#ffffff17` | `#0b254017` |"),
                         {"cyan": self.CYAN})


class Deal(unittest.TestCase):
    def test_the_clock_of_the_game_says_when_it_ended(self):
        """Released at 10 s, dealt 40.7 ms later, handled after 48, and P asked for at 11 s and answered 12 ms later."""
        first, last = after_deal(10, 10.048, 11, 11.012, 959)
        self.assertLessEqual(first, 40.7)
        self.assertGreaterEqual(last, 40.7)
        self.assertLess(last - first, 14.1)

    def test_a_deal_at_once(self):
        self.assertEqual(after_deal(10, 10.003, 11, 11.0005, 1001)[0], 0)

    def test_a_slow_answer_to_p_is_no_slow_deal(self):
        """Released at 10 s and handled after 3 ms: the 120 ms that P took are not the deal's."""
        first, last = after_deal(10, 10.003, 11, 11.120, 999)
        self.assertEqual(first, 0)
        self.assertAlmostEqual(last, 3)

    def test_an_end_outside_of_the_release_is_a_failure(self):
        for ran in (0, 500, 940, 1100):
            with self.assertRaisesRegex(ValueError, "the deal ended"):
                after_deal(10, 10.048, 11, 11.001, ran)


class Placements(unittest.TestCase):
    def test_each_is_a_flag_that_is_placed(self):
        """Easy has 83 squares for it, or 66 hexagons, and the times are 100."""
        for count in (66, 83, 84, 300):
            flags, taken = set(), 0
            for square, flagged in placements(list(range(count)), 100):
                self.assertEqual(square in flags, flagged)
                if flagged:
                    flags.remove(square)
                    taken += 1
                flags.add(square)
            self.assertEqual(taken > 0, count < 100)


class Missing(unittest.TestCase):
    class One:
        def __init__(self, ended):
            self.ended = ended

        def kill(self):
            self.ended.append(self)

        def wait(self, seconds):
            return 0

    def test_the_load_is_there_for_as_long_as_the_times_are_taken(self):
        """Other programs take six cores, end their work and begin again. The number of loads follows them."""
        ended = []
        load = Load(4, lambda: self.One(ended))
        running = []
        for others in (6, 6, 0, 0, 0, 0, 3, 3, 3, 3, 9, 9, 9, 9, 9, 9):
            load.second(others + len(load.running))
            running.append(len(load.running))
        self.assertEqual(running, [0, 0, 5, 5, 5, 5, 4, 3, 3, 3, 2, 1, 0, 0, 0, 0])
        self.assertEqual([n for n, busy in enumerate(load.seconds) if busy < 4], [2])  # the one second in which the work ended
        self.assertEqual(len(ended), 5)

    def test_a_load_that_goes_is_a_failure(self):
        for seconds, fine in (([4.0]*100, True), ([8]*199 + [3.9], False), ([0] + [8]*199, False), ([11]*40 + [3.9]*60, False), ([], False)):
            load = Load(4, lambda: self.One([]))
            for busy in seconds:
                load.second(busy)
            self.assertEqual(load.told()[1] is None, fine, seconds[-1:])
            load.stop()
            self.assertEqual(load.running, [])

    def test_one_slow_time_of_twenty(self):
        self.assertEqual(percentile([1]*19 + [90], .95), 1)
        self.assertEqual(percentile([1]*18 + [80, 90], .95), 80)

    def test_too_few(self):
        for count in (1, 5, 15, 19):
            with self.assertRaises(ValueError):
                percentile([1]*count, .95)
        self.assertEqual(percentile([1, 2, 3], .5), 2)


class Excused(unittest.TestCase):
    def test_only_a_hosted_display_at_another_scale(self):
        self.assertEqual(why_not(True, lambda: 100), NO_SCALE)
        self.assertIsNone(why_not(True, lambda: 150))
        for percent in (100, 150, None):
            self.assertIsNone(why_not(False, lambda: percent))

    def test_a_scale_that_cannot_be_read_is_no_excuse(self):
        def broken():
            raise OSError("no display")
        self.assertRaises(OSError, why_not, True, broken)
        for wrong in (None, 0, -1, "150"):
            self.assertRaises(ValueError, why_not, True, lambda: wrong)


class Sdk(unittest.TestCase):
    def test_it_is_found_beside_the_program(self):
        with tempfile.TemporaryDirectory() as folder:
            sdk, build = Path(folder, "sdk"), Path(folder, "build")
            (sdk / "tools").mkdir(parents=True)
            build.mkdir()
            program = build / "Minesweeper.exe"
            for environment in ({}, {"IMPOSSIBLE_SDK_DIR": str(sdk)}):
                self.assertRaisesRegex(SystemExit, "build the program first", sdk_tools, program, environment)
            (sdk / "tools/private_desktop.py").touch()
            self.assertEqual(sdk_tools(program, {"IMPOSSIBLE_SDK_DIR": str(sdk)}), sdk / "tools")
            (build / "CMakeCache.txt").write_text(f"X:STRING=1\nIMPOSSIBLE_SDK_DIR:UNINITIALIZED={sdk}\n", encoding="utf-8")
            self.assertEqual(sdk_tools(program, {}), sdk / "tools")


class Again(unittest.TestCase):
    def test_a_read_that_fails_is_done_again_with_new_handles(self):
        for answers, renewed in (([b""], 0), ([None, b"x"], 1), ([None, None, b"x"], 2)):
            seen, left = [], list(answers)
            self.assertEqual(again(lambda: left.pop(0), lambda: seen.append(1)), answers[-1])
            self.assertEqual(len(seen), renewed)

    def test_a_picture_after_a_failed_read_is_as_late_as_the_read(self):
        """Painted at 1 and read at 5: a paint of between can be what was read."""
        for answers, when in (([b"x"], 1), ([None, b"x"], 5)):
            left = list(answers)
            self.assertEqual(picture_at(1, lambda: left.pop(0), lambda: None, lambda: 5), (b"x", when))

    def test_one_that_never_comes_ends_the_run(self):
        with self.assertRaisesRegex(SystemExit, "cannot be read"):
            again(lambda: None, lambda: None)


# A window of another thread that nobody sees. It says of each key whether Shift is down for it.
KEYS = """
import ctypes as ct, sys, threading
from ctypes import wintypes as w
sys.path.insert(0, sys.argv[1])
from measure_input import press_key
user, kernel = ct.WinDLL("user32"), ct.WinDLL("kernel32")
user.CreateWindowExW.restype = kernel.GetModuleHandleW.restype = w.HANDLE
user.DefWindowProcW.argtypes, user.DefWindowProcW.restype = [w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t], ct.c_ssize_t
user.GetKeyState.restype = ct.c_short
Answer = ct.WINFUNCTYPE(ct.c_ssize_t, w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t)

class Class(ct.Structure):
    _fields_ = [("style", w.UINT), ("answer", Answer), ("more", ct.c_int*2), ("program", w.HANDLE), ("looks", w.HANDLE*3),
                ("menu", w.LPCWSTR), ("name", w.LPCWSTR)]

seen, there, made = [], threading.Event(), []

@Answer
def answer(window, message, wide, long):
    if message == 0x100:
        seen.append((wide, user.GetKeyState(0x10) < 0))
        return 0
    return user.DefWindowProcW(window, message, wide, long)

def other():
    kind = Class(answer=answer, program=kernel.GetModuleHandleW(None), name="keys")
    user.RegisterClassW(ct.byref(kind))
    made.append(w.HWND(user.CreateWindowExW(0, "keys", None, 0, 0, 0, 0, 0, w.HWND(-3), None, w.HANDLE(kind.program), None)))
    there.set()
    message = w.MSG()
    while user.GetMessageW(ct.byref(message), None, 0, 0) > 0:
        user.DispatchMessageW(ct.byref(message))

threading.Thread(target=other, daemon=True).start()
there.wait(20)
for held in ((), (0x10,), (), (0x10,), (0x10,), ()):
    press_key(made[0], 0x50, held)
print(seen == [(0x50, down) for down in (False, True, False, True, True, False)], seen)
"""


class Keyboard(unittest.TestCase):
    def test_a_key_arrives_with_the_keys_that_are_said_to_be_down(self):
        """With the keyboard given back before the key is sent, the window has the one of the person at the machine."""
        python = [sys.executable] if os.name == "nt" else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
        if not Path(python[0]).is_file():
            self.skipTest("only Windows has this keyboard")
        tools = str(Path(__file__).resolve().parents[1] / "tools")
        if os.name != "nt":
            tools = subprocess.check_output(["wslpath", "-w", tools], text=True).strip()
        done = subprocess.run([*python, "-B", "-c", KEYS, tools], capture_output=True, text=True, timeout=60, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.assertEqual(done.stdout[:4], "True", done.stdout + done.stderr)


if __name__ == "__main__":
    unittest.main()
