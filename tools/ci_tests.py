#!/usr/bin/env python3
"""What GitHub builds and tests (.github/workflows/build.yml), and what its answer for a commit is worth.

    python3 tools/ci_tests.py of <commit> [--read]    the answer: 0 green, 1 not green, 3 not known yet
    python3 tools/ci_tests.py handed <commit> <folder> [--read]    the program that its green build made and tested

The rest is what the jobs of the workflow run:

    sdk              the SDK at the commit of sdk.json, beside this repository
    tools            its compiler and the rest of its tools, each compared with its hash
    pack <build>     what the machines that test are given, with a manifest
    say <build>      size and SHA-256 of the program
    part <name>      one part of the tests, and a report of it
    sum              every report against every test there is
"""
import argparse
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT.parent / "SDK"
SDK_SOURCE = "https://github.com/rizonesoft/ImpossibleSDK.git"
WORKFLOW = ".github/workflows/build.yml"
HANDED = ROOT / "build/handed"  # what one machine gives the others
REPORTS = ROOT / "build/reports"
SYSTEM = "windows" if os.name == "nt" else "linux"

# The tests of Windows, for machines that work at the same time. "rest" takes every test that no other part names.
PARTS = {
    "boards": ["test_window.Window.test_square_board", "test_window.Window.test_hex_board",
               "test_window.Window.test_reading"],
    "motion": ["test_window.Window.test_motion", "test_window.Window.test_settings"],
    "damage": ["test_window.Window.test_damage"],
    "chances": ["test_window.Window.test_damage_by_chance"],
    "design": ["test_window.Window.test_square_frames", "test_window.Window.test_header",
               "test_window.Window.test_native_regions"],
    "display": ["test_window.Window.test_display_corners"],
    "tools": ["test_check_native", "test_check_design", "test_guide", "test_ci", "test_store"],
    "acts": ["test_use.Use.test_acts", "test_use.Use.test_long_acts"],
    "use": ["test_use.Use.test_leaks_are_named", "test_use.Use.test_an_act_that_does_not_happen_is_named", "test_use.Use.test_a_slow_leak_is_named",
            "test_use.Use.test_a_game_that_cannot_be_saved_is_not_measured", "test_use.Use.test_rest", "test_use.Use.test_a_slow_picture_is_named",
            "test_use.Use.test_a_timer_that_never_stops_is_named"],
    "rest": [],
}
# What runs on Linux as well, and what runs there instead.
LINUX = ["test_check_design", "test_check_native", "test_ci", "test_drift", "test_guide", "test_measure_input", "test_sdk_ready"]
LINUX_ONLY = ["test_appearance.Appearance.test_page_advances", "test_readme.Readme.test_site_symlink_refusal_via_wrapper"]
# What no machine of GitHub can run, each with the reason that the test itself gives when it is skipped.
NOT_THERE = {
    "test_window.Window.test_input_is_seen_at_once":
        "the display of a hosted machine is not at 150 percent, where the limit is set",
    "test_sounds.Played.test_real_program": "a hosted machine has no sound device",
    "test_readme.Readme.test_production_audit_rejects_planted_fault":
        "`build.yml` does not install the Node packages of `tools/site/a11y`; `site.yml` audits the site",
}
# The jobs that the last one waits for.
JOBS = ["build-windows", "build-linux", "test-windows", "test-linux"]
# A green run says that the tests passed. Whatever is not here can take a test away or change what it proves.
JUDGED = ("src/", "engine/", "assets/", "docs/", "todo/")


class Refused(Exception):
    """Each line names one thing that is wrong."""


def git(*arguments, folder=ROOT, check=True, **environment):
    done = subprocess.run(["git", "-C", str(folder), *arguments], capture_output=True, text=True, encoding="utf-8",
                          env={**os.environ, "GIT_TERMINAL_PROMPT": "0", **environment})
    if check and done.returncode:
        raise Refused(f"git {arguments[0]}: {done.stderr.strip().splitlines()[-1:] or done.returncode}")
    return done.stdout.strip() if check else done


def tell(name, value):
    """Give a later step of the job a value."""
    if output := os.environ.get("GITHUB_OUTPUT"):
        with open(output, "a", encoding="utf-8") as file:
            file.write(f"{name}={value}\n")


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    part = path.with_name(path.name + ".part")
    part.write_text(json.dumps(value, indent=1), encoding="utf-8")
    os.replace(part, path)


# The SDK

def pinned(root=ROOT):
    try:
        commit = json.loads((root / "sdk.json").read_text(encoding="utf-8"))["commit"]
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise Refused(f"sdk.json names no commit ({type(error).__name__})") from None
    if not isinstance(commit, str) or not re.fullmatch("[0-9a-f]{40}", commit):
        raise Refused(f"sdk.json: {commit!r} is not a whole commit of 40 hexadecimal digits")
    return commit


def fetch_sdk(commit, folder=SDK, source=SDK_SOURCE):
    """Put main of the SDK's own repository at that commit into a new folder. A folder that is there is only looked at."""
    if not folder.exists():
        # Nothing but main is fetched: GitHub also hands out the commits of forks to whoever knows their number.
        git("clone", "--quiet", "--no-checkout", "--single-branch", "--branch", "main", "--no-tags", source, str(folder),
            folder=ROOT)
        held = git("merge-base", "--is-ancestor", commit, "refs/remotes/origin/main", folder=folder, check=False)
        if held.returncode:
            raise Refused(f"{commit} is not on main of {source}")
        git("-c", "advice.detachedHead=false", "checkout", "--quiet", "--detach", commit, folder=folder)
    if (there := git("remote", "get-url", "origin", folder=folder)) != source:
        raise Refused(f"{folder} comes from {there}, not from {source}")
    if git("merge-base", "--is-ancestor", commit, "refs/remotes/origin/main", folder=folder, check=False).returncode:
        raise Refused(f"{commit} is not on main of {source}")
    if (there := git("rev-parse", "HEAD", folder=folder)) != commit:
        raise Refused(f"{folder} is at {there}, not at {commit}")
    if changed := git("status", "--porcelain", folder=folder):
        raise Refused(f"{folder} has changed files: {changed.splitlines()[0]}")
    return commit


def sdk_module(name):
    sys.path.insert(0, str(SDK / "tools"))
    try:
        return __import__(name)
    finally:
        sys.path.pop(0)


def install_tools():
    """Install what is missing, compare all of it with its hash, and copy the pinned SDK as the build does."""
    for more in ([], ["--check"]):
        subprocess.run([sys.executable, "-B", str(SDK / "tools/bootstrap.py"), *more, "--no-checkout"], check=True)
    return sdk_module("app_build").sdk_at(pinned())


# What the machine that builds gives the others

def folders():
    return {"repository": str(ROOT), "sdk": str(SDK), "tools": str(sdk_module("bootstrap").tools_root())}


def say(build):
    program = Path(build) / "Minesweeper.exe"
    print(f"Minesweeper.exe: {program.stat().st_size} bytes, SHA-256 {digest(program)}, "
          f"Impossible SDK {pinned()}, checked out at {git('rev-parse', 'HEAD', folder=SDK)}")


def pack(build, out=HANDED, where=None):
    build = Path(build)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    for path in [*sorted(build.glob("*.exe")), build / "CMakeCache.txt"]:
        shutil.copy2(path, out / path.name)
    printed = subprocess.run([str(build / "appearance-tests.exe")], capture_output=True, check=True, timeout=60).stdout
    (out / "appearance.txt").write_bytes(printed)
    write(out / "manifest.json", {"commit": git("rev-parse", "HEAD"), "sdk": pinned(), "folders": where or folders(),
                                  "files": {path.name: digest(path) for path in sorted(out.iterdir())}})


def verify(folder, commit, sdk, where=None):
    """Refuse a build that is not whole or not of this commit. where: the folders of a machine that uses its paths."""
    folder = Path(folder)
    try:
        manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
        files, made = dict(manifest["files"]), manifest["folders"]
        if set(made) != {"repository", "sdk", "tools"}:
            raise ValueError("folders")
        said = manifest["commit"], manifest["sdk"]
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise Refused(f"manifest.json cannot be read ({type(error).__name__}: {error})") from None
    faults = [f"manifest.json does not name {name}" for name in ("Minesweeper.exe", "CMakeCache.txt", "appearance.txt")
              if name not in files]
    for what, one, other in (("commit", said[0], commit), ("SDK", said[1], sdk)):
        if one != other:
            faults.append(f"this build is of {what} {one}, not of {other}")
    there = {path.name for path in folder.iterdir()} - {"manifest.json"}
    faults += [f"{name} is missing" for name in sorted(set(files) - there)]
    faults += [f"{name} is not in the manifest" for name in sorted(there - set(files))]
    faults += [f"{name} is not the file that was built" for name in sorted(there & set(files))
               if digest(folder / name) != files[name]]
    faults += [f"the {name} was in {made[name]} and is in {place} here" for name, place in (where or {}).items()
               if made[name] != place]
    if faults:
        raise Refused("\n".join(faults))


# The tests

def suites(folder=ROOT / "tests"):
    """Every test by its name, as unittest finds them."""
    for path in (str(ROOT), str(folder)):
        if path not in sys.path:
            sys.path.insert(0, path)

    def flat(suite):
        for test in suite:
            if isinstance(test, unittest.TestSuite):
                yield from flat(test)
            else:
                yield test
    found = {}
    for test in flat(unittest.TestLoader().discover(str(folder), top_level_dir=str(folder))):
        if test.id() in found:
            raise Refused(f"{test.id()} is there twice, and one name stands for one test")
        found[test.id()] = test
    return found


def within(test, names):
    return any(test == name or test.startswith(name + ".") for name in names)


def expected(tests, system):
    """The tests that have to run on this system."""
    if system == "linux":
        return [test for test in tests if within(test, LINUX + LINUX_ONLY)]
    return [test for test in tests if not within(test, LINUX_ONLY)]


def part_of(tests, name, system):
    """The tests of one part."""
    mine = expected(tests, system)
    if system == "linux":
        return mine
    named = [test for other in PARTS.values() for test in mine if within(test, other)]
    return [test for test in mine if (test not in named if name == "rest" else within(test, PARTS[name]))]


class Result(unittest.TextTestResult):
    """Keeps for each test whether it ran, was skipped or failed. Anything but a plain success is a failure."""

    def __init__(self, *arguments, **more):
        super().__init__(*arguments, **more)
        self.kept, self.began = {}, {}

    def startTest(self, test):
        self.began[test.id()] = time.monotonic()
        super().startTest(test)

    def keep(self, test, outcome, reason=""):
        name = test.id()
        order = ["ran", "skipped", "failed"]  # a skipped or failed subtest is not made good by the end of its test
        if name not in self.kept or order.index(outcome) > order.index(self.kept[name]["outcome"]):
            self.kept[name] = {"id": name, "outcome": outcome, "reason": reason,
                               "seconds": round(time.monotonic() - self.began.get(name, time.monotonic()), 1)}

    def addSuccess(self, test):
        super().addSuccess(test)
        self.keep(test, "ran")

    def addError(self, test, error):  # of a class or a module that could not be set up as well
        super().addError(test, error)
        self.keep(test, "failed", "error")

    def addFailure(self, test, error):
        super().addFailure(test, error)
        self.keep(test, "failed", "failure")

    def addSubTest(self, test, subtest, error):
        super().addSubTest(test, subtest, error)
        if error:
            self.keep(test, "failed", f"subtest {subtest.id()}")

    def addSkip(self, test, reason):
        super().addSkip(test, reason)
        self.keep(getattr(test, "test_case", test), "skipped", reason)

    def addExpectedFailure(self, test, error):
        super().addExpectedFailure(test, error)
        self.keep(test, "failed", "expected failure")

    def addUnexpectedSuccess(self, test):
        super().addUnexpectedSuccess(test)
        self.keep(test, "failed", "unexpected success")


def run_part(name, system=SYSTEM, folder=ROOT / "tests", reports=REPORTS, commit=None, stream=None):
    """Run one part, write its report and return whether nothing failed."""
    found = suites(folder)
    result = unittest.TextTestRunner(stream=stream, resultclass=Result, verbosity=2).run(
        unittest.TestSuite(found[test] for test in part_of(found, name, system)))
    kept = list(result.kept.values())
    write(Path(reports) / f"{system}-{name}.json", {"system": system, "part": name, "commit": commit or git("rev-parse", "HEAD"),
                                                  "tests": kept, "count": len(kept)})
    return bool(kept) and not any(test["outcome"] == "failed" for test in kept)


def add_up(tests, reports, needs, commit):
    """What is wrong with these reports: a list, empty when every test of every system ran or is excused."""
    ends = {name: needs.get(name, {}).get("result", "not there") for name in {*JOBS, *needs}}
    faults = [f"job {name}: {end}" for name, end in sorted(ends.items()) if end != "success"]
    faults += [f"{test}: cannot be imported" for test in tests if test.startswith("unittest.loader.")]
    ran = {"windows": {}, "linux": {}}
    for system, name in [*(("windows", part) for part in PARTS), ("linux", "linux")]:
        label = f"{system}-{name}"
        try:
            report = json.loads((Path(reports) / f"{label}.json").read_text(encoding="utf-8"))
            kept = [(one["id"], one["outcome"], one["reason"]) for one in report["tests"]]
            said = report["system"], report["part"], report["count"]
            if said != (system, name, len(kept)):
                raise ValueError(f"it says {said}")
            of = report["commit"]
        except (OSError, ValueError, KeyError, TypeError) as error:
            faults.append(f"{label}: no whole report ({type(error).__name__}: {error})")
            continue
        if of != commit:
            faults.append(f"{label}: a report of commit {of}, not of {commit}")
            continue
        for test, outcome, reason in kept:
            if test in ran[system]:
                faults.append(f"{test} on {system}: ran twice, in {ran[system][test]} and {label}")
            ran[system][test] = label
            if outcome == "skipped":
                if NOT_THERE.get(test) != reason:
                    faults.append(f"{test} in {label}: skipped, and NOT_THERE does not give that reason: {reason}")
            elif outcome != "ran":
                faults.append(f"{test} in {label}: {outcome}, {reason}")
            elif test in NOT_THERE:
                faults.append(f"{test} in {label}: ran, so what NOT_THERE says of it is old")
    for system, done in ran.items():
        wanted = expected(tests, system)
        faults += [f"{test} on {system}: no part ran it" for test in wanted if test not in done]
        faults += [f"{test} in {part}: not a test of {system}" for test, part in done.items() if test not in wanted]
    faults += [f"NOT_THERE names {test}, which is no test" for test in NOT_THERE if test not in tests]
    return faults


# The answer for a commit

class NotKnown(Exception):
    """GitHub has no whole answer yet."""


def gh(path):
    try:
        done = subprocess.run(["gh", "api", "repos/{owner}/{repo}/" + path], capture_output=True, text=True, encoding="utf-8",
                              cwd=ROOT, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise NotKnown(f"GitHub gave no answer ({type(error).__name__})") from None
    if done.returncode:
        raise NotKnown(f"GitHub gave no answer: {done.stderr.strip()[:200]}")
    try:
        return json.loads(done.stdout)
    except ValueError:
        raise NotKnown("GitHub gave half an answer") from None


def job_names(workflow):
    """The names that GitHub shows for the jobs of this workflow, one for each value of a matrix."""
    names = []
    for key, job in workflow["jobs"].items():
        name = job.get("name", key)
        matrix = job.get("strategy", {}).get("matrix", {})
        if len(matrix) > 1:
            raise Refused(f"job {key} has a matrix of more than one value")
        for variable, values in matrix.items() or [(None, [None])]:
            names += [re.sub(r"\$\{\{ *matrix\." + str(variable) + r" *\}\}", str(value), name) for value in values]
    return names


def answer(commit, wanted, ask=gh):
    """Refuse unless the newest run of this commit, in its newest attempt, is a success of every wanted job."""
    try:
        runs = ask(f"actions/workflows/{Path(WORKFLOW).name}/runs?head_sha={commit}&per_page=100")["workflow_runs"]
        if not runs:
            raise NotKnown(f"no run of {WORKFLOW} for {commit}")
        run = max(runs, key=lambda one: (one["created_at"], one["id"]))
        if run["head_sha"] != commit:
            raise Refused(f"GitHub answered with a run of {run['head_sha']}")
        url = run["html_url"]
        if run["status"] != "completed":
            raise NotKnown(f"{url} is still {run['status']}")
        listed = ask(f"actions/runs/{run['id']}/attempts/{run['run_attempt']}/jobs?per_page=100")
        jobs = {}
        for job in listed["jobs"]:
            if job["name"] in jobs:
                raise Refused(f"{url}: two jobs {job['name']}")
            jobs[job["name"]] = job["conclusion"]
        if len(jobs) != listed["total_count"]:
            raise NotKnown(f"{url}: {len(jobs)} of {listed['total_count']} jobs")
        faults = [] if run["conclusion"] == "success" else [f"the run ended with {run['conclusion']}"]
    except (KeyError, TypeError) as error:
        raise NotKnown(f"GitHub gave half an answer ({type(error).__name__}: {error})") from None
    faults += [f"job {name}: {jobs.get(name, 'not in the run')}" for name in wanted if jobs.get(name) != "success"]
    faults += [f"job {name}: {end}" for name, end in jobs.items() if name not in wanted and end != "success"]
    if faults:
        raise Refused("\n".join([url, *faults]))
    return url


def changed(commit, main="origin/main", folder=ROOT):
    """The files that decide what green means and that this commit has otherwise than main. On main there are none."""
    if git("merge-base", "--is-ancestor", commit, main, folder=folder, check=False).returncode == 0:
        return []
    names = git("-c", "core.quotePath=false", "diff", "--no-renames", "--name-only", main, commit, folder=folder).splitlines()
    return [name for name in names if not name.startswith(JUDGED) and not name.endswith(".md")]


def newest():
    """Learn what main is now."""
    try:
        done = subprocess.run(["git", "-C", str(ROOT), "fetch", "--quiet", "origin"], capture_output=True, text=True, timeout=120,
                              env={**os.environ, "GIT_TERMINAL_PROMPT": "0"})
    except (OSError, subprocess.TimeoutExpired) as error:
        raise NotKnown(f"main could not be fetched ({type(error).__name__})") from None
    if done.returncode:
        raise NotKnown(f"main could not be fetched: {done.stderr.strip()[:200]}")


def of(commit, read=False, folder=ROOT, ask=gh, main="origin/main"):
    """Whether this commit is green, by the jobs that main asks for."""
    import yaml
    commit = git("rev-parse", "--verify", "--end-of-options", f"{commit}^{{commit}}", folder=folder)
    others = changed(commit, main, folder)
    # On main the commit has the workflow that it ran with. Any other commit is held to the one of main.
    on_main = git("merge-base", "--is-ancestor", commit, main, folder=folder, check=False).returncode == 0
    workflow = yaml.safe_load(git("show", f"{commit if on_main else main}:{WORKFLOW}", folder=folder))
    url = answer(commit, job_names(workflow), ask)
    if others and not read:
        raise Refused("\n".join([f"{url} is green by its own rules: it changes what decides that. Read these, then say --read:",
                                 *others]))
    return url


def download(run, folder):
    done = subprocess.run(["gh", "run", "download", run, "--name", HANDED.name, "--dir", str(folder)], capture_output=True,
                          text=True, encoding="utf-8", cwd=ROOT, timeout=600)
    if done.returncode:
        raise NotKnown(f"GitHub did not give the build of run {run}: {done.stderr.strip()[:200]}")


def beside(folder):
    """The files of a folder that its manifest does not name."""
    try:
        named = {"manifest.json", *json.loads((folder / "manifest.json").read_text(encoding="utf-8"))["files"]}
    except (OSError, ValueError, KeyError, TypeError):
        named = {"manifest.json"}
    return sorted(name for path in folder.rglob("*") if path.is_symlink() or not path.is_dir()
                  if (name := path.relative_to(folder).as_posix()) not in named)


def handed(commit, out, read=False, folder=ROOT, judge=of, fetch=download):
    """Put what the green build of this commit gave its tests into the folder `out`, whole and compared, and say what it is.

    What was in `out` stays unless the new build is right."""
    commit = git("rev-parse", "--verify", "--end-of-options", f"{commit}^{{commit}}", folder=folder)
    url, out = judge(commit, read), Path(out)
    if out.exists() and not (out / "manifest.json").is_file():
        raise Refused(f"{out} is there and holds no build, so it is left alone")
    if out.exists() and (more := beside(out)):
        raise Refused(f"{out} holds more than a build, so it is left alone: {', '.join(more[:5])}")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix=out.name + "-") as made:
        new = Path(made) / "build"
        fetch(url.rsplit("/", 1)[1], new)
        verify(new, commit, json.loads(git("show", f"{commit}:sdk.json", folder=folder))["commit"])
        if out.exists():
            out.rename(Path(made) / "before")
        try:
            new.rename(out)
        except OSError:
            if (Path(made) / "before").exists():
                (Path(made) / "before").rename(out)
            raise
    return f"{commit}, {url}, SHA-256 {digest(out / 'Minesweeper.exe')}"


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("sdk", "tools", "sum"):
        commands.add_parser(name)
    for name in ("pack", "say"):
        commands.add_parser(name).add_argument("build", type=Path)
    commands.add_parser("part").add_argument("name", choices=[*PARTS, "linux"])
    for name in ("of", "handed"):
        one = commands.add_parser(name)
        one.add_argument("commit")
        one.add_argument("--read", action="store_true", help="a person has read what the commit changes of the rules")
    one.add_argument("folder", type=Path)
    args = parser.parse_args(arguments)
    try:
        if args.command == "sdk":
            print(f"Impossible SDK {fetch_sdk(pinned())}")
            tell("commit", pinned())
        elif args.command == "tools":
            print(f"copy of the SDK: {install_tools()}")
        elif args.command == "pack":
            say(args.build)
            pack(args.build)
        elif args.command == "say":
            say(args.build)
        elif args.command == "part":
            if (args.name == "linux") != (SYSTEM == "linux"):
                raise Refused(f"part {args.name} does not belong to {SYSTEM}")
            verify(HANDED, git("rev-parse", "HEAD"), pinned(), folders() if SYSTEM == "windows" else None)
            os.environ["IMPOSSIBLE_BUILD"] = str(HANDED)
            os.environ["IMPOSSIBLE_SDK_DIR"] = str(sdk_module("bootstrap").tools_root() / f"sdk-{pinned()}")
            if SYSTEM == "linux":
                os.environ["IMPOSSIBLE_APPEARANCE"] = str(HANDED / "appearance.txt")
            return 0 if run_part(args.name) else 1
        elif args.command == "sum":
            os.environ.setdefault("IMPOSSIBLE_BUILD", str(HANDED))  # some modules read it when they are imported
            tests = list(suites())
            faults = add_up(tests, REPORTS, json.loads(os.environ["NEEDS"]), git("rev-parse", "HEAD"))
            for path in sorted(REPORTS.glob("*.json")):
                try:
                    kept = json.loads(path.read_text(encoding="utf-8"))["tests"]
                    print(f"\n{path.stem}: {len(kept)} tests")
                    for test in kept:
                        print(f"  {test['outcome']:8}{test['seconds']:7.1f} s  {test['id']}  {test['reason']}")
                except (OSError, ValueError, KeyError, TypeError):
                    continue  # add_up has named it
            print(f"\n{len(tests)} tests: {len(expected(tests, 'windows'))} for Windows, "
                  f"{len(expected(tests, 'linux'))} for Linux")
            if faults:
                raise Refused("\n".join(faults))
        elif args.command == "handed":
            newest()
            print(handed(args.commit, args.folder, args.read))
        else:
            newest()
            print(f"green: {of(args.commit, args.read)}")
    except NotKnown as error:
        print(f"ci_tests: not known: {error}", file=sys.stderr)
        return 3
    except Refused as error:
        print("ci_tests: " + "\n  ".join(str(error).splitlines()), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    for output in (sys.stdout, sys.stderr):
        if isinstance(output, io.TextIOWrapper):
            output.reconfigure(encoding="utf-8", line_buffering=True)
    sys.exit(main())
