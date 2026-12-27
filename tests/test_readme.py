"""README.md says what the program is. The kit of the SDK checks the parts that it writes, the files that are linked and the version
(tools/program_pages.py); this adds the headings, the texts of the pictures, the family, releases and the proof of each feature."""
import ast
import hashlib
import html
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]
import readme_kit  # noqa: E402
from measure_input import sdk_tools  # noqa: E402

BUILD = Path(os.environ.get("IMPOSSIBLE_BUILD") or ROOT / "build" / ("windows" if os.name == "nt" else "linux"))
program_pages = None  # of the SDK, which is not there when the tests are only listed

REPOSITORY = "https://github.com/rizonesoft/Minesweeper"
C23 = "[![C23](https://img.shields.io/badge/C23-freestanding-262D3A)](https://github.com/rizonesoft/ImpossibleSDK/blob/main/include/impossible/base.h)"
# Each promise of the README, word for word, with what holds it: a test, the program that it runs, and lines of the source of its checks.
# A promise with other words has to be looked at again.
PROOF = {
    "No guessing: every board can be solved by reasoning alone, and the first square you open is never a mine.": [
        ("test_engine.Engine.test_engine", "engine-tests", "tests/make_tests.c",
         ("CHECK(solve(&b,first));", "CHECK(!cells[first].mine && !cells[first].number);"))],
    "Easy, Medium and Hard, each with square or hexagon tiles.": [
        ("test_engine.Engine.test_engine", "engine-tests", "tests/make_tests.c",
         ("for (int shape = 0; shape < 2; shape++) for (int level = EASY; level <= HARD; level++) {",))],
    "Practice mode shows a square that can be decided now, says why, and takes moves back, even the one that hit a mine.": [
        ("test_window.Window.test_hints", "hint-tests", "tests/hint_tests.c",
         ('{L"walk",walk}, {L"rules",rules}, {L"refusals",refusals}, {L"full",full}, {L"undone",undone}, {L"keys",keys},', "CHECK(!draw() && g->board.state == (won ? CLEARED : LOST) && v->message && control(REVERSE));"))],
    "Close it whenever you like: the game waits as you left it.": [
        ("test_window.Window.test_chosen_sizes", None, "tests/test_window.py", ("self.assertEqual(practice(), (1, 1, 1))",)),
        ("test_window.Window.test_session", "session-tests", "tests/session_tests.c", ("CHECK(g->board.paused && g->board.state == PLAYING);",))],
    "Mouse, touch, pen or keyboard alone, with light, dark and contrast themes.": [
        ("test_window.Window.test_play", "play-tests", "tests/play_tests.c",
         ("CHECK(v.game.cells[2].mark == (held ? FLAG : NONE) && v.game.cells[2].open == !held);",
          "im_event down = point(0,d ? IM_TOUCH_DOWN : IM_POINTER_DOWN,d,100);",
          "window.event(&window,&(im_event){.kind=IM_KEY_DOWN,.key=40,.mods=IM_MOD_SHIFT});")),
        ("test_window.Window.test_square_board", "board-view-tests", "tests/board_view_tests.c", ("CHECK(!contrast());",)),
        ("test_window.Window.test_settings", "settings-tests", "tests/settings_tests.c",
         ("static const im_window_theme_mode modes[] = {IM_WINDOW_THEME_AUTO,IM_WINDOW_THEME_LIGHT,IM_WINDOW_THEME_DARK};",))],
    "Everything stays on your computer: the program has no function for a network.": [
        ("test_guide.GuideTest.test_guide_says_what_the_program_does", None, "tests/test_guide.py",
         ("""if not re.search(r"^impossible_add_program\\(Minesweeper WINDOW TIER 3 ", self.read("CMakeLists.txt"), re.M):""",))],
}
# What the README says is missing, and the section that brings it. The words go when that one is finished.
MISSING = {
    24: "- A larger view of the board. Until then, raise the scale of the display in Windows.",
    25: "- A screen reader is not told what is on the board.",
}
# Each picture: words of the scene, how many squares it has, and words of its text for those who cannot see it.
SCENES = {
    "medium": ({"Medium", "034", "064", "Playing"}, 195, ("Medium", "15 by 13", "34 mines", "64 seconds")),
    "hexagon-tiles": ({"Easy", "014", "027", "Playing"}, 100, ("Easy", "hexagon tiles", "six neighbours")),
    "practice-hint": ({"Hint (H)", "Open them", "This 2 already has all its mines, so its other neighbours are safe."}, 100,
                      ("Practice mode", "the 2 beside them already has all its mines")),
    "cleared": ({"Cleared", "000", "Cleared in 00:42.", "Your best Easy time is 00:38.", "New game"}, 100, ("finished Easy game", "all 14 mines are flagged")),
    "statistics": ({"Statistics", "Games played", "Current streak", "Longest streak", "Average Easy time"}, 100,
                   ("statistics", "games played", "longest streak", "average Easy time")),
    "settings": ({"Settings", "App theme", "Question marks", "Show the timer", "Sounds", "Animations"}, 100,
                 ("settings", "theme", "question marks", "timer", "sounds", "animations")),
}
RELEASE = re.compile(r"\breleased?s?\b|\bdownload|\binstaller\b|\bversion\s+\d|\bv\d+\.\d", re.I)


def anchor(heading):
    return re.sub(r"[^\w\- ]", "", heading.lower()).strip().replace(" ", "-")


def faults(root):
    root = Path(root)
    found = list(program_pages.check(root, pictures=False)[0])
    text = (root / "README.md").read_text(encoding="utf-8")
    page = json.loads((root / "app.json").read_text(encoding="utf-8"))
    # [words](link), [words](<link>) and [words](link "title"), and [words]: link on a line of its own
    for link in re.findall(r"\]\(\s*<?([^)\s>]+)", text) + re.findall(r"^ {0,3}\[[^\]]+\]:\s*<?([^\s>]+)", text, re.M):
        path, _, heading = link.partition("#")
        if "://" not in link:
            target = root / path if path else root / "README.md"
            if not target.exists():
                found.append(f"README.md: a link leads nowhere: {link}")
            elif heading and heading not in {anchor(h) for h in re.findall(r"^#+ (.+)$", target.read_text(encoding="utf-8"), re.M)}:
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
    if page["page"].get("repository") != REPOSITORY:
        found.append(f"app.json: repository is not {REPOSITORY}")
    if C23 not in re.sub(r"<!-- page:(\w+) -->.*?<!-- /page:\1 -->", "", text, flags=re.S):
        found.append("README.md: the badge of C23 is missing or leads elsewhere")
    shots = {shot["name"]: shot["alt"] for shot in page["page"]["screenshots"]}
    if set(shots) != set(SCENES):
        found.append(f"app.json: the pictures are not {', '.join(SCENES)}")
    for name in sorted(set(shots) & set(SCENES)):
        found += [f"app.json: the text of {name} does not say {words!r}" for words in SCENES[name][2] if words not in shots[name]]
    if set(page["page"]["highlights"]) != set(PROOF):
        found.append("app.json: the highlights and what is proven of them differ")
    rows = dict(re.findall(r"^\| (\d+) \| §\d+ \|.*\| \[(.)\] \|$", (root / "todo/01-minesweeper/TODO-01-minesweeper.md").read_text(encoding="utf-8"), re.M))
    for number, words in MISSING.items():
        if (words in text.splitlines()) != (rows.get(str(number)) == " "):
            found.append(f"README.md: {words!r} has to stand there as long as §{number} is open, and no longer")
    return found


def unproven(proof, root=ROOT):
    """What is wrong with the tests that are named for the promises."""
    found, targets = [], (root / "CMakeLists.txt").read_text(encoding="utf-8")
    for promise, holders in proof.items():
        if not holders:
            found.append(f"{promise!r}: nothing proves it")
        for test, program, source, lines in holders:
            module, group, name = test.split(".")
            script = (root / f"tests/{module}.py").read_text(encoding="utf-8")
            body = [ast.get_source_segment(script, function) for one in ast.parse(script).body if isinstance(one, ast.ClassDef) and one.name == group
                    for function in one.body if isinstance(function, ast.FunctionDef) and function.name == name]
            if not body:
                found.append(f"{promise!r}: {test} is no test")
                continue
            if program and (f"{program}.exe" not in body[0] or not re.search(rf"^impossible_add_program\({program} [^\n]*{re.escape(source)}", targets, re.M)):
                found.append(f"{promise!r}: {test} does not run {source}")
            there = (root / source).read_text(encoding="utf-8")
            if source.endswith(".c"):
                there = re.sub(r"/\*.*?\*/|//[^\n]*", "", there, flags=re.S)
            there = {line.strip() for line in there.splitlines()}  # whole lines, so none that is part of another or in a comment
            found += [f"{promise!r}: {source} does not check it any more: {line}" for line in lines if line not in there]
    return found


class Readme(unittest.TestCase):
    maxDiff = None

    @classmethod
    def setUpClass(cls):
        global program_pages
        # The copy of the SDK stays as its commit has it, or the next build refuses it.
        cls.addClassCleanup(setattr, sys, "dont_write_bytecode", sys.dont_write_bytecode)
        sys.dont_write_bytecode = True
        tools_dir = str(sdk_tools(BUILD / "Minesweeper.exe"))
        cls.addClassCleanup(lambda saved=sys.path[:]: sys.path.__setitem__(slice(None), saved))
        sys.path.insert(0, tools_dir)
        import program_pages
        import program_site
        cls.program_site = program_site
        sys.path.remove(tools_dir)

    def test_readme_says_what_is_so(self):
        self.assertEqual(faults(ROOT), [])

    def test_each_promise_has_its_test(self):
        self.assertEqual(unproven(PROOF), [])
        promise, holders = next(iter(PROOF.items()))
        test, program, source, lines = holders[0]
        for holder, said in ((("test_engine.Engine.test_gone", program, source, lines), "is no test"),
                             (("test_engine.Gone.test_engine", program, source, lines), "is no test"),
                             ((test, program, source, ("CHECK(solve(&b,first))",)), "does not check it any more"),
                             (("test_window.Window.test_hints", program, source, lines), "does not run"),
                             ((test, program, "tests/hint_tests.c", lines), "does not run"),
                             ((test, program, source, ("CHECK(gone);",)), "does not check it any more")):
            with self.subTest(said=said):
                self.assertTrue([fault for fault in unproven({promise: [holder]}) if said in fault])
        self.assertTrue(unproven({promise: []}))

    def test_the_copy_of_the_sdk_stays_as_it_is(self):
        """In a process of its own with a copy of the tools: this one has read them already."""
        with tempfile.TemporaryDirectory() as folder:
            tools = Path(folder, "SDK/tools")
            shutil.copytree(sdk_tools(BUILD / "Minesweeper.exe").parent, tools.parent, ignore=shutil.ignore_patterns("__pycache__", "node_modules", ".git"))
            code = ("import sys, unittest; sys.path.insert(0, 'tests'); import test_readme; test_readme.sdk_tools = lambda _: sys.argv[1]\n"
                    "sys.exit(not unittest.TextTestRunner().run(unittest.TestSuite([test_readme.Readme('test_readme_says_what_is_so')])).wasSuccessful())")
            done = subprocess.run([sys.executable, "-c", code, str(tools)], cwd=ROOT, env={**os.environ, "PYTHONDONTWRITEBYTECODE": ""}, capture_output=True, text=True, timeout=60)
            self.assertEqual((done.returncode, [*tools.parent.rglob("__pycache__")]), (0, []), done.stderr[-2000:])

    def test_the_kit_is_the_one_of_the_pin(self):
        with tempfile.TemporaryDirectory() as folder:
            root, sdk = Path(folder, "program"), Path(folder, "SDK")
            root.mkdir()
            with self.assertRaisesRegex(SystemExit, "Impossible SDK is not in"):
                readme_kit.kit(root, sdk)
            (sdk / "tools").mkdir(parents=True)
            (sdk / "tools/app_build.py").write_text("")
            build = mock.Mock(pinned=lambda program: f"pin of {program.name}", sdk_at=lambda commit, beside: Path(beside, commit))
            with mock.patch.dict(sys.modules, app_build=build), mock.patch.object(sys, "path", sys.path[:]):
                self.assertEqual(readme_kit.kit(root, sdk), sdk / "pin of program/tools/program_pages.py")

    def test_the_kit_uses_staged_sdk_when_no_git_checkout_is_beside(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder, "program")
            missing_sdk = Path(folder, "SDK")
            staged = Path(folder, "staged")
            root.mkdir()
            (root / "sdk.json").write_text(json.dumps({"commit": "a" * 40}) + "\n", encoding="utf-8")
            (staged / "tools").mkdir(parents=True)
            (staged / "tools/app_build.py").write_text(
                "def pinned(program):\n    return 'a' * 40\n"
                "def sdk_at(commit, sdk):\n    raise AssertionError('should not invoke git archive')\n",
                encoding="utf-8",
            )
            (staged / "tools/program_pages.py").write_text("", encoding="utf-8")
            saved_app_build = sys.modules.pop("app_build", None)
            try:
                with mock.patch.object(readme_kit, "SDK", missing_sdk), \
                        mock.patch.dict(os.environ, IMPOSSIBLE_SDK_DIR=str(staged)), \
                        mock.patch.object(sys, "path", sys.path[:]):
                    self.assertEqual(readme_kit.pinned_sdk(root), ("a" * 40, staged))
                    self.assertEqual(readme_kit.kit(root), staged / "tools/program_pages.py")
            finally:
                sys.modules.pop("app_build", None)
                if saved_app_build is not None:
                    sys.modules["app_build"] = saved_app_build
            (missing_sdk / ".git").mkdir(parents=True)
            (missing_sdk / "tools").mkdir(parents=True)
            (missing_sdk / "tools/app_build.py").write_text("", encoding="utf-8")
            archive_sdk = Path(folder, "archive-sdk")
            build = mock.Mock(pinned=lambda program: "a" * 40, sdk_at=mock.Mock(return_value=archive_sdk))
            with mock.patch.object(readme_kit, "SDK", missing_sdk), \
                    mock.patch.dict(os.environ, IMPOSSIBLE_SDK_DIR=str(staged)), \
                    mock.patch.dict(sys.modules, app_build=build), \
                    mock.patch.object(sys, "path", sys.path[:]):
                self.assertEqual(readme_kit.pinned_sdk(root), ("a" * 40, archive_sdk))
                build.sdk_at.assert_called_once_with("a" * 40, missing_sdk)

    def test_what_github_says(self):
        """The words of the About box: right, other ones, and no answer."""
        fact = program_pages.facts(ROOT)
        said = {"description": fact["line"], "homepage": fact["address"] or "", "topics": fact["topics"]}
        self.assertEqual(program_pages.about(fact, lambda *_, **__: (200, json.dumps(said).encode())), ([], []))
        for name, other in (("description", "Another"), ("topics", ["another"]), ("homepage", "https://example.com")):
            old, unknown = program_pages.about(fact, lambda *_, **__: (200, json.dumps({**said, name: other}).encode()))
            self.assertTrue(len(old) == 1 and name in old[0] and not unknown, old)
        old, unknown = program_pages.about(fact, lambda *_, **__: (0, b""))
        self.assertTrue(not old and "no answer" in unknown[0])

    def test_pictures_that_are_made_again(self):
        """With a drawing that never changes: what a stop, a full disk or a held file leaves is told, and making them again repairs it."""
        def take(_capture, name, theme, scale=program_pages.SCALE, **_):
            return (ROOT / program_pages.SHOTS / f"{name}-{theme}.png").read_bytes()

        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder)
            shutil.copy2(ROOT / "app.json", copy)
            shutil.copy2(ROOT / "README.md", copy)
            shutil.copytree(ROOT / program_pages.SHOTS, copy / program_pages.SHOTS)
            (copy / "built").mkdir()
            (copy / "built/Minesweeper-capture.exe").write_bytes(b"another build")
            words, record = (copy / "README.md").read_bytes(), copy / program_pages.SHOTS / "made-from.json"
            right = {path.name: path.read_bytes() for path in record.parent.glob("*.png")}
            self.assertEqual(len(right), 12)

            def made(**how):
                return program_pages.screenshots(copy, copy / "built", **how)

            with mock.patch.object(program_pages, "_take", take), mock.patch.object(program_pages, "_obeyed", lambda *_: []), \
                    mock.patch.object(program_pages.png_look, "fault", lambda _: None):  # test_pictures_are_what_the_program_draws looks at them
                self.assertEqual(set(made()), set(SCENES))  # every picture is right and the record is of another build
                self.assertEqual(made(look=True), [])
                with mock.patch.object(program_pages.os, "replace", side_effect=PermissionError("held")), self.assertRaises(PermissionError):
                    made(write=True)
                self.assertEqual({path.name: path.read_bytes() for path in record.parent.iterdir() if path.suffix == ".png"}, right)
                self.assertEqual(len(list(record.parent.iterdir())), 13)  # nothing half written stays
                made(write=True)
                self.assertEqual(made(), [])
                short = record.parent / "medium-dark.png"
                short.write_bytes(right[short.name][:1000])
                self.assertEqual((made(), made(look=True)), (["medium"], ["medium"]))
                short.unlink()
                self.assertEqual(made(look=True), ["medium"])
                before, whole = record.read_bytes(), os.replace

                def stopped(old, new):
                    if Path(new) == record:
                        raise OSError("no space left")
                    whole(old, new)

                with mock.patch.object(program_pages.os, "replace", stopped), self.assertRaises(OSError):
                    made(write=True)
                self.assertEqual((record.read_bytes(), short.read_bytes()), (before, right[short.name]))
                record.unlink()
                self.assertEqual(set(made()), set(SCENES))
                made(write=True)
                self.assertEqual((made(), record.read_bytes()), ([], before))
                self.assertEqual({path.name: path.read_bytes() for path in record.parent.glob("*.png")}, right)
                # The look changed and the disk is full after five of the twelve pictures: the four scenes that are still old are told.
                redrawn = lambda *of, **kw: take(*of, **kw) + b"another look"
                left = 5

                def full(old, new):
                    nonlocal left
                    if not left:
                        raise OSError("no space left")
                    left -= 1
                    whole(old, new)

                (copy / "built/Minesweeper-capture.exe").write_bytes(b"a build with another look")
                with mock.patch.object(program_pages, "_take", redrawn):
                    with mock.patch.object(program_pages.os, "replace", full), self.assertRaises(OSError):
                        made(write=True)
                    changed = {path.name for path in record.parent.glob("*.png") if path.read_bytes() != right[path.name]}
                    self.assertEqual((len(changed), record.read_bytes()), (5, before))
                    self.assertEqual(set(made(look=True)), {name for name in SCENES if not {f"{name}-dark.png", f"{name}-light.png"} <= changed})
                    self.assertEqual(len(made(look=True)), 4)
                    made(write=True)
                    self.assertEqual(made(), [])
                    self.assertEqual({path.name: path.read_bytes() for path in record.parent.glob("*.png")},
                                     {name: picture + b"another look" for name, picture in right.items()})
            self.assertEqual((copy / "README.md").read_bytes(), words)

    @unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
    def test_scenes_are_what_their_texts_say(self):
        with tempfile.TemporaryDirectory(prefix="minesweeper-scenes-", ignore_cleanup_errors=True) as folder:
            folder = Path(folder)

            def draw(name, *scale, theme="light"):
                out = folder / "".join([name, theme, *scale])
                out.mkdir()
                ran = program_pages.private_desktop.run([str(BUILD / "Minesweeper-capture.exe"), "--design-state", name, "--theme", theme, *scale,
                                                         "--out", program_pages.private_desktop._wsl_to_win(out)], capture_output=True, timeout=60)
                return ran.returncode, out

            for name, (words, squares, _) in SCENES.items():
                for theme in ("light", "dark"):
                    with self.subTest(scene=name, theme=theme):
                        code, out = draw(name, theme=theme)
                        self.assertEqual(code, 0)
                        items = json.loads((out / "layout.json").read_text(encoding="utf-8"))[name]["items"]
                        self.assertLessEqual(words, {item.get("text") or item["name"] for item in items})
                        self.assertEqual(sum(item["name"].startswith("Row ") for item in items), squares)
            plain, once, twice = (folder / "mediumlight" / "medium-light.png", draw("medium", "--scale", "100")[1] / "medium-light.png",
                                  draw("medium", "--scale", "200")[1] / "medium-light.png")
            self.assertEqual(plain.read_bytes(), once.read_bytes())
            size = [struct.unpack(">II", path.read_bytes()[16:24]) for path in (once, twice)]
            self.assertEqual(size[1], (2*size[0][0], 2*size[0][1]))
            self.assertEqual(draw("medium", "--scale", "150")[0], 2)
            self.assertEqual(draw("medium", "--scal", "200")[0], 2)

    @unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
    def test_pictures_are_what_the_program_draws(self):
        self.assertEqual(program_pages.screenshots(ROOT, BUILD, look=True), [], "these are old: python3 tools/readme_kit.py screenshots takes them again")

    @unittest.skipUnless(os.name == "nt" or "microsoft" in platform.release().lower(), "needs Windows, directly or through WSL")
    def test_two_runs_give_the_same_pictures(self):
        """Every picture is drawn twice by the program, without a look at the record, and both are the one in the README."""
        capture = (BUILD / "Minesweeper-capture.exe").resolve()
        with ThreadPoolExecutor(2) as pool:
            drawn = {(name, theme): [pool.submit(program_pages._take, capture, name, theme) for _ in range(2)] for name in SCENES for theme in ("light", "dark")}
            for (name, theme), runs in drawn.items():
                with self.subTest(scene=name, theme=theme):
                    shown = (ROOT / program_pages.SHOTS / f"{name}-{theme}.png").read_bytes()
                    self.assertEqual([hashlib.sha256(run.result()).hexdigest() for run in runs], [hashlib.sha256(shown).hexdigest()] * 2)

    def test_each_fault_is_named(self):
        cases = [
            ("README.md", "](docs/building.md)", "](docs/build.md)", "leads nowhere: docs/build.md"),
            ("README.md", "](docs/guide/files.md)", "](docs/guide/files.md#gone)", "docs/guide/files.md#gone has no such heading"),
            ("README.md", "](docs/guide/keys.md)", "](#gone)", "#gone has no such heading"),
            ("README.md", "](docs/guide/files.md)", '](docs/guide/files.md#gone "Guide")', "docs/guide/files.md#gone has no such heading"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n[Bad][bad]\n\n[bad]: docs/guide/files.md#gone\n", "docs/guide/files.md#gone has no such heading"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n[Bad][bad]\n\n[bad]: docs/gone.md\n", "leads nowhere: docs/gone.md"),
            ("README.md", "## Where is the guide?\n", '## Where is the guide?\n\n<img src="identity/icon-64.png">\n', "says nothing to those who cannot see it"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n![](identity/icon-64.png)\n", "has no text"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nMinesweeper 1.2.3 has one.\n", "says Minesweeper 1.2.3, and app.json says 0.0.0"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\n[Notes](https://github.com/rizonesoft/Secret)\n", "rizonesoft/Secret is not a public"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nThe first release is out.\n", "speaks of a release"),
            ("README.md", "## Where is the guide?\n", "## Where is the guide?\n\nDownload it here.\n", "speaks of a release"),
            ("README.md", "**Status: no release yet.**", "**Status: ready.**", "the part status is old"),
            ("app.json", "No guessing: every board", "Endless boards: every board", "the highlights and what is proven of them differ"),
            ("README.md", "badge/C23-", "badge/C99-", "the badge of C23 is missing"),
            ("README.md", "blob/main/include/impossible/base.h", "blob/main/README.md", "the badge of C23 is missing"),
            ("README.md", "- A screen reader is not told what is on the board.\n", "", "as long as §25 is open"),
            ("todo/01-minesweeper/TODO-01-minesweeper.md", "| 25 | §25 | Screen reader | §13, §15, §18, §20, §19, §17, §16 | [ ] |", "| 25 | §25 | Screen reader | §13, §15, §18, §20, §19, §17, §16 | [x] |", "as long as §25 is open"),
            ("app.json", '"repository": "https://github.com/rizonesoft/Minesweeper"', '"repository": null', "repository is not"),
            ("app.json", '"name": "cleared"', '"name": "paused"', "the pictures are not"),
            ("app.json", "A Medium game in play", "An Easy game in play", "the text of medium does not say 'Medium'"),
        ]
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder) / "copy"
            for name in ("README.md", "app.json", "sdk.json", "LICENSE"):
                (copy / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ROOT / name, copy / name)
            for name in ("docs", "identity", "design", "todo", ".github", "src", "tests", "tools"):
                shutil.copytree(ROOT / name, copy / name, ignore=shutil.ignore_patterns("reviews", "phase-runs", "__pycache__"))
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

    def test_the_website(self):
        import program_site
        files = program_pages.site(ROOT)
        page = json.loads((ROOT / "app.json").read_text(encoding="utf-8"))
        # Home page opens with real medium board pictures byte-for-byte equal to docs/screenshots, with zero moving hero.
        home = files["index.html"]
        self.assertIn('img/medium-light.png', home)
        self.assertIn('img/medium-dark.png', home)
        self.assertEqual(files["img/medium-light.png"], (ROOT / "docs/screenshots/medium-light.png").read_bytes())
        self.assertEqual(files["img/medium-dark.png"], (ROOT / "docs/screenshots/medium-dark.png").read_bytes())
        self.assertIn(html.escape(page["page"]["screenshots"][0]["alt"]), home)
        self.assertIsNone(re.search(r"<video\b|<canvas\b|\.gif\b", home, re.I))
        # Direct route to local build instructions.
        self.assertIn('href="docs/building.html"', home)
        self.assertIn('href="building.html"', files["docs/start.html"])
        # Independent expected-page inventory from docs/guide/*.md and docs/building.md, plus explicit required set.
        guide_stems = sorted(p.stem for p in (ROOT / "docs/guide").glob("*.md"))
        required_pages = {"index.html", "404.html", "docs/index.html", "docs/building.html", "docs/start.html", "docs/playing.html", "docs/keys.html", "docs/settings.html", "docs/files.html", "docs/accessibility.html"}
        expected_pages = {"index.html", "404.html", "docs/index.html", "docs/building.html", *(f"docs/{stem}.html" for stem in guide_stems)}
        self.assertEqual(expected_pages, required_pages)
        actual_pages = {name for name in files if name.endswith(".html")}
        self.assertEqual(actual_pages, expected_pages)
        self.assertIn("docs/search.json", files)
        self.assertIn("site.json", files)
        head = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
        manifest = json.loads(files["site.json"])
        self.assertEqual(manifest["commit"], head)
        self.assertEqual(set(manifest["files"].keys()), set(files.keys()) - {"site.json"})
        for name, digest in manifest["files"].items():
            raw = files[name] if isinstance(files[name], bytes) else files[name].encode("utf-8")
            self.assertEqual(hashlib.sha256(raw).hexdigest(), digest, name)
        self.assertIn(f'/commit/{head[:7]}"><code>{head[:7]}</code></a>', home)
        self.assertIn("Published from", home)
        self.assertEqual(files["social.png"], (ROOT / "identity/social-preview.png").read_bytes())
        sitemap = files["sitemap.xml"]
        locs = re.findall(r"<loc>([^<]+)</loc>", sitemap)
        self.assertEqual(len(locs), len(set(locs)))
        for name in sorted(expected_pages - {"404.html"}):
            rel = "" if name == "index.html" else "docs/" if name == "docs/index.html" else name
            self.assertIn(f"https://minesweeper.impossibleos.co/{rel}", locs)
        # Building page includes real commands from docs/building.md.
        building_html = files["docs/building.html"]
        self.assertIn("app_build.py", building_html)
        self.assertIn("readme_kit.py", building_html)
        # Contributed SDK accessibility/search/theme features present on built site.
        self.assertIn('id="q-status"', home)
        self.assertIn('aria-live="polite"', home)
        self.assertIn('aria-keyshortcuts="/ Control+k Meta+k"', home)
        self.assertIn('id="results-box"', home)
        listbox = re.search(r'<ul[^>]*id="results"[^>]*>.*?</ul>', home, re.S)
        self.assertIsNotNone(listbox)
        self.assertNotIn('id="q-retry"', listbox[0])
        self.assertIn('id="q-retry"', home)
        self.assertIn("delete document.documentElement.dataset.theme", home)
        app_js = files["app.js"]
        for needle in ("AbortController", "localStorage.removeItem('im-theme')", "e.ctrlKey || e.metaKey", "Searching documentation..."):
            self.assertIn(needle, app_js)
        # Ensure output writes cleanly through program_site.write.
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder, "site")
            program_site.write(files, out)
            self.assertTrue((out / "docs/building.html").is_file())

    def test_site_workflow_guards(self):
        import textwrap
        import yaml
        wf = yaml.safe_load((ROOT / ".github/workflows/site.yml").read_text(encoding="utf-8"))
        triggers = wf.get("on", wf.get(True))
        self.assertNotIn("pull_request", triggers)
        self.assertEqual(triggers["push"], {"branches": ["main"]})
        repair = wf["jobs"]["repair"]
        look = wf["jobs"]["look"]
        site = wf["jobs"]["site"]
        self.assertEqual(repair["if"], "github.event_name != 'push'")
        self.assertEqual(repair["with"]["check"], "python tools/readme_kit.py guide")
        self.assertEqual(look["needs"], "repair")
        self.assertEqual(look["if"], "${{ !failure() && !cancelled() }}")
        self.assertEqual(look["runs-on"], "ubuntu-latest")
        self.assertEqual(look["timeout-minutes"], 35)
        self.assertEqual(look["permissions"], {"contents": "read", "actions": "read"})
        self.assertEqual(look["outputs"]["commit"], "${{ steps.check.outputs.commit }}")
        for step in look["steps"]:
            if "uses" in step:
                self.assertRegex(step["uses"], r"^[\w.-]+/[\w.-]+@[0-9a-f]{40}$")
        check_step = next(s for s in look["steps"] if s.get("id") == "check")
        self.assertIn("python3 tools/readme_kit.py check --no-pictures", check_step["run"])
        self.assertIn("python3 -m unittest tests.test_guide tests.test_drift", check_step["run"])
        self.assertIn('python3 tools/ci_tests.py of "$COMMIT"', check_step["run"])
        self.assertIn('if [ "$require_build" -eq 1 ]', check_step["run"])
        self.assertIn('github-actions[bot]', check_step["run"])
        self.assertEqual(site["needs"], "look")
        self.assertEqual(site["if"], "${{ !cancelled() && needs.look.result == 'success' }}")
        self.assertEqual(site["with"]["commit"], "${{ needs.look.outputs.commit }}")
        # Exercise the pinned SDK program-site.yml PASSED and git ls-remote CHECKED guards in a temp git repo.
        sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
        reusable = (sdk_dir / ".github/workflows/program-site.yml").read_text(encoding="utf-8")
        build_py = textwrap.dedent(reusable.split("        env:\n          PASSED: ${{ inputs.commit }}\n        run: |\n          python3 - <<'PY'\n")[1].split("\n          PY\n")[0])
        deploy_sh = textwrap.dedent(reusable.split("        id: newest\n")[1].split("        run: |\n")[1].split("\n      - id: deployment\n")[0])
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            git = lambda *args: subprocess.run(["git", "-C", str(folder), "-c", "user.name=t", "-c", "user.email=t@e", *args], check=True, capture_output=True, text=True).stdout.strip()
            git("init", "-q", "-b", "main")
            prog = folder / "program"
            prog.mkdir()
            (prog / "app.json").write_text(json.dumps({"page": {"address": "https://minesweeper.impossibleos.co/"}}), encoding="utf-8")
            (prog / "sdk.json").write_text(json.dumps({"commit": "a" * 40}), encoding="utf-8")
            git("add", "-A")
            git("commit", "-qm", "one")
            first = git("rev-parse", "HEAD")
            # Subprocess checks use program/.git when standalone; create a tiny git repo inside program.
            pgit = lambda *args: subprocess.run(["git", "-C", str(prog), "-c", "user.name=t", "-c", "user.email=t@e", *args], check=True, capture_output=True, text=True).stdout.strip()
            pgit("init", "-q", "-b", "main")
            pgit("add", "-A")
            pgit("commit", "-qm", "prog")
            phead = pgit("rev-parse", "HEAD")
            for passed, want_addr in ((phead, "https://minesweeper.impossibleos.co/"), ("b" * 40, "")):
                out = folder / "gh_out"
                out.write_text("", encoding="utf-8")
                subprocess.run([sys.executable, "-c", build_py], cwd=folder, env={**os.environ, "PASSED": passed, "GITHUB_OUTPUT": str(out)}, check=True, capture_output=True)
                self.assertIn(f"address={want_addr}\n", out.read_text(encoding="utf-8"))
            if os.name != "nt":
                out = folder / "dep_out"
                out.write_text("", encoding="utf-8")
                r_match = subprocess.run(["bash", "-eo", "pipefail", "-c", deploy_sh], env={**os.environ, "CHECKED": first, "REPOSITORY": str(folder), "GITHUB_OUTPUT": str(out)}, capture_output=True)
                self.assertEqual((r_match.returncode, out.read_text(encoding="utf-8")), (0, "is=yes\n"))
                git("commit", "-q", "--allow-empty", "-m", "newer")
                out.write_text("", encoding="utf-8")
                r_moved = subprocess.run(["bash", "-eo", "pipefail", "-c", deploy_sh], env={**os.environ, "CHECKED": first, "REPOSITORY": str(folder), "GITHUB_OUTPUT": str(out)}, capture_output=True)
                self.assertEqual((r_moved.returncode, out.read_text(encoding="utf-8")), (0, ""))
                out.write_text("", encoding="utf-8")
                r_down = subprocess.run(["bash", "-eo", "pipefail", "-c", deploy_sh], env={**os.environ, "CHECKED": first, "REPOSITORY": str(folder / "none"), "GITHUB_OUTPUT": str(out)}, capture_output=True)
                self.assertNotEqual(r_down.returncode, 0)

    def test_readme_kit_wrapper_guards(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            # External --out rejected by both site --out --audit and site --out.
            outside = folder / "outside-site"
            for argv in (["site", "--out", str(outside), "--audit"], ["site", "--out", str(outside)]):
                with self.subTest(argv=argv), self.assertRaises(SystemExit) as raised:
                    readme_kit.main(argv)
                self.assertIn("outside", str(raised.exception).lower() + "") if isinstance(raised.exception.code, str) else self.assertNotEqual(raised.exception.code, 0)
            self.assertFalse(outside.exists())
            # Surplus audit argument rejected.
            with self.assertRaises(SystemExit) as raised:
                readme_kit.main(["audit", str(folder / "a"), str(folder / "b")])
            self.assertIn("usage:", str(raised.exception))
            # Pinned a11y package version mismatch and missing package rejected.
            fake_sdk = folder / "fake-sdk"
            (fake_sdk / "tools/site/a11y").mkdir(parents=True)
            (fake_sdk / "tools/site/a11y/audit.mjs").write_text("", encoding="utf-8")
            (fake_sdk / "tools/site/a11y/package.json").write_text(json.dumps({"dependencies": {"axe-core": "4.13.0"}}), encoding="utf-8")
            nm = folder / "sdk-checkout/tools/site/a11y/node_modules"
            (nm / "axe-core").mkdir(parents=True)
            (nm / "axe-core/package.json").write_text(json.dumps({"version": "4.12.0"}), encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "requires 4.13.0"):
                readme_kit.run_audit(fake_sdk, folder, sdk=folder / "sdk-checkout")
            (nm / "axe-core/package.json").unlink()
            with self.assertRaisesRegex(SystemExit, "missing"):
                readme_kit.run_audit(fake_sdk, folder, sdk=folder / "sdk-checkout")
            # site --out --audit --links accepted and calls program_pages.outward.
            sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
            target = ROOT / "build" / "test-site-links-tmp"
            if target.exists():
                shutil.rmtree(target)
            try:
                with mock.patch.object(readme_kit, "run_audit", return_value=0), \
                        mock.patch.object(program_pages, "outward", return_value=([], [])) as outward_mock, \
                        self.assertRaises(SystemExit) as raised:
                    readme_kit.main(["site", "--out", str(target), "--audit", "--links"])
                self.assertEqual(raised.exception.code, 0)
                outward_mock.assert_called_once()
            finally:
                if target.exists():
                    shutil.rmtree(target)
                prev = target.parent / f".{target.name}.prev"
                lock = target.parent / f".{target.name}.lock"
                if prev.exists():
                    shutil.rmtree(prev)
                if lock.exists():
                    lock.unlink()

    @unittest.skipIf(os.name == "nt", "Windows makes a link only for an administrator")
    def test_site_symlink_refusal_via_wrapper(self):
        sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            real = folder / "real"
            real.mkdir()
            link = folder / "link-out"
            os.symlink(real, link)
            code = readme_kit.build_and_audit(ROOT, sdk_dir, "a" * 40, link, boundary=folder)
            self.assertEqual(code, 1)
            self.assertEqual(list(real.iterdir()), [])

    def test_site_failure_modes_and_local_recovery(self):
        import http.server
        import threading
        import program_site

        def snapshot(root):
            return {p.relative_to(root).as_posix(): p.read_bytes() for p in sorted(root.rglob("*")) if p.is_file()}

        # Unreadable family.json raises NotLooked.
        with mock.patch.object(program_pages, "family", side_effect=program_pages.NotLooked("unreadable")):
            with self.assertRaises(program_pages.NotLooked):
                program_pages.site(ROOT)
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            # Missing screenshot fails loudly.
            copy = folder / "prog"
            for name in ("README.md", "app.json", "sdk.json", "LICENSE"):
                (copy / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(ROOT / name, copy / name)
            for name in ("docs", "identity"):
                shutil.copytree(ROOT / name, copy / name)
            (copy / "docs/screenshots/medium-dark.png").unlink()
            with self.assertRaises(program_pages.PageError):
                program_pages.site(copy)
            # Non-site output folder is refused and left intact.
            non_site = folder / "not-a-site"
            non_site.mkdir()
            (non_site / "keep.txt").write_text("do not touch", encoding="utf-8")
            with self.assertRaisesRegex(program_site.SiteError, "something else"):
                program_site.write(program_pages.site(ROOT), non_site)
            self.assertEqual((non_site / "keep.txt").read_text(encoding="utf-8"), "do not touch")
            # Mixed directory containing sitemap.xml, index.html, and foreign keep.txt is refused and preserved intact.
            mixed = folder / "mixed-site"
            mixed.mkdir()
            (mixed / "sitemap.xml").write_text("<urlset><loc>https://minesweeper.impossibleos.co/</loc></urlset>", encoding="utf-8")
            (mixed / "index.html").write_text("<html>prior</html>", encoding="utf-8")
            (mixed / "keep.txt").write_text("keep me", encoding="utf-8")
            mixed_before = snapshot(mixed)
            with self.assertRaisesRegex(program_site.SiteError, "something else"):
                program_site.write(program_pages.site(ROOT), mixed)
            self.assertEqual(snapshot(mixed), mixed_before)
            # Out-of-boundary output refused.
            with self.assertRaisesRegex(program_site.SiteError, "outside"):
                program_site.write(program_pages.site(ROOT), folder / "outside", boundary=copy)
            # Distinguishable previous site is preserved byte-for-byte across the full tree when audit fails.
            out = folder / "site"
            files = program_pages.site(ROOT)
            program_site.write(files, out)
            (out / "index.html").write_text((out / "index.html").read_text(encoding="utf-8") + "<!-- prior -->", encoding="utf-8")
            (out / "docs/start.html").write_text((out / "docs/start.html").read_text(encoding="utf-8") + "<!-- prior-start -->", encoding="utf-8")
            before = snapshot(out)
            sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
            with mock.patch.object(readme_kit, "run_audit", return_value=1):
                code = readme_kit.build_and_audit(ROOT, sdk_dir, "a" * 40, out, boundary=folder)
            self.assertEqual(code, 1)
            self.assertEqual(snapshot(out), before)
            # Interrupted write (disk full during staging) leaves full previous site intact.
            with mock.patch.object(Path, "write_bytes", side_effect=OSError(28, "No space left")), self.assertRaises(OSError):
                readme_kit.build_and_audit(ROOT, sdk_dir, "a" * 40, out, boundary=folder)
            self.assertEqual(snapshot(out), before)
            # Sharing violation during promote() keeps backup intact and recover() restores full previous site.
            backup = program_site._backup_of(out)
            real_rename = Path.rename

            def fail_swap(path, to):
                if Path(path) == backup or (Path(to) == out and Path(path) != backup):
                    raise PermissionError(13, "sharing violation")
                return real_rename(path, to)
            with mock.patch.object(readme_kit, "run_audit", return_value=0), \
                    mock.patch.object(Path, "rename", fail_swap), \
                    self.assertRaises(PermissionError):
                readme_kit.build_and_audit(ROOT, sdk_dir, "a" * 40, out, boundary=folder)
            self.assertTrue(backup.exists())
            self.assertTrue(program_site.recover(out, expected_origin="<loc>https://minesweeper.impossibleos.co/"))
            self.assertEqual(snapshot(out), before)
            # Unrelated backup alongside unrelated out is refused leaving both intact.
            unrelated = folder / "unrelated"
            unrelated.mkdir()
            (unrelated / "keep.txt").write_text("user data", encoding="utf-8")
            unrelated_prev = program_site._backup_of(unrelated)
            unrelated_prev.mkdir()
            (unrelated_prev / "prev.txt").write_text("manual backup", encoding="utf-8")
            with self.assertRaisesRegex(program_site.SiteError, "does not belong"):
                program_site.recover(unrelated, expected_origin="<loc>https://minesweeper.impossibleos.co/")
            self.assertEqual((unrelated / "keep.txt").read_text(encoding="utf-8"), "user data")
            self.assertEqual((unrelated_prev / "prev.txt").read_text(encoding="utf-8"), "manual backup")
            # Real planted audit fault tested in test_planted_audit_fault_via_wrapper.
            # Local HTTP server post-publish drill via pinned live.py same: clean -> 0, 1-byte mutation -> 3, restore -> 0, unreachable -> 1.
            served = folder / "served"
            shutil.copytree(out, served)
            live_script = sdk_dir / "tools/site/live.py"

            class Handler(http.server.SimpleHTTPRequestHandler):
                def __init__(self, *args, **kwargs):
                    super().__init__(*args, directory=str(served), **kwargs)

                def log_message(self, *args):
                    pass

                def do_GET(self):
                    if self.path.startswith("/nothing-is-here-"):
                        data = (served / "404.html").read_bytes()
                        self.send_response(404)
                        self.send_header("Content-Length", str(len(data)))
                        self.end_headers()
                        self.wfile.write(data)
                        return
                    super().do_GET()

            server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            base_url = f"http://127.0.0.1:{server.server_address[1]}"
            try:
                r_ok = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
                self.assertEqual(r_ok.returncode, 0, r_ok.stderr)
                idx = served / "index.html"
                orig = idx.read_bytes()
                idx.write_bytes(orig + b" ")
                r_mut = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
                self.assertEqual(r_mut.returncode, 3, r_mut.stderr)
                self.assertIn("index.html", r_mut.stderr)
                idx.write_bytes(orig)
                r_fix = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
                self.assertEqual(r_fix.returncode, 0, r_fix.stderr)
            finally:
                server.shutdown()
                server.server_close()
            # Unreachable host exits 1.
            r_down = subprocess.run([sys.executable, "-B", str(live_script), "same", str(out), "--base", base_url], capture_output=True, text=True)
            self.assertEqual(r_down.returncode, 1, r_down.stderr)

    def test_planted_audit_fault_via_wrapper(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            fake_sdk = folder / "fake-sdk"
            a11y = fake_sdk / "tools/site/a11y"
            a11y.mkdir(parents=True)
            (a11y / "package.json").write_text(json.dumps({"dependencies": {"axe-core": "4.13.0"}}), encoding="utf-8")
            (a11y / "audit.mjs").write_text(
                "import fs from 'node:fs';\n"
                "import path from 'node:path';\n"
                "const html = fs.readFileSync(path.join(process.argv[2], 'index.html'), 'utf8');\n"
                "if (!html.includes('class=\"copy\"')) {\n"
                "  console.error('index.html: missing class=\"copy\"');\n"
                "  process.exit(1);\n"
                "}\n",
                encoding="utf-8",
            )
            fake_checkout = folder / "fake-checkout"
            axe_dir = fake_checkout / "tools/site/a11y/node_modules/axe-core"
            axe_dir.mkdir(parents=True)
            (axe_dir / "package.json").write_text(json.dumps({"version": "4.13.0"}), encoding="utf-8")
            out = folder / "site"
            self.program_site.write(program_pages.site(ROOT), out)
            self.assertEqual(readme_kit.run_audit(fake_sdk, out, commit="a" * 40, sdk=fake_checkout), 0)
            idx_bad = out / "index.html"
            idx_bad.write_text(idx_bad.read_text(encoding="utf-8").replace('class="copy"', 'class="nocopy"'), encoding="utf-8")
            self.assertNotEqual(readme_kit.run_audit(fake_sdk, out, commit="a" * 40, sdk=fake_checkout), 0)
            # build_and_audit calls run_audit cleanly without mutating sys.path.
            sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
            saved_path = sys.path[:]
            built = folder / "built-site"
            with mock.patch.object(readme_kit, "run_audit", return_value=0) as audit_mock:
                code = readme_kit.build_and_audit(ROOT, sdk_dir, "a" * 40, built, sdk=fake_checkout, boundary=folder)
            self.assertEqual(code, 0)
            audit_mock.assert_called_once()
            self.assertEqual(sys.path, saved_path)

    @unittest.skipUnless(
        (readme_kit.SDK / "tools/site/a11y/node_modules").is_dir(),
        "`build.yml` does not install the Node packages of `tools/site/a11y`; `site.yml` audits the site",
    )
    def test_production_audit_rejects_planted_fault(self):
        """Runs the pinned production audit.mjs against a mutated site (missing Copy button) and proves prior output stays byte-for-byte intact."""
        sdk_dir = sdk_tools(BUILD / "Minesweeper.exe").parent
        commit = json.loads((ROOT / "sdk.json").read_text(encoding="utf-8"))["commit"]
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder, "site")
            good_files = program_pages.site(ROOT)
            self.program_site.write(good_files, out)
            (out / "index.html").write_text((out / "index.html").read_text(encoding="utf-8") + "<!-- prior-prod -->", encoding="utf-8")
            (out / "docs/start.html").write_text((out / "docs/start.html").read_text(encoding="utf-8") + "<!-- prior-prod-start -->", encoding="utf-8")
            before = {p.relative_to(out).as_posix(): p.read_bytes() for p in sorted(out.rglob("*")) if p.is_file()}
            bad_files = dict(good_files)
            bad_files["index.html"] = bad_files["index.html"].replace('class="copy"', 'class="nocopy"')
            self.assertNotEqual(bad_files["index.html"], good_files["index.html"])
            with mock.patch.object(program_pages, "site", return_value=bad_files):
                code = readme_kit.build_and_audit(ROOT, sdk_dir, commit, out, boundary=Path(folder))
            self.assertNotEqual(code, 0)
            after = {p.relative_to(out).as_posix(): p.read_bytes() for p in sorted(out.rglob("*")) if p.is_file()}
            self.assertEqual(after, before)


if __name__ == "__main__":
    unittest.main()
