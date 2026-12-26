"""Real capture-build combined README + screenshot drift repair test (runs on Windows rest and locally in WSL)."""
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


def _git(folder, *args):
    return subprocess.run(
        ["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@example.invalid",
         "-c", "commit.gpgsign=false", "-c", "core.autocrlf=false", *args],
        check=True, capture_output=True, text=True, encoding="utf-8",
    )


@unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
class DriftCapture(unittest.TestCase):
    def test_real_capture_repairs_combined_readme_and_screenshot_drift(self):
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
            for rel in ("README.md", "app.json", "sdk.json", "LICENSE", "CMakeLists.txt",
                        "todo/01-minesweeper/TODO-01-minesweeper.md", "design/SPEC.md"):
                (near / rel).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ROOT / rel, near / rel)
            for rel in ("docs", "identity", "src", "engine", "tests", "tools", ".github"):
                shutil.copytree(ROOT / rel, near / rel, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
            # Plant simultaneous stale screenshot AND stale README generated part.
            readme_orig = (near / "README.md").read_bytes()
            readme_stale = readme_orig.replace(b"<!-- page:status -->\n", b"<!-- page:status -->\nStale ", 1)
            self.assertNotEqual(readme_stale, readme_orig)
            (near / "README.md").write_bytes(readme_stale)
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
            _git(near, "commit", "-qm", "plant combined README and screenshot drift")
            _git(near, "remote", "add", "origin", str(far))
            _git(near, "push", "-q", "-u", "origin", "main")
            before_count = int(_git(far, "rev-list", "--count", "main").stdout.strip())
            # Provide the already-built capture executable in {out} so repair_pages runs real capture + real combined transaction.
            copy_build = [
                sys.executable, "-c",
                "import pathlib, shutil, sys; out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); "
                "shutil.copy2(sys.argv[2], out / 'Minesweeper-capture.exe')",
                "{out}", str(capture.resolve()),
            ]
            # Proof verifies BOTH regenerated README.md AND regenerated cleared-light.png exist inside the same transaction.
            proof_marker = tmp / "proof-ran.txt"
            proof_cmd = [
                sys.executable, "-c",
                "import pathlib, sys; "
                "readme = pathlib.Path('README.md').read_bytes(); "
                "shot = pathlib.Path('docs/screenshots/cleared-light.png').read_bytes(); "
                "assert b'Stale ' not in readme, 'README not repaired before proof'; "
                "assert shot == pathlib.Path(sys.argv[1]).read_bytes(), 'screenshot not repaired before proof'; "
                "pathlib.Path(sys.argv[2]).write_text('ok', encoding='utf-8')",
                str(ROOT / "docs/screenshots/cleared-light.png"),
                str(proof_marker),
            ]
            members = json.loads((sdk_dir / "site/family.json").read_text(encoding="utf-8"))["members"]
            with mock.patch.object(program_pages, "family", return_value=members):
                parts, shots = program_repair.repair_pages(
                    near, proof=proof_cmd, build_cmd=copy_build, expected_sdk=sdk_commit,
                )
            self.assertIn("status", parts)
            self.assertIn("cleared", shots)
            self.assertTrue(proof_marker.is_file(), "proof did not execute")
            # Both files updated in ONE single commit on origin.git.
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)
            changed_paths = set(_git(far, "diff-tree", "--no-commit-id", "--name-only", "-r", "main").stdout.splitlines())
            self.assertIn("README.md", changed_paths)
            self.assertIn("docs/screenshots/cleared-light.png", changed_paths)
            # Caller working tree remains completely untouched.
            self.assertEqual((near / "README.md").read_bytes(), readme_stale)
            self.assertEqual(stale_path.read_bytes(), other_bytes)
            repaired_readme = subprocess.run(
                ["git", "-C", str(far), "show", "main:README.md"], check=True, capture_output=True,
            ).stdout
            self.assertEqual(
                program_repair._outside_page_marks(repaired_readme),
                program_repair._outside_page_marks(readme_orig),
            )
            repaired_bytes = subprocess.run(
                ["git", "-C", str(far), "show", "main:docs/screenshots/cleared-light.png"],
                check=True, capture_output=True,
            ).stdout
            self.assertEqual(repaired_bytes, orig_bytes)
            # Second run is a clean no-op with 0 new commits.
            with mock.patch.object(program_pages, "family", return_value=members):
                parts2, shots2 = program_repair.repair_pages(
                    near, proof=proof_cmd, build_cmd=copy_build, expected_sdk=sdk_commit,
                )
            self.assertEqual((parts2, shots2), ([], []))
            self.assertEqual(int(_git(far, "rev-list", "--count", "main").stdout.strip()), before_count + 1)


if __name__ == "__main__":
    unittest.main()
