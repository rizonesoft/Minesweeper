"""What the program takes when it is used and when it rests: the real one is within its limits, and one with a fault is not."""
import json
import os
import platform
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools  # noqa: E402
from measure_use import ACTS, CLOCK, FIRST_MS, RESTS, WORK_MS, grown, judged  # noqa: E402
WINDOWS = os.name == "nt" or "microsoft" in platform.release().lower()


class Verdict(unittest.TestCase):
    """What the numbers mean, whatever computer they are from."""

    def test_a_start(self):
        fine = (FIRST_MS, WORK_MS, 50, 10)
        self.assertEqual(judged(*fine), ([], None))
        for first, work, wait, wrong, unmeasured in ((FIRST_MS + 1, 100, 10, ["first picture 301 ms"], None),
                                                     (FIRST_MS + 1, 100, 11, [], "waits 11 ms"),
                                                     (FIRST_MS + 1, WORK_MS + 1, 11, ["301 ms of processor time"], "waits 11 ms"),
                                                     (100, WORK_MS + 1, 1, ["301 ms of processor time"], None)):
            faults, reason = judged(first, work, wait, 10)
            self.assertEqual(len(faults), len(wrong), faults)
            for fault, words in zip(faults, wrong):
                self.assertIn(words, fault)
            self.assertIn(unmeasured or "None", str(reason))

    def test_growth(self):
        self.assertEqual(grown([9000, 100], 256), 0)  # a store that was filled up
        self.assertEqual(grown([9000, 300, 8000], 256), 300)
        self.assertEqual(grown([256], 256), 0)


@unittest.skipUnless(WINDOWS, "needs Windows, directly or through WSL")
class Use(unittest.TestCase):
    def program(self, fault=None):
        return Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / ("limits-fault.exe" if fault else "Minesweeper.exe")

    def use(self, only, fault=None, *options, times="200"):
        sdk = str(sdk_tools(self.program(fault)).parent)
        done = subprocess.run([sys.executable, ROOT / "tools/measure_use.py", "--program", self.program(fault), "--times", times, "--only", only, *options,
                               "--", *([fault] if fault else [])], capture_output=True, text=True, timeout=1500, env={**os.environ, "IMPOSSIBLE_SDK_DIR": sdk})
        return done.returncode, done.stdout + done.stderr

    def few(self, only, fault):
        return self.use(only, fault, "--warm", "10", "--spans", "4", times="30")

    def answers(self, fault=None):
        """The SDK's check, which every build runs, on hover, press and key."""
        done = subprocess.run([sys.executable, sdk_tools(self.program(fault)) / "program_limits.py", self.program(fault), "--only", "time", "--json",
                               "--", *([fault] if fault else [])], capture_output=True, text=True, timeout=900)
        return done.returncode, json.loads(done.stdout[done.stdout.index("{"):done.stdout.rindex("}") + 1]), done.stdout + done.stderr

    def test_start(self):
        """The time is for a display at 150 percent and a computer with a processor to spare; without them it is not measured."""
        code, said = self.use("start")
        self.assertIn(code, (0, 2), said[-3000:])
        self.assertIn("start with a kept Hard game: " if code == 0 else "NOT MEASURED: ", said)
        self.assertNotIn("FAIL", said)

    def test_acts(self):
        """200 times each. A run by hand takes 1,000."""
        code, said = self.use(",".join(ACTS))
        self.assertEqual(code, 0, said[-3000:])
        for act in ACTS:
            self.assertIn(f"{act}, 200 times: ", said)

    def test_rest(self):
        code, said = self.use("rest")
        self.assertEqual(code, 0, said[-3000:])
        for state in (*RESTS, CLOCK):
            self.assertIn(f"{state}, 10 s without input: ", said)

    def test_leaks_are_named(self):
        """A picture of a few squares that is never let go, in each act, a file that is never closed, and a store that fills up once."""
        code, said = self.few(",".join(ACTS), "memory")
        self.assertEqual(code, 1, said[-3000:])
        for act in ACTS:
            self.assertRegex(said, rf"FAIL: {act}: \d+ memory_kb more")
        code, said = self.few("flag", "handle")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, r"FAIL: flag: \d+ handles more")
        code, said = self.few("flag", "filling")
        self.assertEqual(code, 0, said[-3000:])
        self.assertRegex(said, r"[2-4] series")

    def test_a_timer_that_never_stops_is_named(self):
        code, said = self.use("rest", "restless")
        self.assertEqual(code, 1, said[-3000:])
        for state in RESTS:
            self.assertRegex(said, rf"FAIL: {state}: \d+ wake-ups")
        self.assertRegex(said, rf"FAIL: {CLOCK}: \d+ pictures")

    def test_an_input_without_an_answer_is_named(self):
        code, said = self.few(",".join(ACTS), "deaf")
        self.assertEqual(code, 1, said[-3000:])
        for act in ACTS:
            self.assertRegex(said, rf"FAIL: {act}: changed .* the act did not reach the game")
        code, said = self.use("rest", "deaf")
        self.assertEqual(code, 1, said[-3000:])
        for state in (*RESTS, CLOCK):
            self.assertIn(f"FAIL: {state}: the game was not in that state", said)
        code, numbers, said = self.answers("deaf")
        self.assertIn(0, [numbers[f"{kind}_answers"] for kind in ("hover", "press", "key")], said)

    def test_the_window_answers(self):
        """The SDK takes an input that nothing answers for one that the program does not know. This program knows all three."""
        code, numbers, said = self.answers()
        for kind in ("hover", "press", "key"):
            self.assertGreaterEqual(numbers[f"{kind}_answers"], 20, said)

    def test_a_slow_picture_is_named(self):
        code, numbers, said = self.answers("slow")
        self.assertEqual(code, 1, said[-3000:])
        self.assertGreater(numbers["hover_ms"], 60)

    def test_another_game_is_named(self):
        """A kept game that does not come back leaves a fresh one, which is lighter."""
        code, said = self.use("start", "lost")
        self.assertIn("FAIL: the window did not show the kept game", said)
        self.assertEqual(code, 1)

    def test_nothing_to_measure_is_no_pass(self):
        code, said = self.use("start", None, "--program", str(ROOT / "tests/no-such-program.exe"))
        self.assertEqual(code, 2, said[-3000:])
        self.assertIn("NOT MEASURED", said)


if __name__ == "__main__":
    unittest.main()
