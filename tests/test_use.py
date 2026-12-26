"""What the program takes when it is used and when it rests: the real one is within its limits, and one with a fault is not."""
import json
import os
import platform
import re
import subprocess
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import measure_use  # noqa: E402
from measure_input import sdk_tools  # noqa: E402
from measure_use import ACTS, CLOCK, FIRST_MS, KEPT, NEW, PARTS, PATCH, REST, RESTS, SERIES, WORK_MS, allowed, budget, check_step, crop, growing, grown, growth_failures, judged, series_lines, start_act  # noqa: E402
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
        faults, reason = judged(100, 100, 1, 10, [17000, 16500, 16000])
        self.assertEqual(faults, ["private memory 17000 KB, the limit is 16600"])
        self.assertIsNone(reason)
        faults, reason = judged(FIRST_MS + 1, 100, 11, 10, [17000, 16000])
        self.assertEqual(faults, ["private memory 17000 KB, the limit is 16600"])
        self.assertIn("waits 11 ms", str(reason))

    def test_growth(self):
        self.assertEqual(grown([9000, 100, 256], 256), 0)  # a store that was filled up
        self.assertEqual(grown([9000, 300, 400], 256), 400)
        self.assertEqual(grown([2, 2, -4, 2, 2, 2], 0), 2)  # a slow leak, measured on 2026-12-23: Windows let go of handles in between
        self.assertEqual(grown([0, 0], 0), 0)

    def test_memory_goes_up_and_down(self):
        """A heap that fills once stays within limits for two quiet series; two spikes with one dip between still fail."""
        quiet, limits = dict.fromkeys(KEPT, 0), allowed(100)
        self.assertEqual(growing([{**quiet, "memory_kb": kb} for kb in (508, -88, 1108)], limits), {"memory_kb": 508})
        self.assertEqual(growing([{**quiet, "memory_kb": kb} for kb in (0, 476)], limits), {"memory_kb": 476})
        self.assertEqual(growing([{**quiet, "memory_kb": kb} for kb in (508, -88, 0)], limits), {})
        self.assertEqual(growing([{**quiet, "memory_kb": 6400}]*8, limits), {"memory_kb": 6400})
        self.assertEqual(growing([{**quiet, "memory_kb": 100}]*2, limits), {"memory_kb": 100})
        self.assertEqual(growing([{**quiet, "handles": n} for n in (2, 2, -4, 2)], limits), {"handles": 2})

    def test_a_short_series_has_a_small_limit(self):
        """What a series of 900 may leave open is no more than what nine of 100 may."""
        self.assertEqual(allowed(SERIES), KEPT)
        self.assertEqual(allowed(100), {"memory_kb": 28, "handles": 0, "drawing objects": 0, "window objects": 0})

    def test_each_kept_resource_limit_fails_by_name(self):
        quiet = dict.fromkeys(KEPT, 0)
        for what, delta, limit in (
            ("memory_kb", 30, 28),
            ("handles", 1, 0),
            ("drawing objects", 1, 0),
            ("window objects", 1, 0),
        ):
            series = [{**quiet, what: delta}, {**quiet, what: delta}]
            self.assertEqual(
                growth_failures("flag", series, 100),
                [f"flag: {delta} {what} more with every 100 times, the limit is {limit}"],
            )

    def test_disjoint_quiet_windows_do_not_pass(self):
        quiet = dict.fromkeys(KEPT, 0)
        disjoint = [{**quiet, "memory_kb": m, "handles": h} for m, h in ((0, 5), (0, 0), (300, 0))]
        self.assertEqual(
            growth_failures("flag", disjoint, 900),
            [
                "flag: no 2 consecutive series within every limit together (peak 300 memory_kb in 900 times, limit 256)",
                "flag: no 2 consecutive series within every limit together (peak 5 handles in 900 times, limit 4)",
            ],
        )
        common = [{**quiet, "memory_kb": m, "handles": h} for m, h in ((0, 5), (0, 0), (0, 0))]
        self.assertEqual(growth_failures("flag", common, 900), [])
        self.assertEqual(
            growth_failures("flag", [{**quiet, "handles": 5}], 900),
            ["flag: peak 5 handles in 900 times, the limit is 4"],
        )

    def test_calibration_step_checks_patch(self):
        width, height = 100, 100
        def frame(pixels):
            data = bytearray(b"\x00\x00\x00\xff" * (width * height))
            for x, y, value in pixels:
                at = (y * width + x) * 4
                data[at:at + 4] = value
            return bytes(data)

        corner = (10, 10)
        base = frame([])
        changed_in = frame([(20, 20, b"\xff\x00\x00\xff")])
        changed_out = frame([(90, 90, b"\xff\x00\x00\xff")])
        base_p = crop(base, width, corner, PATCH)
        in_p = crop(changed_in, width, corner, PATCH)
        out_p = crop(changed_out, width, corner, PATCH)
        self.assertIn("half 1", check_step("menu", 0, 1, NEW, base_p, base_p, base_p))
        self.assertIsNone(check_step("menu", 0, 1, NEW, base_p, base_p, in_p))
        self.assertIn("half 2", check_step("menu", 0, 2, REST, base_p, in_p, in_p))
        self.assertIsNone(check_step("menu", 0, 2, REST, base_p, in_p, out_p))

    def test_series_lines_reports_all_deltas(self):
        series = [
            {"memory_kb": 120, "handles": -2, "drawing objects": 0, "window objects": 0},
            {"memory_kb": -40, "handles": 0, "drawing objects": 0, "window objects": 1},
        ]
        self.assertEqual(
            series_lines(series),
            [
                "  series 1: 120 memory_kb, -2 handles, 0 drawing objects, 0 window objects",
                "  series 2: -40 memory_kb, 0 handles, 0 drawing objects, 1 window objects",
            ],
        )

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

    def test_answers_names_missing_json(self):
        reply = types.SimpleNamespace(returncode=2, stdout="", stderr="NOT MEASURED: no desktop\n")
        with mock.patch.dict(os.environ, IMPOSSIBLE_BUILD=str(ROOT / "build")), \
                mock.patch.dict(globals(), sdk_tools=lambda _p: Path("/fake/sdk/tools")), \
                mock.patch.object(subprocess, "run", return_value=reply) as run, \
                mock.patch("sys.stderr"):
            with self.assertRaisesRegex(AssertionError, r"(?s)exited 2 without JSON.*NOT MEASURED: no desktop"):
                Use("test_the_window_answers").answers("slow")
        self.assertEqual(run.call_count, 1)

    def _fake_inside_modules(self):
        private_desktop = types.ModuleType("private_desktop")
        private_desktop.require_private_job = lambda: None
        program_limits = types.ModuleType("program_limits")
        program_limits.BUSY = 10

        class NotMeasured(Exception):
            pass

        class Program:
            def close(self):
                self.child.kill()
                self.child.wait(10)

        program_limits.NotMeasured = NotMeasured
        program_limits.Program = Program
        return {"private_desktop": private_desktop, "program_limits": program_limits}

    def test_inside_reports_not_measured_on_temp_dir_error(self):
        import io
        out = io.StringIO()
        with mock.patch.dict(sys.modules, self._fake_inside_modules()), \
                mock.patch.object(measure_use.ct, "WinDLL", create=True), \
                mock.patch.object(tempfile, "TemporaryDirectory", side_effect=OSError(28, "disk full")), \
                mock.patch("sys.stdout", out):
            code = measure_use.inside("fake.exe", 200, ["start"], 100, 8, [])
        self.assertEqual(code, 2)
        self.assertIn("NOT MEASURED: OSError: [Errno 28] disk full", out.getvalue())

    def test_game_setup_failure_cleans_up_temp_dir(self):
        import io
        created = []
        real_mkdtemp = tempfile.mkdtemp

        def track_mkdtemp(*args, **kwargs):
            path = real_mkdtemp(*args, **kwargs)
            created.append(Path(path))
            return path

        out = io.StringIO()
        with mock.patch.dict(sys.modules, self._fake_inside_modules()), \
                mock.patch.object(measure_use.ct, "WinDLL", create=True), \
                mock.patch.object(tempfile, "mkdtemp", side_effect=track_mkdtemp), \
                mock.patch.object(measure_use.shutil, "copy", side_effect=OSError(28, "disk full")), \
                mock.patch("sys.stdout", out):
            code = measure_use.inside("fake.exe", 200, ["start"], 100, 8, [])
        self.assertEqual(code, 2)
        self.assertIn("NOT MEASURED: OSError: [Errno 28] disk full", out.getvalue())
        use_dirs = [path for path in created if path.name.startswith("minesweeper-use-")]
        self.assertEqual(len(use_dirs), 1)
        for path in created:
            self.assertFalse(path.exists())

    def test_start_rejects_storage_not_measured(self):
        for said in (
            "NOT MEASURED: disk full\n",
            "start with a kept Hard game: first picture 120 ms, best of 3 (median 120), 150 ms of processor time; private memory 14000 KB\n"
            "NOT MEASURED: disk full\n",
        ):
            with mock.patch.object(Use, "use", return_value=(2, said)):
                with self.assertRaises(AssertionError):
                    Use("test_start").test_start()
        ok = (
            "start with a kept Hard game: first picture 120 ms, best of 3 (median 120), 150 ms of processor time; private memory 14000 KB\n"
            "NOT MEASURED: this display is at 100 percent, and the first picture has its limit at 150\n"
        )
        with mock.patch.object(Use, "use", return_value=(2, ok)):
            Use("test_start").test_start()

    def test_measured_does_not_retry_a_failure(self):
        with mock.patch.object(Use, "use", return_value=(1, "FAIL: flag: 10 handles more\nNOT MEASURED: disk full\n")) as run:
            code, said = Use("test_acts").measured("flag")
        self.assertEqual(run.call_count, 1)
        self.assertEqual(code, 1)
        self.assertIn("FAIL: flag", said)
        with mock.patch.object(Use, "use", side_effect=[(2, "NOT MEASURED: disk full\n"), (0, "ok\n")]) as run, \
                mock.patch("sys.stderr"):
            code, said = Use("test_acts").measured("flag")
        self.assertEqual(run.call_count, 2)
        self.assertEqual((code, said), (0, "ok\n"))

    def test_start_act_clears_keyboard_focus_for_pointer_acts(self):
        class FakeGame:
            def __init__(self):
                self.calls = []

            def key(self, code):
                self.calls.append(("key", code))

            def click(self, at):
                self.calls.append(("click", at))

            def settle(self, seconds):
                self.calls.append(("settle", seconds))

        for name in ("hover", "flag"):
            game = FakeGame()
            start_act(game, name)
            self.assertEqual(game.calls, [("key", 0x0D), ("click", (2, 2)), ("settle", 0.3)])
        for name in ("deal", "hint", "menu", "dialog", "pause", "theme"):
            game = FakeGame()
            start_act(game, name)
            self.assertEqual(game.calls, [("key", 0x0D), ("settle", 0.3)])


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
            if code != 2 or "FAIL:" in said or "NOT MEASURED: " not in said:
                break
            print(said[said.index("NOT MEASURED: "):].splitlines()[0], file=sys.stderr)
        return code, said

    def answers(self, fault=None):
        """The SDK's check, which every build runs, on hover, press and key."""
        done = subprocess.run([sys.executable, sdk_tools(self.program(fault)) / "program_limits.py", self.program(fault), "--only", "time", "--json",
                               "--", *([fault] if fault else [])], capture_output=True, text=True, timeout=900)
        said = done.stdout + done.stderr
        if "{" not in done.stdout or "}" not in done.stdout:
            self.fail(f"program_limits.py exited {done.returncode} without JSON:\n{said[-3000:]}")
        return done.returncode, json.loads(done.stdout[done.stdout.index("{"):done.stdout.rindex("}") + 1]), said

    def test_start(self):
        """The time is for a display at 150 percent and a computer with a processor to spare; without them it is not measured."""
        code, said = self.use("start")
        self.assertIn(code, (0, 2), said[-3000:])
        self.assertIn("start with a kept Hard game: ", said)
        self.assertNotIn("FAIL", said)
        if code == 2:
            reasons = [line for line in said.splitlines() if line.startswith("NOT MEASURED: ")]
            self.assertTrue(reasons, said[-3000:])
            for reason in reasons:
                self.assertRegex(
                    reason,
                    r"^NOT MEASURED: (this display is at \d+ percent, and the first picture has its limit at \d+|"
                    r"first picture \d+ ms, the limit is \d+, and a thread that is ready waits \d+ ms for a processor, more than \d+)$",
                )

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
            self.assertRegex(said, rf"{act}, \d+ times: .* more with 100 times after 100; ")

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
        code, said = self.few("flag", "user")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, r"FAIL: flag: \d+ window objects more")
        code, said = self.measured("flag", "filling", "--warm", "10", "--spans", "8", times="30")
        self.assertEqual(code, 0, said[-3000:])
        self.assertRegex(said, r"[3-8] series")

    def test_heavy_memory_and_clock_work_are_named(self):
        """Private memory above 16600 KB on a kept start, and clock processor time above 50 ms without extra pictures."""
        code, said = self.use("start", "bloated")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, r"FAIL: private memory \d+ KB, the limit is 16600")
        code, said = self.use("rest", "spin")
        self.assertEqual(code, 1, said[-3000:])
        self.assertRegex(said, rf"FAIL: {CLOCK}: [\d.]+ ms of processor time in 10 s, the limit is 50")
        self.assertNotIn("pictures in 10 s", said)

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
                code, said = self.use(act, fault, "--warm", "10", "--spans", "3", times="30")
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
