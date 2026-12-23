"""What the program takes when it is used and when it rests: the real one is within its limits, and one with a fault is not."""
import os
import platform
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools  # noqa: E402
from measure_use import ACTS, CLOCK, RESTS  # noqa: E402


@unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
class Use(unittest.TestCase):
    def use(self, only, fault=None, *options, times="200"):
        program = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / ("limits-fault.exe" if fault else "Minesweeper.exe")
        done = subprocess.run([sys.executable, ROOT / "tools/measure_use.py", "--program", program, "--times", times, "--only", only, *options,
                               "--", *([fault] if fault else [])], capture_output=True, text=True, timeout=1500)
        return done.returncode, done.stdout + done.stderr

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
        """A picture of a few squares that is never let go, in each act, and a file that is never closed."""
        code, said = self.use(",".join(ACTS), "memory", "--warm", "10", "--spans", "2", times="30")
        self.assertEqual(code, 1, said[-3000:])
        for act in ACTS:
            self.assertRegex(said, rf"FAIL: {act}: \d+ memory_kb more")
        code, said = self.use("flag", "handle", "--warm", "10", "--spans", "2", times="30")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, r"FAIL: flag: \d+ handles more")

    def test_a_timer_that_never_stops_is_named(self):
        code, said = self.use("rest", "restless")
        self.assertEqual(code, 1, said[-3000:])
        for state in RESTS:
            self.assertRegex(said, rf"FAIL: {state}: \d+ wake-ups")
        self.assertRegex(said, rf"FAIL: {CLOCK}: \d+ pictures")

    def test_a_slow_picture_is_named(self):
        """The SDK's check, which every build runs, on a picture that takes 60 ms longer."""
        program = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "limits-fault.exe"
        done = subprocess.run([sys.executable, sdk_tools(program) / "program_limits.py", program, "--only", "time", "--", "slow"],
                              capture_output=True, text=True, timeout=900)
        self.assertEqual(done.returncode, 1, (done.stdout + done.stderr)[-3000:])
        self.assertRegex(done.stdout + done.stderr, r"hover")


if __name__ == "__main__":
    unittest.main()
