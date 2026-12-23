"""What tools/measure_input.py takes for a move that shows."""
import ast
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from measure_input import NO_SCALE, Load, arrives, percentile, placements, sdk_tools, why_not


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


if __name__ == "__main__":
    unittest.main()
