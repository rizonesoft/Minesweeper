"""What docs/ says of the SDK is true of the one that the program is built with. tests/test_guide.py holds the pages and needs no SDK."""
import json
import os
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools

RECORD = ROOT / "tests/sdk_tiers.json"


def record(tools):
    """The libraries of each tier of the SDK, for tests/test_guide.py, which opens nothing outside this repository."""
    tiers = json.loads((tools.parent / "abi/tiers.json").read_text(encoding="utf-8"))["tiers"]
    assert [tier["tier"] for tier in tiers] == list(range(len(tiers)))
    return {"commit": json.loads((ROOT / "sdk.json").read_text(encoding="utf-8"))["commit"],
            "libraries": [sorted({name for key in ("functions", "resolved") for name in tier.get(key, {})}) for tier in tiers]}


def tools():
    return sdk_tools(Path(os.environ.get("IMPOSSIBLE_BUILD", "build")) / "Minesweeper.exe")


class SdkFacts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tools = tools()

    def test_the_record_is_what_the_sdk_says(self):
        """tests/test_guide.py holds what files.md says of a network to this record."""
        kept = json.loads(RECORD.read_text(encoding="utf-8"))
        self.assertEqual(kept, record(self.tools), "python3 tests/test_sdk_facts.py --write")
        self.assertIn("ws2_32.dll", kept["libraries"][4])  # the network has a tier of its own

    def test_the_build_takes_its_options(self):
        """docs/building.md builds with tools/app_build.py of the SDK, a folder and --no-test."""
        done = subprocess.run([sys.executable, self.tools / "app_build.py", "--help"], capture_output=True, text=True, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("--no-test", done.stdout.split("options:")[0])
        self.assertIn("program", done.stdout.split("options:")[0])


if __name__ == "__main__":
    if sys.argv[1:] == ["--write"]:
        part = RECORD.with_suffix(".part")
        part.write_text(json.dumps(record(tools()), indent=2) + "\n", encoding="utf-8")
        os.replace(part, RECORD)
    else:
        unittest.main()
