"""What docs/ says of the SDK is true of the one that sdk.json names. tests/test_guide.py holds the pages and needs no SDK."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import ci_tests

RECORD = ROOT / "tests/sdk_tiers.json"


def sdk_at(commit, **where):
    """The SDK at that commit, copied out of its history and compared with it file by file. No build folder has a say in which SDK this is."""
    if not where and not (ROOT.parent / "SDK/.git").exists():
        env_sdk = os.environ.get("IMPOSSIBLE_SDK_DIR")
        if env_sdk and (Path(env_sdk) / "abi/tiers.json").is_file() and commit == ci_tests.pinned():
            return Path(env_sdk)
    return ci_tests.sdk_module("app_build").sdk_at(commit, **where)


def record(commit, **where):
    """The libraries of each tier of the SDK at that commit, for tests/test_guide.py, which opens nothing outside this repository."""
    tiers = json.loads((sdk_at(commit, **where) / "abi/tiers.json").read_text(encoding="utf-8"))["tiers"]
    assert [tier["tier"] for tier in tiers] == list(range(len(tiers)))
    return {"commit": commit,
            "libraries": [sorted({name for key in ("functions", "resolved") for name in tier.get(key, {})}) for tier in tiers]}


class SdkFacts(unittest.TestCase):
    def test_the_record_is_what_the_sdk_says(self):
        """tests/test_guide.py holds what files.md says of a network to this record."""
        kept = json.loads(RECORD.read_text(encoding="utf-8"))
        self.assertEqual(kept, record(ci_tests.pinned()), "python3 tests/test_sdk_facts.py --write")
        self.assertIn("ws2_32.dll", kept["libraries"][4])  # the network has a tier of its own

    def test_the_record_is_of_the_commit_that_it_names(self):
        """After a move of the pin, neither a build folder, nor the variable, nor the files of the SDK's checkout may bring in an older SDK."""
        with tempfile.TemporaryDirectory() as folder:
            try:
                sdk, cache, commits = Path(folder, "SDK"), Path(folder, "cache"), []
                (sdk / "abi").mkdir(parents=True)
                ci_tests.git("init", "--quiet", folder=sdk)
                for library in ("winmm.dll", "ws2_32.dll"):
                    (sdk / "abi/tiers.json").write_text(json.dumps({"tiers": [{"tier": 0, "functions": {library: []}}]}), encoding="utf-8")
                    ci_tests.git("add", "-A", folder=sdk)
                    ci_tests.git("-c", "user.name=test", "-c", "user.email=test@example.invalid", "commit", "--quiet", "-m", library, folder=sdk)
                    commits.append(ci_tests.git("rev-parse", "HEAD", folder=sdk))
                ci_tests.git("checkout", "--quiet", "--detach", commits[0], folder=sdk)
                older = sdk_at(commits[0], sdk=sdk, cache=cache)
                (cache / "CMakeCache.txt").write_text(f"IMPOSSIBLE_SDK_DIR:PATH={older}\n", encoding="utf-8")
                with mock.patch.dict(os.environ, IMPOSSIBLE_SDK_DIR=str(older), IMPOSSIBLE_BUILD=str(cache)):
                    self.assertEqual(record(commits[1], sdk=sdk, cache=cache), {"commit": commits[1], "libraries": [["ws2_32.dll"]]})
                (older / "abi/tiers.json").write_text("{}", encoding="utf-8")
                with self.assertRaisesRegex(SystemExit, "is not the SDK at that commit"):
                    record(commits[0], sdk=sdk, cache=cache)
            finally:
                # app_build.sdk_at() holds sdk-<commit>.used open until process exit or give_back(), causing WinError 32 on Windows temp cleanup.
                ci_tests.sdk_module("app_build").give_back()

    def test_staged_sdk_without_git_uses_env_for_pinned_commit(self):
        """prove.py stages a non-git copy of the pinned SDK in IMPOSSIBLE_SDK_DIR."""
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder, "Minesweeper")
            staged = Path(folder, "staged-sdk")
            (staged / "abi").mkdir(parents=True)
            (staged / "abi/tiers.json").write_text("{}", encoding="utf-8")
            fake_build = mock.Mock(sdk_at=mock.Mock(return_value=Path(folder, "archive-sdk")))
            with mock.patch.dict(globals(), ROOT=root), \
                    mock.patch.object(ci_tests, "pinned", return_value="a" * 40), \
                    mock.patch.dict(os.environ, IMPOSSIBLE_SDK_DIR=str(staged)), \
                    mock.patch.object(ci_tests, "sdk_module", return_value=fake_build):
                self.assertEqual(sdk_at("a" * 40), staged)
                fake_build.sdk_at.assert_not_called()
                self.assertEqual(sdk_at("b" * 40), Path(folder, "archive-sdk"))
                fake_build.sdk_at.assert_called_once_with("b" * 40)

    def test_the_build_takes_its_options(self):
        """docs/building.md builds with tools/app_build.py of the SDK, a folder and --no-test."""
        done = subprocess.run([sys.executable, "-B", sdk_at(ci_tests.pinned()) / "tools/app_build.py", "--help"], capture_output=True, text=True, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("--no-test", done.stdout.split("options:")[0])
        self.assertIn("program", done.stdout.split("options:")[0])


if __name__ == "__main__":
    if sys.argv[1:] == ["--write"]:
        part = RECORD.with_suffix(".part")
        part.write_text(json.dumps(record(ci_tests.pinned()), indent=2) + "\n", encoding="utf-8")
        os.replace(part, RECORD)
    else:
        unittest.main()
