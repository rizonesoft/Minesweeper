"""README.md says what the program is. The kit of the SDK checks the parts that it writes, the files that are linked and the version
(tools/program_pages.py); this adds the headings, the texts of the pictures, the family, releases and the proof of each feature."""
import html
import json
import os
import platform
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
from measure_input import sdk_tools  # noqa: E402

BUILD = Path(os.environ.get("IMPOSSIBLE_BUILD") or ROOT / "build" / ("windows" if os.name == "nt" else "linux"))
sys.path.insert(0, str(sdk_tools(BUILD / "Minesweeper.exe")))
import program_pages  # noqa: E402

# What the README promises, and the line of a test that holds it. A new promise needs one.
PROOF = {
    "No guessing": ("tests/make_tests.c", ("CHECK(solve(&b,first));", "CHECK(!cells[first].mine && !cells[first].number);")),
    "Easy, Medium and Hard": ("tests/make_tests.c", ("for (int shape = 0; shape < 2; shape++) for (int level = EASY; level <= HARD; level++)",)),
    "Practice mode": ("tests/hint_tests.c", ('{L"undone",undone}', '{L"rules",rules}', "CHECK(g->board.state == LOST && !v->hint_open")),
    "Close it whenever": ("tests/test_window.py", ("# It ended with a hint open: the same game, at the height of before.",)),
    "Mouse, touch, pen": ("tests/play_tests.c", ("/* A pen flags with its button held",)),
    "Everything stays": ("tests/test_guide.py", ("Minesweeper is no longer built at tier 1",)),
}
RELEASE = re.compile(r"\breleased?s?\b|\bdownload|\binstaller\b|\bversion\s+\d|\bv\d+\.\d", re.I)


def anchor(heading):
    return re.sub(r"[^\w\- ]", "", heading.lower()).strip().replace(" ", "-")


def faults(root):
    root = Path(root)
    found = list(program_pages.check(root, pictures=False)[0])
    text = (root / "README.md").read_text(encoding="utf-8")
    page = json.loads((root / "app.json").read_text(encoding="utf-8"))
    for link in re.findall(r"\]\(([^)\s]+)\)", text):
        path, _, heading = link.partition("#")
        if heading and "://" not in link:
            target = root / path if path else root / "README.md"
            if target.is_file() and heading not in {anchor(h) for h in re.findall(r"^#+ (.+)$", target.read_text(encoding="utf-8"), re.M)}:
                found.append(f"README.md: {link} has no such heading")
    for picture in re.findall(r"<img\b[^>]*>", text):
        said = re.search(r'\balt="([^"]*)"', picture)
        if not said or len(html.unescape(said[1]).strip()) < 10:
            found.append(f"README.md: a picture says nothing to those who cannot see it: {picture[:60]}")
    if re.search(r"!\[\s*\]\(", text):
        found.append("README.md: a badge or picture has no text")
    public = {m["repository"] for m in program_pages.family() if m["repository"]}
    for name in sorted(set(re.findall(r"https://github\.com/rizonesoft/[\w-]+", text))):
        if name not in public:
            found.append(f"README.md: {name} is not a public program of the family")
    if page["version"] == "0.0.0":
        own = re.sub(r"<!-- page:(\w+) -->.*?<!-- /page:\1 -->", "", text, flags=re.S)
        for number, line in enumerate(own.splitlines(), 1):
            if claim := RELEASE.search(line):
                found.append(f"README.md: speaks of a release and there is none: {claim[0]!r} in line {number} of the words that are not the kit's")
    for promise in page["page"]["highlights"]:
        name = next((name for name in PROOF if promise.startswith(name)), None)
        if not name:
            found.append(f"app.json: no test is named for {promise!r}")
            continue
        path, lines = PROOF[name]
        there = (ROOT / path).read_text(encoding="utf-8")
        found += [f"app.json: {promise!r}: {path} does not check it any more: {line}" for line in lines if line not in there]
    return found


class Readme(unittest.TestCase):
    maxDiff = None

    def test_readme_says_what_is_so(self):
        self.assertEqual(faults(ROOT), [])

    @unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
    def test_pictures_are_what_the_program_draws(self):
        """A change of the look makes these old: tools/program_pages.py screenshots of the SDK takes them again."""
        self.assertEqual(program_pages.screenshots(ROOT, BUILD, look=True), [])

    def test_each_fault_is_named(self):
        cases = [
            ("README.md", "](docs/building.md)", "](docs/build.md)", "leads nowhere: docs/build.md"),
            ("README.md", "](docs/guide/files.md)", "](docs/guide/files.md#gone)", "docs/guide/files.md#gone has no such heading"),
            ("README.md", "](docs/guide/keys.md)", "](#gone)", "#gone has no such heading"),
            ("README.md", "## Where is the guide?\n", '## Where is the guide?\n\n<img src="identity/icon-64.png">\n', "says nothing to those who cannot see it"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n![](identity/icon-64.png)\n", "has no text"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nMinesweeper 1.2.3 has one.\n", "says Minesweeper 1.2.3, and app.json says 0.0.0"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n[Notes](https://github.com/rizonesoft/Secret)\n", "rizonesoft/Secret is not a public"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nThe first release is out.\n", "speaks of a release"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nDownload it here.\n", "speaks of a release"),
            ("README.md", "**Status: no release yet.**", "**Status: ready.**", "the part status is old"),
            ("app.json", "No guessing: every board", "Endless boards: every board", "no test is named for"),
        ]
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder) / "copy"
            for name in ("README.md", "app.json", "sdk.json", "LICENSE"):
                (copy / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ROOT / name, copy / name)
            for name in ("docs", "identity", "design", "todo", ".github"):
                shutil.copytree(ROOT / name, copy / name, ignore=shutil.ignore_patterns("reviews", "phase-runs"))
            self.assertEqual(faults(copy), [])
            for name, old, new, said in cases:
                with self.subTest(said=said):
                    before = (copy / name).read_text(encoding="utf-8")
                    self.assertEqual(before.count(old), 1, old)
                    (copy / name).write_text(before.replace(old, new), encoding="utf-8", newline="\n")
                    try:
                        self.assertTrue([f for f in faults(copy) if said in f], faults(copy))
                    finally:
                        (copy / name).write_text(before, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    unittest.main()
