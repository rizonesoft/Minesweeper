"""What docs/ says of the SDK is true of the one that the program is built with. tests/test_guide.py holds the pages and needs no SDK."""
import copy
import json
import os
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools

# What tiers 0 to 3 of the SDK may use. None of these has a function for a network.
LIBRARIES = {"kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "winmm.dll", "oleaut32.dll", "uiautomationcore.dll"}


def beyond(tiers):
    """What the first four tiers have besides, so that docs/guide/files.md has to be looked at again."""
    return [f"tier {tier['tier']} has {name}" for tier in tiers[:4]
            for name in sorted({name for key in ("functions", "resolved") for name in tier.get(key, {})} - LIBRARIES)]


class SdkFacts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tools = sdk_tools(Path(os.environ.get("IMPOSSIBLE_BUILD", "build")) / "Minesweeper.exe")

    def test_the_program_can_use_no_network(self):
        tiers = json.loads((self.tools.parent / "abi/tiers.json").read_text(encoding="utf-8"))["tiers"]
        self.assertEqual([tier["tier"] for tier in tiers[:5]], [0, 1, 2, 3, 4])
        self.assertEqual(beyond(tiers), [])
        self.assertIn("ws2_32.dll", tiers[4]["functions"])  # the network has a tier of its own
        planted = copy.deepcopy(tiers)
        planted[3]["functions"]["ws2_32.dll"] = ["connect"]
        self.assertEqual(beyond(planted), ["tier 3 has ws2_32.dll"])

    def test_the_build_takes_its_options(self):
        """docs/building.md builds with tools/app_build.py of the SDK, a folder and --no-test."""
        done = subprocess.run([sys.executable, self.tools / "app_build.py", "--help"], capture_output=True, text=True, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn("--no-test", done.stdout.split("options:")[0])
        self.assertIn("program", done.stdout.split("options:")[0])


if __name__ == "__main__":
    unittest.main()
