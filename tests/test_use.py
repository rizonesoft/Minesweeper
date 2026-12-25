"""What the program takes when it is used and when it rests: the real one is within its limits, and one with a fault is not."""
import json
import os
import platform
import re
import subprocess
import sys
import types
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import measure_use  # noqa: E402
from measure_input import sdk_tools  # noqa: E402
from measure_use import ACTS, CLOCK, FIRST_MS, KEPT, PARTS, RESTS, SERIES, WORK_MS, allowed, budget, growing, grown, judged  # noqa: E402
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
        self.assertEqual(grown([9000, 100, 256], 256), 0)  # a store that was filled up
        self.assertEqual(grown([9000, 300, 400], 256), 400)
        self.assertEqual(grown([2, 2, -4, 2, 2, 2], 0), 2)  # a slow leak, measured on 2026-12-23: Windows let go of handles in between
        self.assertEqual(grown([0, 0], 0), 0)

    def test_memory_goes_up_and_down(self):
        """A menu, opened and closed 100 times a series, measured on 2026-12-23: the heap gives back what it took."""
        quiet, limits = dict.fromkeys(KEPT, 0), allowed(100)
        self.assertEqual(growing([{**quiet, "memory_kb": kb} for kb in (508, -88, 1108)], limits), {})
        self.assertEqual(growing([{**quiet, "memory_kb": 6400}]*8, limits), {"memory_kb": 6400})
        self.assertEqual(growing([{**quiet, "handles": n} for n in (2, 2, -4, 2)], limits), {"handles": 2})

    def test_a_short_series_has_a_small_limit(self):
        """What a series of 900 may leave open is no more than what nine of 100 may."""
        self.assertEqual(allowed(SERIES), KEPT)
        self.assertEqual(allowed(100), {"memory_kb": 256, "handles": 0, "drawing objects": 0, "window objects": 0})

    def test_timeout_grows_with_a_full_run(self):
        self.assertEqual(budget(["flag"], 200), 1500)
        self.assertGreaterEqual(budget(PARTS, 1000), 7200)

    def test_launcher_forces_private_desktop(self):
        seen = {}
        fake = types.ModuleType("private_desktop")

        def run(cmd, **kw):
            seen.update(kw)
            return types.SimpleNamespace(returncode=0)
        fake.run = run
        with mock.patch.object(measure_use, "sdk_tools", return_value=Path("/fake/sdk/tools")), \
                mock.patch.object(subprocess, "check_output", return_value="C:\\fake\\path"), \
                mock.patch.dict(sys.modules, {"private_desktop": fake}), \
                mock.patch.object(sys, "argv", ["measure_use.py", "--only", "flag", "--times", "200"]):
            self.assertEqual(measure_use.main(), 0)
        self.assertTrue(seen.get("force_private"))
        self.assertTrue(seen.get("normal_priority"))
        self.assertFalse(seen.get("capture_output"))
        self.assertEqual(seen.get("timeout"), budget(["flag"], 200))

    def test_answers_retries_not_measured(self):
        replies = [
            types.SimpleNamespace(returncode=2, stdout="", stderr="NOT MEASURED: busy\n"),
            types.SimpleNamespace(returncode=1, stdout='{"hover_ms": 65.0}\n', stderr=""),
        ]
        with mock.patch.dict(os.environ, IMPOSSIBLE_BUILD=str(ROOT / "build")), \
                mock.patch.dict(globals(), sdk_tools=lambda _p: Path("/fake/sdk/tools")), \
                mock.patch.object(subprocess, "run", side_effect=replies) as run, \
                mock.patch("sys.stderr"):
            code, numbers, said = Use("test_the_window_answers").answers("slow")
        self.assertEqual(run.call_count, 2)
        self.assertEqual(code, 1)
        self.assertEqual(numbers["hover_ms"], 65.0)
        self.assertIn("hover_ms", said)

    def test_answers_names_missing_json(self):
        reply = types.SimpleNamespace(returncode=2, stdout="", stderr="NOT MEASURED: no desktop\n")
        with mock.patch.dict(os.environ, IMPOSSIBLE_BUILD=str(ROOT / "build")), \
                mock.patch.dict(globals(), sdk_tools=lambda _p: Path("/fake/sdk/tools")), \
                mock.patch.object(subprocess, "run", return_value=reply) as run, \
                mock.patch("sys.stderr"):
            with self.assertRaisesRegex(AssertionError, r"(?s)exited 2 without JSON.*NOT MEASURED: no desktop"):
                Use("test_the_window_answers").answers("slow")
        self.assertEqual(run.call_count, 3)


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
        """A program with a fault, a few times."""
        return self.measured(only, fault, "--warm", "10", "--spans", "3", times="30")

    def measured(self, *given, **named):
        """A save waits for a disk that other programs keep busy, 5 s and more on 2026-12-23. Nothing is measured then, and it is
        measured again, up to three times and never in silence: a program that hangs does so again."""
        for _ in range(3):
            code, said = self.use(*given, **named)
            if "NOT MEASURED: " not in said:
                break
            print(said[said.index("NOT MEASURED: "):].splitlines()[0], file=sys.stderr)
        return code, said

    def answers(self, fault=None):
        """The SDK's check, which every build runs, on hover, press and key."""
        for _ in range(3):
            done = subprocess.run([sys.executable, sdk_tools(self.program(fault)) / "program_limits.py", self.program(fault), "--only", "time", "--json",
                                   "--", *([fault] if fault else [])], capture_output=True, text=True, timeout=900)
            said = done.stdout + done.stderr
            if done.returncode != 2 and "NOT MEASURED: " not in done.stderr:
                break
            if "NOT MEASURED: " in done.stderr:
                print(done.stderr[done.stderr.index("NOT MEASURED: "):].splitlines()[0], file=sys.stderr)
            else:
                print(f"NOT MEASURED: program_limits.py exited {done.returncode}", file=sys.stderr)
        if "{" not in done.stdout or "}" not in done.stdout:
            self.fail(f"program_limits.py exited {done.returncode} without JSON:\n{said[-3000:]}")
        return done.returncode, json.loads(done.stdout[done.stdout.index("{"):done.stdout.rindex("}") + 1]), said

    def test_start(self):
        """The time is for a display at 150 percent and a computer with a processor to spare; without them it is not measured."""
        code, said = self.use("start")
        self.assertIn(code, (0, 2), said[-3000:])
        self.assertIn("start with a kept Hard game: " if code == 0 else "NOT MEASURED: ", said)
        self.assertNotIn("FAIL", said)

    def test_acts(self):
        """200 times each. A run by hand takes 1,000."""
        self.done("hover", "flag", "menu", "dialog", "pause")

    def test_long_acts(self):
        """Those that take a third of a second and more each time."""
        self.done("deal", "hint", "theme")
        with open(__file__, encoding="utf-8") as file:
            named = re.findall(r'self\.done\(("\w+"(?:, "\w+")*)\)', file.read())
        self.assertEqual(sorted(re.findall(r"\w+", " ".join(named))), sorted(ACTS))

    def done(self, *acts):
        code, said = self.measured(",".join(acts))
        self.assertEqual(code, 0, said[-3000:])
        for act in acts:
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
        self.assertRegex(said, r"[23] series")

    def test_a_slow_leak_is_named(self):
        """A file in every 50 flags: two in a series of 100, and more than four in one of 900."""
        code, said = self.use("flag", "creeping")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, r"FAIL: flag: [12] handles more with every 100 times, the limit is 0")

    def test_a_timer_that_never_stops_is_named(self):
        code, said = self.use("rest", "restless")
        self.assertEqual(code, 1, said[-3000:])
        for state in RESTS:
            self.assertRegex(said, rf"FAIL: {state}: \d+ wake-ups")
        self.assertRegex(said, rf"FAIL: {CLOCK}: \d+ pictures")

    def test_an_act_that_does_not_happen_is_named(self):
        """None at all, none after a while though the window draws again, and one input in eleven."""
        for fault in ("deaf", "stuck", "forgetful"):
            code, said = self.few(",".join(ACTS), fault)
            self.assertEqual(code, 1, said[-3000:])
            for act in ACTS:
                self.assertRegex(said, rf"FAIL: {act}: (changed|at time \d+ its half)", fault)
        code, said = self.use("rest", "deaf")
        self.assertEqual(code, 1, said[-3000:])
        for state in (*RESTS, CLOCK):
            self.assertIn(f"FAIL: {state}: the game was not in that state", said)

    def test_a_game_that_cannot_be_saved_is_not_measured(self):
        """A full disk, a file that Windows does not replace and one that another program holds, each in the middle of an act."""
        for fault in ("full", "refused", "held"):
            for act in ("flag", "deal", "theme"):
                code, said = self.few(act, fault)
                self.assertEqual(code, 2, f"{fault}, {act}: {said[-3000:]}")
                self.assertIn("NOT MEASURED: ", said)
                self.assertNotIn("series", said)

    def test_the_window_answers(self):
        """The SDK takes an input that nothing answers for one that the program does not know. This program knows all three."""
        for fault, answered in ((None, True), ("deaf", False)):
            _, numbers, said = self.answers(fault)
            for kind in ("hover", "press", "key"):
                self.assertEqual(numbers[f"{kind}_answers"] > 0, answered, said)

    def test_a_slow_picture_is_named(self):
        code, numbers, said = self.answers("slow")
        self.assertEqual(code, 1, said[-3000:])
        self.assertGreater(numbers["hover_ms"], 60)

    def test_another_game_is_named(self):
        """A kept game that does not come back leaves a fresh one, which is lighter. So does one from another profile."""
        for fault in ("lost", "elsewhere"):
            code, said = self.use("start", fault)
            self.assertIn("FAIL: the window did not show the kept game", said)
            self.assertEqual(code, 1)

    def test_nothing_to_measure_is_no_pass(self):
        code, said = self.use("start", None, "--program", str(ROOT / "tests/no-such-program.exe"))
        self.assertEqual(code, 2, said[-3000:])
        self.assertIn("NOT MEASURED", said)


if __name__ == "__main__":
    unittest.main()
