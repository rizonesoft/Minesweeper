"""Real capture-build screenshot drift repair test (runs on Windows rest and locally in WSL)."""
import json
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools")]
import readme_kit

BUILD = Path(os.environ.get("IMPOSSIBLE_BUILD") or ROOT / "build" / ("windows" if os.name == "nt" else "linux"))
YES = [sys.executable, "-c", ""]


def _git(folder, *args):
    return subprocess.run(
        ["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@example.invalid",
         "-c", "commit.gpgsign=false", "-c", "core.autocrlf=false", *args],
        check=True, capture_output=True, text=True, encoding="utf-8",
    )


@unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
class DriftCapture(unittest.TestCase):
    def test_real_capture_repairs_stale_screenshot_in_isolated_clone(self):
        capture = BUILD / "Minesweeper-capture.exe"
        self.assertTrue(capture.is_file(), f"missing {capture}")
        sys.dont_write_bytecode = True
        sdk_commit, sdk_dir = readme_kit.pinned_sdk()
        tools_dir = str(sdk_dir / "tools")
        if tools_dir not in sys.path:
            sys.path.insert(0, tools_dir)
        import program_pages
        import program_repair

        with tempfile.TemporaryDirectory(prefix="ms-drift-cap-", ignore_cleanup_errors=True) as tmp:
            tmp = Path(tmp)
            far = tmp / "origin.git"
            near = tmp / "program"
            subprocess.run(["git", "init", "-q", "--bare", "-b", "main", str(far)], check=True)
            subprocess.run(["git", "init", "-q", "-b", "main", str(near)], check=True)
            _git(near, "config", "core.autocrlf", "false")
            for rel in ("README.md", "app.json", "sdk.json", "LICENSE"):
                shutil.copy2(ROOT / rel, near / rel)
            for rel in ("docs", "identity"):
                shutil.copytree(ROOT / rel, near / rel, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
            # Replace one screenshot with a stale valid PNG (another theme picture) so staleness is guaranteed.
            stale_path = near / "docs/screenshots/cleared-light.png"
            orig_bytes = stale_path.read_bytes()
            other_bytes = (near / "docs/screenshots/cleared-dark.png").read_bytes()
            self.assertNotEqual(orig_bytes, other_bytes)
            stale_path.write_bytes(other_bytes)
            record_path = near / "docs/screenshots/made-from.json"
            record = json.loads(record_path.read_text(encoding="utf-8"))
            record["cleared"]["program"] = "0" * 64
            record_path.write_text(json.dumps(record, indent=1) + "\n", encoding="utf-8")
            _git(near, "add", "-A")
            _git(near, "commit", "-qm", "plant stale screenshot")
            _git(near, "remote", "add", "origin", str(far))
            _git(near, "push", "-q", "-u", "origin", "main")
            before_count = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            # Copy the already-built capture executable into {out} instead of spending minutes recompiling inside the unit test.
            copy_build = [
                sys.executable, "-c",
                "import pathlib, shutil, sys; out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); "
                "shutil.copy2(sys.argv[2], out / 'Minesweeper-capture.exe')",
                "{out}", str(capture.resolve()),
            ]
            # Validate only the real screenshot repair path and proof isolation without mutating the caller tree.
            members = json.loads((sdk_dir / "site/family.json").read_text(encoding="utf-8"))["members"]
            with mock.patch.object(program_pages, "family", return_value=members):
                written = program_repair.repair_screenshots(near, build_cmd=copy_build, proof=YES, expected_sdk=sdk_commit)
            self.assertIn("cleared", written)
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            # Caller working tree remains untouched.
            self.assertEqual(stale_path.read_bytes(), other_bytes)
            # Repaired remote screenshot matches original bytes exactly.
            repaired_bytes = subprocess.run(
                ["git", "-C", str(far), "show", "main:docs/screenshots/cleared-light.png"],
                check=True, capture_output=True,
            ).stdout
            self.assertEqual(repaired_bytes, orig_bytes)
            # Second run is a clean no-op with 0 new commits.
            with mock.patch.object(program_pages, "family", return_value=members):
                written2 = program_repair.repair_screenshots(near, build_cmd=copy_build, proof=YES, expected_sdk=sdk_commit)
            self.assertEqual(written2, [])
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)


if __name__ == "__main__":
    unittest.main()
