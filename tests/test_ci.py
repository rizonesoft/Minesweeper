"""Holds what GitHub builds and tests to its rules: tools/ci_tests.py and .github/workflows/build.yml."""
import contextlib
import copy
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import ci_tests

try:
    import yaml
except ImportError:
    raise ImportError("tests/test_ci.py needs PyYAML: python -m pip install -r tools/ci-requirements.txt") from None

A, B = "a"*40, "b"*40
# What has to run on Linux as well, said here a second time so that it cannot be dropped from the script unseen.
BOTH = {"test_guide", "test_ci", "test_drift", "test_check_design", "test_check_native", "test_measure_input", "test_sdk_ready"}
VALUES = {"runner.os", "steps.sdk.outputs.commit", "matrix.part", "toJSON(needs)"}
STORE = {"windows": r"~\AppData\Local\ImpossibleSDK", "ubuntu": "~/.cache/impossible-sdk"}


def git(folder, *arguments):
    return subprocess.run(["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@example.invalid",
                           "-c", "commit.gpgsign=false", "-c", "core.hooksPath=", *arguments],
                          check=True, capture_output=True, text=True, encoding="utf-8").stdout.strip()


def repository(folder, files):
    folder.mkdir(parents=True)
    git(folder, "init", "--quiet", "--initial-branch=main")
    git(folder, "config", "core.autocrlf", "false")
    return commit(folder, files)


def commit(folder, files):
    for name, text in files.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_text(text, encoding="utf-8", newline="\n")
    git(folder, "add", "-A")
    git(folder, "commit", "--quiet", "--message", "x")
    return git(folder, "rev-parse", "HEAD")


def strings(value, path=()):
    """Every text of the workflow with the keys that lead to it."""
    if isinstance(value, dict):
        for key, one in value.items():
            yield from strings(one, (*path, str(key)))
    elif isinstance(value, list):
        for one in value:
            yield from strings(one, path)
    else:
        yield path, str(value)


def policy(workflow):
    """What this workflow gives away or leaves out, each with its place."""
    faults = []
    triggers = workflow.get("on", workflow.get(True))  # YAML 1.1 reads the key on as true
    named = {triggers} if isinstance(triggers, str) else set(triggers or ())
    if extra := named - {"push", "pull_request", "workflow_dispatch"}:
        faults.append(f"trigger {sorted(extra)[0]}")
    if not {"push", "pull_request"} <= named:
        faults.append("no push or no pull_request")
    elif triggers["pull_request"] or triggers["push"] != {"branches": ["main", "proof/**"]}:
        faults.append("a push or a pull request is left out")
    if workflow.get("permissions") != {"contents": "read"}:
        faults.append("permissions of the workflow")
    jobs = workflow["jobs"]
    if set(jobs["sum"]["needs"]) != set(jobs) - {"sum"} or jobs["sum"].get("if") != "always()":
        faults.append("sum does not wait for every job")
    if jobs["sum"]["steps"][-1].get("run") != "python tools/ci_tests.py sum":
        faults.append("sum does not add up")
    for path, text in strings(workflow):
        place = ".".join(path)
        if "secrets" in text or "github.token" in text or "secrets" in path:
            faults.append(f"{place}: secrets")
        if "continue-on-error" in path:
            faults.append(f"{place}: continue-on-error")
        if "${{" in text and path[-1] == "run":
            faults.append(f"{place}: a value within a command")
        # Only these values are used, whatever else GitHub may know.
        if any(value.strip() not in VALUES for value in re.findall(r"\$\{\{(.*?)(?:\}\}|$)", text, re.S)) or re.search(r"GITHUB_|github", text):
            faults.append(f"{place}: a value of the event or a branch name")
        if path[-1] == "if" and text != "always()":
            faults.append(f"{place}: a condition")
    for key, job in jobs.items():
        if job.get("permissions", {"contents": "read"}) != {"contents": "read"}:
            faults.append(f"{key}: permissions")
        if not 0 < job.get("timeout-minutes", 360) <= 30:
            faults.append(f"{key}: no end after 30 minutes")
        if job.get("runs-on") not in ("windows-2025", "ubuntu-24.04"):
            faults.append(f"{key}: machine")
            continue
        if key != "sum" and "if" in job:
            faults.append(f"{key}: can be left out")
        steps = job.get("steps", [])
        for one in [job, *steps]:
            if "uses" in one and not re.fullmatch(r"[\w.-]+(/[\w.-]+)+@[0-9a-f]{40}", one["uses"]):
                faults.append(f"{key}: {one['uses']} is not pinned by its commit")
        for i, step in enumerate(steps):
            uses = step.get("uses", "")
            with_ = step.get("with", {})
            if uses.startswith("actions/checkout@") and with_ != {"persist-credentials": False}:
                faults.append(f"{key}: checkout keeps its token or takes another commit")
            if uses.startswith("actions/setup-python@") and with_ != {"python-version": "3.14"}:
                faults.append(f"{key}: Python")
            if uses.startswith("actions/cache"):
                if "restore-keys" in with_ or with_.get("key") != "sdk-${{ runner.os }}-${{ steps.sdk.outputs.commit }}" \
                        or not any(s.get("id") == "sdk" and s.get("run") == "python tools/ci_tests.py sdk" for s in steps[:i]):
                    faults.append(f"{key}: the store has a key without the pin")
                if with_.get("path") != STORE[job["runs-on"].split("-")[0]]:
                    faults.append(f"{key}: the store has another folder")
                if steps[i + 1:i + 2] != [{"name": "Install or check the tools of the SDK", "run": "python tools/ci_tests.py tools"}]:
                    faults.append(f"{key}: the store is used unchecked")
    return faults


def workflow():
    return yaml.safe_load((ROOT / ci_tests.WORKFLOW).read_text(encoding="utf-8"))


class Workflow(unittest.TestCase):
    def test_it_gives_strangers_nothing(self):
        self.assertEqual(policy(workflow()), [])

    def test_each_planted_fault_is_named(self):
        def step(job, start):
            return next(s for s in job["steps"] if start in s.get("uses", s.get("run", "")))

        def plant(change, name):
            with self.subTest(name):
                planted = copy.deepcopy(workflow())
                change(planted, planted["jobs"])
                self.assertTrue(any(name in fault for fault in policy(planted)), policy(planted))
        plant(lambda w, j: w.pop("permissions"), "permissions of the workflow")
        plant(lambda w, j: w.update(permissions="write-all"), "permissions of the workflow")
        plant(lambda w, j: w.update(permissions={"contents": "read", "actions": "write"}), "permissions of the workflow")
        plant(lambda w, j: j["sum"].update(permissions={"contents": "write"}), "sum: permissions")
        plant(lambda w, j: step(j["test-linux"], "actions/checkout").update(uses="actions/checkout@v7"), "not pinned")
        plant(lambda w, j: step(j["test-linux"], "actions/cache").update(uses="actions/cache/restore@55cc834"), "not pinned")
        plant(lambda w, j: j["sum"]["steps"].insert(0, {"uses": "./local"}), "not pinned")
        plant(lambda w, j: j["sum"]["steps"][-1]["env"].update(T="${{ secrets.TOKEN }}"), "secrets")
        plant(lambda w, j: j["sum"]["steps"][-1]["env"].update(T="${{ github.token }}"), "secrets")
        plant(lambda w, j: j["build-linux"].update(secrets="inherit"), "secrets")
        for trigger in ("pull_request_target", "workflow_run", "issue_comment"):
            plant(lambda w, j: w[True].update({trigger: None}), "trigger " + trigger)
        plant(lambda w, j: w[True].pop("pull_request"), "no pull_request")
        plant(lambda w, j: w[True].update(pull_request={"paths": ["src/**"]}), "is left out")
        plant(lambda w, j: step(j["test-windows"], "part $env").update(run="python tools/ci_tests.py part ${{ matrix.part }}"),
              "within a command")
        for value in ("github.event.pull_request.title", "github.head_ref", "github.ref_name", "github['head_ref']", "toJSON(github)", "GitHub.Event", "inputs.x",
                      "vars.x", "env.x"):
            plant(lambda w, j: j["sum"]["steps"][-1]["env"].update(T="${{ " + value + " }}"), "a value of the event")
        plant(lambda w, j: j["sum"]["steps"][0].update(run="echo $GITHUB_HEAD_REF"), "a value of the event")
        plant(lambda w, j: step(j["test-linux"], "part linux").update({"continue-on-error": True}), "continue-on-error")
        plant(lambda w, j: j["test-windows"].update({"continue-on-error": True}), "continue-on-error")
        plant(lambda w, j: step(j["build-linux"], "actions/cache")["with"].update(key="sdk-Linux"), "key without the pin")
        plant(lambda w, j: step(j["build-linux"], "actions/cache")["with"].update({"restore-keys": "sdk-"}), "key without the pin")
        plant(lambda w, j: step(j["build-linux"], "ci_tests.py sdk").update(run="echo commit=x"), "key without the pin")
        plant(lambda w, j: j["build-linux"]["steps"].remove(step(j["build-linux"], "ci_tests.py tools")), "used unchecked")
        plant(lambda w, j: step(j["build-linux"], "ci_tests.py tools").update({"if": "false"}), "used unchecked")
        plant(lambda w, j: j["sum"]["needs"].remove("test-linux"), "does not wait")
        plant(lambda w, j: j["sum"].pop("if"), "does not wait")
        plant(lambda w, j: j["sum"]["steps"][-1].update(run="echo fine"), "does not add up")
        plant(lambda w, j: j["test-linux"].update({"if": "false"}), "can be left out")
        plant(lambda w, j: step(j["test-linux"], "part linux").update({"if": "github.actor == 'x'"}), "a condition")
        plant(lambda w, j: j["test-linux"].pop("timeout-minutes"), "no end")
        plant(lambda w, j: step(j["sum"], "actions/checkout").pop("with"), "keeps its token")

    def test_the_parts_are_those_of_the_script(self):
        self.assertEqual(workflow()["jobs"]["test-windows"]["strategy"], {"fail-fast": False, "matrix": {"part": [*ci_tests.PARTS]}})
        self.assertEqual([*workflow()["jobs"]], [*ci_tests.JOBS, "sum"])
        self.assertEqual(ci_tests.job_names(workflow()), ["Build on Windows", "Build on Linux", *(
            f"Test on Windows ({part})" for part in ci_tests.PARTS), "Test on Linux", "Every test ran"])

    def test_what_has_to_run_on_linux(self):
        self.assertEqual(set(ci_tests.LINUX), BOTH)
        self.assertEqual(ci_tests.LINUX_ONLY, ["test_appearance.Appearance.test_page_advances", "test_readme.Readme.test_site_symlink_refusal_via_wrapper"])
        for name in ci_tests.LINUX:  # a test that skips itself there makes the whole run fail, but only at its end
            if name != "test_ci":
                self.assertNotIn("self.skipTest(", (ROOT / f"tests/{name}.py").read_text(encoding="utf-8"), name)
        with mock.patch.dict(os.environ, IMPOSSIBLE_BUILD=os.environ.get("IMPOSSIBLE_BUILD", "build")):
            tests = list(ci_tests.suites())
        self.assertFalse([test for test in tests if test.startswith("unittest.loader.")])
        # The job that adds up the reports has neither the SDK nor a program, and reads the same list.
        with tempfile.TemporaryDirectory() as empty:
            bare = {**{name: value for name, value in os.environ.items() if name != "IMPOSSIBLE_SDK_DIR"}, "IMPOSSIBLE_BUILD": empty}
            done = subprocess.run([sys.executable, "-B", "-c", "import sys; sys.path.insert(0, 'tools'); import ci_tests; print(*ci_tests.suites(), sep='\\n')"],
                                  cwd=ROOT, env=bare, capture_output=True, text=True, timeout=60)
        self.assertEqual(done.stdout.split(), tests, done.stderr[-2000:])
        for name in [*ci_tests.LINUX, *ci_tests.LINUX_ONLY, *ci_tests.NOT_THERE, *sum(ci_tests.PARTS.values(), [])]:
            self.assertTrue(any(ci_tests.within(test, [name]) for test in tests), f"{name} is no test")
        there = [test for part in ci_tests.PARTS for test in ci_tests.part_of(tests, part, "windows")]
        self.assertCountEqual(there, set(tests) - set(ci_tests.LINUX_ONLY))


class Sdk(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)  # Windows keeps git's files read-only
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)

    def test_only_a_whole_commit_is_fetched(self):
        with mock.patch.object(ci_tests, "git", side_effect=AssertionError("fetched")):
            for wrong in ("a"*39, "a"*41, "g"*40, "A"*40, "main", ["a"*40], None, "a"*40 + "\n", "--upload-pack=x"):
                (self.root / "sdk.json").write_text(json.dumps({"commit": wrong}), encoding="utf-8")
                with self.subTest(wrong), self.assertRaisesRegex(ci_tests.Refused, "not a whole commit"):
                    ci_tests.fetch_sdk(ci_tests.pinned(self.root))
            for text in ("{", "[]", "{}"):
                (self.root / "sdk.json").write_text(text, encoding="utf-8")
                with self.subTest(text), self.assertRaisesRegex(ci_tests.Refused, "names no commit"):
                    ci_tests.pinned(self.root)

    def test_only_main_of_its_own_repository(self):
        home = self.root / "home"
        first = repository(home, {"a": "1"})
        second = commit(home, {"a": "2"})
        git(home, "checkout", "--quiet", "-b", "other", first)
        beside = commit(home, {"a": "3"})
        git(home, "checkout", "--quiet", "main")
        source = home.as_uri()
        for i, wrong in enumerate((beside, A)):
            with self.assertRaisesRegex(ci_tests.Refused, "not on main of"):
                ci_tests.fetch_sdk(wrong, self.root / f"wrong{i}", source)
        folder = self.root / "sdk"
        self.assertEqual(ci_tests.fetch_sdk(first, folder, source), first)
        self.assertEqual((folder / "a").read_text(encoding="utf-8"), "1")
        self.assertEqual(ci_tests.fetch_sdk(first, folder, source), first)
        with self.assertRaisesRegex(ci_tests.Refused, f"is at {first}, not at {second}"):
            ci_tests.fetch_sdk(second, folder, source)
        with self.assertRaisesRegex(ci_tests.Refused, "comes from"):
            ci_tests.fetch_sdk(first, folder, "https://example.invalid/sdk.git")
        (folder / "a").write_text("changed", encoding="utf-8")
        with self.assertRaisesRegex(ci_tests.Refused, "changed files"):
            ci_tests.fetch_sdk(first, folder, source)


class Built(unittest.TestCase):
    """A build as one machine hands it to the others."""
    WHERE = {"repository": "r", "sdk": "s", "tools": "t"}

    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.folder = Path(scratch.name)
        for name in ("Minesweeper.exe", "engine-tests.exe", "CMakeCache.txt", "appearance.txt"):
            (self.folder / name).write_text(name, encoding="utf-8")
        self.manifest = {"commit": A, "sdk": B, "folders": self.WHERE,
                         "files": {path.name: ci_tests.digest(path) for path in self.folder.iterdir()}}
        self.write()

    def write(self, **changes):
        (self.folder / "manifest.json").write_text(json.dumps({**self.manifest, **changes}), encoding="utf-8")


class Handed(Built):
    def refused(self, *names, where=None):
        with self.assertRaises(ci_tests.Refused) as caught:
            ci_tests.verify(self.folder, A, B, where)
        for name in names:
            self.assertIn(name, str(caught.exception))

    def test_a_whole_build(self):
        ci_tests.verify(self.folder, A, B, self.WHERE)
        ci_tests.verify(self.folder, A, B)

    def test_every_other_build_is_refused(self):
        self.write(commit=B)
        self.refused(f"commit {B}, not of {A}")
        self.write(sdk=A)
        self.refused(f"SDK {A}, not of {B}")
        self.write()
        self.refused("the tools was in t and is in elsewhere here", where={**self.WHERE, "tools": "elsewhere"})
        for name in ("Minesweeper.exe", "CMakeCache.txt", "appearance.txt"):
            files = {key: value for key, value in self.manifest["files"].items() if key != name}
            self.write(files=files)
            self.refused(f"does not name {name}", f"{name} is not in the manifest")
        self.write()
        (self.folder / "more.exe").write_text("x", encoding="utf-8")
        self.refused("more.exe is not in the manifest")
        (self.folder / "more.exe").unlink()
        for name in self.manifest["files"]:
            kept = (self.folder / name).read_bytes()
            (self.folder / name).write_bytes(kept[:-1])
            self.refused(f"{name} is not the file that was built")
            (self.folder / name).unlink()
            self.refused(f"{name} is missing")
            (self.folder / name).write_bytes(kept)

    def test_a_manifest_that_is_not_whole(self):
        path = self.folder / "manifest.json"
        whole = path.read_text(encoding="utf-8")
        for text in (whole[:-20], "", "[]", "{}", json.dumps({**self.manifest, "folders": {"sdk": "s"}})):
            path.write_text(text, encoding="utf-8")
            self.refused("manifest.json cannot be read")
        path.unlink()
        self.refused("manifest.json cannot be read")


class Fetched(Built):
    """The program of a green build, put where a person can start it."""
    URL = "https://github.com/a/b/actions/runs/77"

    def setUp(self):
        super().setUp()
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.home, self.out, self.asked = Path(scratch.name) / "home", Path(scratch.name) / "out/timed", []
        self.made = repository(self.home, {"sdk.json": json.dumps({"commit": B})})
        self.write(commit=self.made)

    def get(self, judge=lambda commit, read: Fetched.URL):
        def fetch(run, folder):
            self.asked.append(run)
            shutil.copytree(self.folder, folder)
        return ci_tests.handed(self.made[:12], self.out, folder=self.home, judge=judge, fetch=fetch)

    def test_the_program_of_the_commit(self):
        for _ in range(2):  # the second takes the place of the first
            said = self.get()
            self.assertEqual((self.out / "Minesweeper.exe").read_text(encoding="utf-8"), "Minesweeper.exe")
            for word in (self.made, self.URL, ci_tests.digest(self.folder / "Minesweeper.exe")):
                self.assertIn(word, said)
        self.assertEqual(self.asked, ["77", "77"])
        self.assertEqual([path.name for path in self.out.parent.iterdir()], ["timed"])

    def test_no_other_program(self):
        self.get()
        (self.out / "Minesweeper.exe").write_text("the one of before", encoding="utf-8")
        whole = (self.folder / "Minesweeper.exe").read_bytes()
        manifest = json.loads((self.folder / "manifest.json").read_text(encoding="utf-8"))

        def red(commit, read):
            raise ci_tests.Refused("the run ended with failure")
        for change, words, judge in ((lambda: None, "ended with failure", red),
                                     (lambda: self.write(commit=A), f"of commit {A}, not of {self.made}", None),
                                     (lambda: self.write(**{**manifest, "sdk": A}), f"of SDK {A}, not of {B}", None),
                                     (lambda: (self.folder / "Minesweeper.exe").write_bytes(b"x" + whole[1:]), "is not the file that was built", None),
                                     (lambda: (self.folder / "manifest.json").unlink(), "manifest.json cannot be read", None)):
            change()
            with self.assertRaisesRegex(ci_tests.Refused, words):
                self.get(*[judge] if judge else [])
            self.assertEqual((self.out / "Minesweeper.exe").read_text(encoding="utf-8"), "the one of before")
            (self.folder / "Minesweeper.exe").write_bytes(whole)
            self.write(**manifest)

    def test_a_folder_that_holds_something_else(self):
        self.out.mkdir(parents=True)
        (self.out / "mine.txt").write_text("mine", encoding="utf-8")
        with self.assertRaisesRegex(ci_tests.Refused, "holds no build"):
            self.get()
        self.assertEqual((self.out / "mine.txt").read_text(encoding="utf-8"), "mine")

    def test_a_build_with_something_else_beside_it(self):
        self.get()
        for name in ("mine.txt", "deep/mine.txt"):
            (self.out / name).parent.mkdir(exist_ok=True)
            (self.out / name).write_text("mine", encoding="utf-8")
            with self.assertRaisesRegex(ci_tests.Refused, f"holds more than a build.*{name}"):
                self.get()
            self.assertEqual((self.out / name).read_text(encoding="utf-8"), "mine")
            (self.out / name).unlink()
        (self.out / "manifest.json").write_text("{}", encoding="utf-8")
        with self.assertRaisesRegex(ci_tests.Refused, "holds more than a build"):
            self.get()

    def test_a_new_build_that_cannot_take_its_place(self):
        self.get()
        rename = Path.rename

        def refused(path, to):
            if path.name == "build":
                raise PermissionError("held")
            return rename(path, to)
        with mock.patch.object(Path, "rename", refused), self.assertRaisesRegex(PermissionError, "held"):
            self.get()
        self.assertEqual((self.out / "Minesweeper.exe").read_text(encoding="utf-8"), "Minesweeper.exe")


class Reports(unittest.TestCase):
    EXCUSED = "test_window.Window.test_input_is_seen_at_once"

    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.folder = Path(scratch.name)
        self.tests = [f"{name}.Class.test_one" for name in sorted(BOTH)] + [
            "test_new.Class.test_two", *ci_tests.LINUX_ONLY, *ci_tests.NOT_THERE, *sum(
                (ci_tests.PARTS[part] for part in ("boards", "motion", "damage", "chances", "design", "acts", "use")), [])]
        self.needs = {name: {"result": "success"} for name in ci_tests.JOBS}
        self.reports = {}
        for system, part in [*(("windows", part) for part in ci_tests.PARTS), ("linux", "linux")]:
            self.reports[f"{system}-{part}"] = {"system": system, "part": part, "commit": A, "tests": [
                {"id": test, "outcome": "skipped" if test in ci_tests.NOT_THERE else "ran", "seconds": 1,
                 "reason": ci_tests.NOT_THERE.get(test, "")} for test in ci_tests.part_of(self.tests, part, system)]}

    def faults(self, change=None, counted=True, needs=None, cut=None):
        reports = copy.deepcopy(self.reports)
        if change:
            change(reports)
        for path in self.folder.iterdir():
            path.unlink()
        for name, report in reports.items():
            text = json.dumps({**report, "count": len(report["tests"]) if counted else 99})
            (self.folder / f"{name}.json").write_text(text[:-30] if name == cut else text, encoding="utf-8")
        return ci_tests.add_up(self.tests, self.folder, needs or self.needs, A)

    def named(self, *names, **how):
        faults = self.faults(**how)
        for name in names:
            self.assertTrue(any(name in fault for fault in faults), (name, faults))

    def test_all_of_them(self):
        self.assertEqual(self.faults(), [])

    def test_each_gap_is_named(self):
        both = "test_sdk_ready.Class.test_one"

        def of(reports, part, test):
            return next(one for one in reports[part]["tests"] if one["id"] == test)

        def drop(part, test):
            return lambda reports: reports[part]["tests"].remove(of(reports, part, test))
        self.named(f"{both} on linux: no part ran it", change=drop("linux-linux", both))
        self.named(f"{both} on windows: no part ran it", change=drop("windows-rest", both))
        self.named("test_new.Class.test_two on windows: no part ran it", change=drop("windows-rest", "test_new.Class.test_two"))
        self.named(f"{both} on windows: ran twice, in windows-tools and windows-rest", change=lambda r:
                   r["windows-tools"]["tests"].append(of(r, "windows-rest", both)))
        self.named("test_gone.Class.test_x in windows-rest: not a test of windows", change=lambda r:
                   r["windows-rest"]["tests"].append({**of(r, "windows-rest", both), "id": "test_gone.Class.test_x"}))
        self.named("test_page_advances in windows-rest: not a test of windows", change=lambda r:
                   r["windows-rest"]["tests"].append({**of(r, "windows-rest", both), "id": ci_tests.LINUX_ONLY[0]}))
        self.named(f"{both} in linux-linux: failed, subtest x", change=lambda r:
                   of(r, "linux-linux", both).update(outcome="failed", reason="subtest x"))
        self.named(f"{both} in linux-linux: skipped", change=lambda r: of(r, "linux-linux", both).update(outcome="skipped"))
        self.named(f"{self.EXCUSED} in windows-rest: skipped", "something else", change=lambda r:
                   of(r, "windows-rest", self.EXCUSED).update(reason="something else"))
        self.named(f"{self.EXCUSED} in windows-rest: ran, so what NOT_THERE says of it is old", change=lambda r:
                   of(r, "windows-rest", self.EXCUSED).update(outcome="ran", reason=""))
        for name in self.reports:
            self.named(f"{name}: no whole report", change=lambda r: r.pop(name))
            self.named(f"{name}: no whole report", cut=name)
            self.named(f"{name}: a report of commit {B}", change=lambda r: r[name].update(commit=B))
        self.named("linux-linux: no whole report", counted=False)
        for end in ("failure", "cancelled", "skipped", None):
            for job in self.needs:
                self.named(f"job {job}: {end}", needs={**self.needs, job: {"result": end}})
        for job in self.needs:
            self.named(f"job {job}: not there", needs={name: end for name, end in self.needs.items() if name != job})
        self.named("job more: failure", needs={**self.needs, "more": {"result": "failure"}})
        self.tests.append("unittest.loader._FailedTest.test_x")
        self.named("test_x: cannot be imported")

    def test_a_reason_for_a_test_that_is_gone(self):
        self.tests.remove(self.EXCUSED)
        self.named(f"NOT_THERE names {self.EXCUSED}", change=lambda r: None)


class Part(unittest.TestCase):
    """Real test files, each with one way to fail, through a real part."""
    HEAD = "import unittest\nclass T(unittest.TestCase):\n"
    KINDS = {
        "fails": ("    def test_a(self): self.fail()\n", "failure"),
        "breaks": ("    def test_a(self): raise OSError\n", "error"),
        "subtest": ("    def test_a(self):\n        for i in (1, 2):\n            with self.subTest(i): self.assertEqual(i, 1)\n", "subtest"),
        "subtest_breaks": ("    def test_a(self):\n        with self.subTest(1): raise OSError\n", "subtest"),
        "set_up": ("    def setUp(self): raise OSError\n    def test_a(self): pass\n", "error"),
        "set_up_class": ("    @classmethod\n    def setUpClass(cls): raise OSError\n    def test_a(self): pass\n", "error"),
        "tear_down": ("    def tearDown(self): raise OSError\n    def test_a(self): pass\n", "error"),
        "no_import": ("    import is_not_there\n", "error"),
        "expected": ("    @unittest.expectedFailure\n    def test_a(self): self.fail()\n", "expected failure"),
        "unexpected": ("    @unittest.expectedFailure\n    def test_a(self): pass\n", "unexpected success"),
    }

    def run_file(self, kind, text):
        with tempfile.TemporaryDirectory() as scratch, mock.patch.object(sys, "path", [*sys.path]), \
                mock.patch.dict(sys.modules), mock.patch.object(sys, "dont_write_bytecode", True):
            folder = Path(scratch, "tests")
            folder.mkdir()
            (folder / f"test_planted_{kind}.py").write_text(self.HEAD + text, encoding="utf-8")
            good = ci_tests.run_part("rest", "windows", folder, Path(scratch, "reports"), A, io.StringIO())
            return good, json.loads(Path(scratch, "reports/windows-rest.json").read_text(encoding="utf-8"))

    def test_every_way_to_fail(self):
        for kind, (text, reason) in self.KINDS.items():
            with self.subTest(kind):
                good, report = self.run_file(kind, text)
                self.assertFalse(good)
                failed = [test for test in report["tests"] if test["outcome"] == "failed"]
                self.assertEqual(len(failed), 1, report)
                self.assertIn(reason, failed[0]["reason"])
                self.assertEqual((report["system"], report["part"], report["commit"], report["count"]),
                                 ("windows", "rest", A, len(report["tests"])))

    def test_what_is_no_failure(self):
        good, report = self.run_file("good", "    def test_a(self): pass\n")
        self.assertTrue(good)
        self.assertEqual([test["outcome"] for test in report["tests"]], ["ran"])
        for kind, text in (("skipped", "    @unittest.skip('why')\n    def test_a(self): pass\n"),
                           ("skipped_inside", "    def test_a(self):\n        with self.subTest(1): self.skipTest('why')\n")):
            report = self.run_file(kind, text)[1]
            self.assertEqual([(test["outcome"], test["reason"]) for test in report["tests"]], [("skipped", "why")])

    def test_two_tests_of_one_name(self):
        twice = """    def __init__(self, name, good): super().__init__(name); self.good = good
    def check(self): self.assertTrue(self.good)
def load_tests(loader, tests, pattern): return unittest.TestSuite([T("check", False), T("check", True)])
"""
        with self.assertRaisesRegex(ci_tests.Refused, r"test_planted_twice\.T\.check is there twice"):
            self.run_file("twice", twice)

    def test_a_part_without_a_test(self):
        with tempfile.TemporaryDirectory() as scratch, mock.patch.object(sys, "path", [*sys.path]):
            Path(scratch, "tests").mkdir()
            self.assertFalse(ci_tests.run_part("rest", "windows", Path(scratch, "tests"), Path(scratch, "r"), A, io.StringIO()))


class Answer(unittest.TestCase):
    WANTED = ["Build", "Sum"]

    def ask(self, runs=None, jobs=None, total=None):
        base = {"id": 1, "created_at": "2026-12-23T01:00:00Z", "head_sha": A, "status": "completed", "conclusion": "success",
                "html_url": "url", "run_attempt": 2}
        runs = [{**base, **run} for run in ([{}] if runs is None else runs)]
        jobs = {"Build": "success", "Sum": "success"} if jobs is None else jobs
        self.asked = []

        def ask(path):
            self.asked.append(path)
            if "/runs?" in path:
                self.assertIn(f"head_sha={A}", path)
                return {"workflow_runs": runs}
            return {"total_count": len(jobs) if total is None else total,
                    "jobs": [{"name": name, "conclusion": end} for name, end in jobs.items()]}
        return ask

    def refused(self, kind, name, **answers):
        with self.assertRaisesRegex(kind, name):
            ci_tests.answer(A, self.WANTED, self.ask(**answers))

    def test_green(self):
        self.assertEqual(ci_tests.answer(A, self.WANTED, self.ask()), "url")
        self.assertIn("/runs/1/attempts/2/jobs", self.asked[1])

    def test_the_newest_run_counts(self):
        late = {"id": 2, "created_at": "2026-12-23T02:00:00Z"}
        for runs in ([{}, {**late, "conclusion": "failure"}], [{**late, "conclusion": "failure"}, {}]):
            self.refused(ci_tests.Refused, "ended with failure", runs=runs)
        self.assertEqual(ci_tests.answer(A, self.WANTED, self.ask(runs=[{"conclusion": "failure"}, late])), "url")

    def test_not_green(self):
        for end in ("failure", "cancelled", "skipped", "timed_out", "neutral", None):
            self.refused(ci_tests.Refused, f"ended with {end}", runs=[{"conclusion": end}])
            self.refused(ci_tests.Refused, f"job Sum: {end}", jobs={"Build": "success", "Sum": end})
        self.refused(ci_tests.Refused, "job Sum: not in the run", jobs={"Build": "success"})
        self.refused(ci_tests.Refused, "job More: failure", jobs={"Build": "success", "Sum": "success", "More": "failure"})
        self.refused(ci_tests.Refused, f"a run of {B}", runs=[{"head_sha": B}])

    def test_not_known(self):
        self.refused(ci_tests.NotKnown, "no run", runs=[])
        for status in ("queued", "in_progress", "waiting"):
            self.refused(ci_tests.NotKnown, "still " + status, runs=[{"status": status, "conclusion": None}])
        self.refused(ci_tests.NotKnown, "2 of 9 jobs", total=9)
        for half in ({}, {"workflow_runs": None}, {"workflow_runs": [{}]}, []):
            with self.assertRaises(ci_tests.NotKnown):
                ci_tests.answer(A, self.WANTED, lambda path: half)
        half = subprocess.CompletedProcess([], 0, "{", "")
        for done in (half, subprocess.CompletedProcess([], 1, "", "offline"), subprocess.TimeoutExpired("gh", 60), FileNotFoundError("gh")):
            with mock.patch.object(ci_tests.subprocess, "run", side_effect=[done]*2):
                self.assertRaises(ci_tests.NotKnown, ci_tests.gh, "x")
                if done is not half:  # git has no answer to read
                    self.assertRaises(ci_tests.NotKnown, ci_tests.newest)
        with mock.patch.object(ci_tests, "newest", side_effect=ci_tests.NotKnown("offline")), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(ci_tests.main(["of", "HEAD"]), 3)

    def test_a_pull_request_without_its_checks(self):
        """It takes every check out and is green by its own rules. Only main's say counts."""
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as scratch:
            folder = Path(scratch, "r")
            full = "jobs: {build: {name: Build}, sum: {name: Sum}}\n"
            repository(folder, {ci_tests.WORKFLOW: full, "tools/ci_tests.py": "1", "tests/test_ci.py": "1", "sdk.json": "1", "src/a.c": "1"})
            git(folder, "checkout", "--quiet", "-b", "theirs")

            def of(read=False, jobs=None):
                head = git(folder, "rev-parse", "HEAD")

                def ask(path):
                    if "/runs?" in path:
                        return {"workflow_runs": [{"id": 1, "created_at": "x", "head_sha": head, "status": "completed",
                                                   "conclusion": "success", "html_url": "url", "run_attempt": 1}]}
                    names = jobs or ["Build", "Sum"]
                    return {"total_count": len(names), "jobs": [{"name": name, "conclusion": "success"} for name in names]}
                return ci_tests.of(head, read, folder, ask, "main")
            commit(folder, {"src/a.c": "2", "docs/a.png": "2", "README.md": "2"})
            self.assertEqual(of(), "url")
            for name in ("tools/ci_tests.py", "tests/test_ci.py", "sdk.json", ".github/workflows/more.yml", "tests/test_engine.py",
                         "CMakeLists.txt", "design/check_design.py", "sitecustomize.py"):
                commit(folder, {name: "2"})
                with self.assertRaisesRegex(ci_tests.Refused, re.escape(name)):
                    of()
            self.assertEqual(of(read=True), "url")
            commit(folder, {ci_tests.WORKFLOW: "jobs: {build: {name: Build}}\n"})
            for read in (False, True):
                with self.assertRaisesRegex(ci_tests.Refused, "job Sum: not in the run"):
                    of(read, ["Build"])
            with self.assertRaisesRegex(ci_tests.Refused, "Read these"):  # it names its jobs as main does
                of()
            git(folder, "checkout", "--quiet", "main")
            git(folder, "merge", "--quiet", "--ff-only", "theirs")
            self.assertEqual(of(jobs=["Build"]), "url")  # on main a person has read it


if __name__ == "__main__":
    unittest.main()
