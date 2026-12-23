"""docs/guide and docs/building.md say what the program does.

Each row and sentence below stands in its page word for word, and each names the line of the program that does it. What acts on a key,
a label, a notice or a first value is read from the sources, so that a new one cannot be left out.
"""
import getpass
import os
import re
import shutil
import socket
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GUIDE = ("README", "playing", "keys", "settings", "files", "accessibility")
KEY_SOURCES = ("play", "menus", "window", "dialog", "session", "settings")
NAMES = {"ENTER": "Enter", "ALT": "Alt", "ESCAPE": "Escape", "SPACE": "Space", "PAGE_UP": "Page Up", "PAGE_DOWN": "Page Down", "END": "End",
         "HOME": "Home", "LEFT": "Left", "UP": "Up", "RIGHT": "Right", "DOWN": "Down", "F2": "F2", "F10": "F10", "TAB": "Tab",
         "27": "Escape", "9": "Tab"}
ORDER = ("PAGE_UP", "PAGE_DOWN", "END", "HOME", "LEFT", "UP", "RIGHT", "DOWN")
MENU_KEYS = ("Up", "Down", "Home", "End", "Enter", "Space", "Escape", "A letter")  # the SDK's menu acts on them

# keys, when, what, source, the line that does it, test program, its part, what that part has to hold
KEYS = {
    "Everywhere": [
        ("F2", "", "Starts a new game on the same board, without asking.",
         "play", "if (k == F2)", "play", "focus_repeat",
         r'else if \(k == 113\) CHECK'),
        ("P", "", "Pauses the game and goes on with it.",
         "play", "if (k == 'P')", "play", "paused_game",
         r"press\('P'\)"),
        ("Tab", "", "Goes to the next control.",
         "window", "event->key == 9", "play", "paused_game",
         r'press\(9\)'),
        ("Shift+Tab", "", "Goes to the control before.",
         "window", "event->mods & IM_MOD_SHIFT ? -1 : 1", "play", "finish",
         r'\.key=9,\.mods=IM_MOD_SHIFT'),
        ("Space, Enter", "on a button", "Presses it when the key is let go.",
         "play", "v->action_key = k;", "play", "controls",
         r'press\(32\);\n    CHECK\(v\.flag_mode\);\n    press\(13\);'),
        ("F", "off the board", "Turns flag mode on and off. A click or a tap then flags.",
         "play", "act(v,v->focus == GRID ? GRID : FLAGS", "play", "controls",
         r"press\('F'\);\n    CHECK\(v\.flag_mode\);"),
        ("H", "in practice", "Shows a hint.",
         "play", "if (k == 'H' && !event->mods && v->game.practice", "hint", "keys",
         r"press\('H'\)"),
        ("Escape", "a hint is open", "Closes the hint.",
         "play", "if (k == ESCAPE && v->hint_open", "hint", "refusals",
         r'press\(ESCAPE\)'),
        ("Ctrl+Z", "in practice", "Takes the last move back.",
         "play", "if (k == 'Z' && event->mods == IM_MOD_CTRL)", "hint", "keys",
         r"chord_key\('Z',IM_MOD_CTRL"),
        ("Alt, F10", "pressed alone", "Goes to the first row of the window, and back to where you were.",
         "play", "bool alone = !(event->mods & (IM_MOD_CTRL|IM_MOD_SHIFT)) && (k == ALT || (k == F10 && !event->mods));", "menu", "keyboard",
         r'taps\[\] = \{ALT,F10\}'),
    ],
    "In the first row": [
        ("Left, Right", "", "Goes between the level and More.",
         "play", "v->focus = v->focus == LEVEL ? MORE : LEVEL;", "menu", "keyboard",
         r'press\(RIGHT\);\n        CHECK\(v->focus == MORE\)'),
        ("Down", "", "Opens the menu.",
         "play", "if (!repeat) menu_open(v,v->focus);", "menu", "keyboard",
         r'opens\[i\] == DOWN'),
        ("Escape", "you came with Alt or F10", "Goes back to where you were.",
         "play", "if (k == ESCAPE && v->bar)", "menu", "keyboard",
         r'press\(i \? ESCAPE : taps\[i\]\)'),
    ],
    "On the board": [
        ("Left, Right, Up, Down", "", "Goes to the next square that way.",
         "play", "if (key == UP && i >= w) return i-w;", "play", "controls",
         r'press\(37\); press\(38\)'),
        ("Shift+Up, Shift+Down", "on hexagons", "Goes to the other of the two squares above or below.",
         "play", "hex_arrow(w,b->count,i,directions[key-LEFT],shift)", "play", "controls",
         r'\.key=40,\.mods=IM_MOD_SHIFT'),
        ("Home, End", "", "Goes to the first or last square of the row.",
         "play", "case HOME: return i-x;", "play", "controls",
         r'press\(35\);[\s\S]*press\(36\)'),
        ("Page Up, Page Down", "", "Goes to the top or bottom square of the column.",
         "play", "case PAGE_UP: return x;", "play", "controls",
         r'press\(34\);[\s\S]*press\(33\)'),
        ("Space", "", "Opens the square.",
         "play", "else v->gesture = OPEN;", "reading", "ways",
         r'press\(SPACE\)'),
        ("Enter", "", "Opens the square. On an open number it opens the neighbours.",
         "play", "if (k == ENTER && v->focus == GRID && v->game.cells[v->tile_focus].open)", "reading", "ways",
         r'press\(ENTER\)'),
        ("F", "", "Goes from flag to question mark to empty.",
         "play", "v->tile_focus,MARK);", "play", "mark_cycles",
         r"press\('F'\)"),
    ],
    "In menus": [
        ("Up, Down", "", "Goes to the entry above or below.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         r'press\(DOWN\);\n    CHECK\(focused\(\"Easy\"\)\)'),
        ("Home, End", "", "Goes to the first or last entry.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         r'press\(END\)'),
        ("Enter, Space", "", "Chooses the entry.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         r'key\(ENTER,false\);\n    CHECK\(!v->menu\.open'),
        ("Left, Right", "", "Goes to the other menu.",
         "menus", "Control other = v->menu_button == LEVEL ? MORE : LEVEL", "menu", "keyboard",
         r'press\(LEFT\);\n    CHECK\(focused\(\"Practice mode\"\)'),
        ("Escape, Alt, F10", "", "Closes the menu.",
         "menus", "event->key == F10) input.key = IM_VK_MENU;", "menu", "keyboard",
         r'key\(F10,true\) && !v->menu\.open'),
        ("A letter", "", "Goes to the next entry that begins with it.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         r"letter\('m'\) && focused"),
    ],
    "In dialogs": [
        ("Tab", "", "Goes to the next control of the dialog.",
         "settings", "if (key == TAB && !(event->mods & IM_INPUT_MOD_CTRL))", "settings", "opened",
         r'press\(TAB\)'),
        ("Shift+Tab", "", "Goes to the control before.",
         "settings", "event->mods & IM_INPUT_MOD_SHIFT ? COUNT : 1", "settings", "opened",
         r'combined\(TAB,IM_MOD_SHIFT,true\)'),
        ("Enter, Space", "", "Presses the button or turns the switch.",
         "settings", "(key != ENTER && key != SPACE)", "settings", "turned",
         r'press\(device == SPACED \? SPACE : ENTER\)'),
        ("Alt+Down", "on the theme", "Opens the list of themes.",
         "dialog", "event->key == DOWN && event->mods & IM_MOD_ALT && v->focus == THEME", "settings", "listed",
         r'list\(way\)'),
        ("Up, Down", "", "Scrolls the text by a line.",
         "dialog", "event->key == PAGE_UP || event->key == UP ? -step : step", "reading", "scrolled",
         r'roll\(way,down\)'),
        ("Page Up, Page Down", "", "Scrolls the text by a page.",
         "dialog", "event->key == PAGE_UP || event->key == PAGE_DOWN ? page : PX(LINE)", "reading", "scrolled",
         r'roll\(way,down\)'),
        ("Escape", "", "Closes the dialog, as Cancel or Close does.",
         "dialog", "im_content_dialog_input(d,&input,false)", "menu", "question",
         r'press\(ESCAPE\)'),
    ],
    "In a notice about saving": [
        ("Tab, Shift+Tab", "", "Goes between its buttons.",
         "window", "event->key == 9", "session", "failures",
         r'press\(9\)'),
        ("Enter, Space", "", "Presses the button.",
         "play", "if (v->notice && k != SPACE && k != ENTER) return false;", "session", "failures",
         r'press\(13\);\n    CHECK\(!session\.confirming'),
        ("Escape", "the notice has Play on or Go back", "Does what that button does.",
         "session", "if (s->confirming) choose(w,ACCEPT);", "session", "failures",
         r'press\(27\)'),
    ],
}
POINTER = [
    ("Left click", "", "Opens a covered square.",
     "play", "v->gesture = v->flag_mode ? MARK : OPEN;", "reading", "ways",
     r'tap\(way \? TOUCH : MOUSE,x,y\)'),
    ("Right click", "", "Goes from flag to question mark to empty.",
     "play", "if (event->mouse_button == IM_MOUSE_BUTTON_SECONDARY) v->gesture = MARK;", "play", "right_click",
     r'mark == \(i\+1\)%\(2\+q\)'),
    ("Double click, middle click, left and right together", "on an open number", "Opens the neighbours when as many flags touch the number as it says.",
     "play", "else if (event->mouse_button == IM_MOUSE_BUTTON_MIDDLE ||", "play", "chords",
     r'around\(route,true\)'),
    ("Wheel", "over the text of a dialog", "Scrolls it.",
     "dialog", "input.kind == IM_INPUT_POINTER_WHEEL", "reading", "scrolled",
     r'IM_POINTER_WHEEL'),
    ("Tap", "", "Opens a covered square.",
     "play", "v->gesture = v->flag_mode ? MARK : OPEN;", "reading", "ways",
     r'tap\(way \? TOUCH : MOUSE,x,y\)'),
    ("Long press", "finger or pen, 470 ms", "Goes from flag to question mark to empty.",
     "play", "HOLD_MS = 470", "play", "holds",
     r'click\(2,d,470\)'),
    ("Pen with its button held", "", "Goes from flag to question mark to empty.",
     "play", "(event->pen_flags & IM_PEN_FLAG_BARREL)) v->gesture = MARK;", "play", "holds",
     r'IM_PEN_FLAG_BARREL'),
    ("Letting go on another square", "", "Does nothing.",
     "play", "over == v->held && (over != GRID || tile == v->tile_held)", "play", "outside_release",
     r'e\.x = -1'),
]
# notice, what happened, buttons and what each does, what Escape does; each text of the program in it is read from src/session.c
NOTICES = [
    ("Game not saved", "The last move could not be written. The reason stands below.",
     "**Retry** tries again. **Close** asks once more and then ends the program. **Play on** goes on with the game."),
    ("Save unconfirmed", "The move was written, but what the program then read back was not the same.",
     "**Retry** tries again. **Close** asks once more and then ends the program. **Play on** goes on with the game."),
    ("Close without retrying?", "You chose Close while moves are not saved.",
     "**Go back** returns to the notice before. **Close anyway** ends the program without the moves since the last save."),
    ("Cannot open this game", "The saved game is there and cannot be read now. It stays as it is.",
     "**Retry** or **Check again** reads it again. **Close** ends the program."),
    ("Damaged save", "The saved game was not whole. It was set aside, and a fresh game began.",
     "**Continue** goes on."),
]
# claim, test program, its part, and what in that part checks the claim
ACCESS = [
    ("Menus open, move, choose and close with the keyboard alone.", "menu", "keyboard", r"press\(DOWN\)"),
    ("A practice game can be finished with the keyboard alone.", "hint", "walk", r"step\(i%4\)"),
    ("The square that has the keyboard shows a ring.", "board-view", "focus_pixels", r"im_stroke_argb"),
    ("In a contrast theme the lines of the squares have the colours that Windows gives.", "board-view", "contrast", r"IM_CONTRAST"),
    ("In a contrast theme the ring of a hint has the highlight colour of Windows, on hexagons too.", "hex-view", "contrast", r"IM_SLOT_COLOR_HIGHLIGHT"),
    ("Squares do not fade when Windows has its animations off.", "motion", "followed", r"reduced_animation = way == SYSTEM"),
    ("Squares do not fade when Animations is off in Settings.", "motion", "followed", r"way != SETTING"),
    ("From 100 to 300 percent every square has the same size and the same gap.", "board-view", "geometry", r"r\.right-r\.left == PX\(9\*q\)"),
    ("From 100 to 300 percent the texts of the help and the statistics can be scrolled into view in a low window.", "reading", "scrolled", r"whole == all"),
]
RESET = ("**Reset…** in Statistics asks \"Reset these statistics?\" first. Reset clears the best times, the games and the streaks of the tile shape in play, "
         "of all its levels. Those of the other shape, the game and the settings stay. Cancel changes nothing.")
NETWORK = ("Nothing leaves your computer. There is no account, no update check and no telemetry, and the program is built without any function of "
           "Windows for a network: the build refuses each function that is not on the list of its tier.")
REMOVE = "Close the program and delete the folder `%LOCALAPPDATA%\\Minesweeper`. That removes the game, the settings and the statistics."
NOT_YET = {"playing": "A Custom board cannot be made yet.", "settings": "There are no sounds yet, so this switch does nothing so far.",
           "keys": "The board cannot be zoomed yet.",
           "accessibility": "A screen reader is not told what is on the board yet."}


class Guide:
    def __init__(self, root):
        self.root, self.faults = Path(root), []

    def fault(self, text):
        self.faults.append(text)

    def read(self, path):
        try:
            return (self.root / path).read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            self.fault(f"{path}: {type(error).__name__}")
            return ""

    def page(self, name):
        return self.read(f"docs/guide/{name}.md")

    def source(self, name):
        return re.sub(r"/\*.*?\*/", " ", self.read(f"src/{name}.c"), flags=re.S)

    def holds(self, name, sentence):
        if sentence not in re.sub(r"\s+", " ", self.page(name)):
            self.fault(f"{name}.md does not say: {sentence}")

    def acted_on(self, name):
        """The keys that a source compares with, in the words of the guide."""
        text, found = self.source(name), set()
        value = r"(?:'(.)'|([A-Z][A-Z0-9_]*|\d+))"
        for left, letter, word in re.findall(r"(?<![\w>.])((?:event->|input->|input\.)?key|k) (?:==|!=) " + value, text):
            if letter:
                found.add(letter)
            elif word in NAMES:
                found.add(NAMES[word])
            else:
                self.fault(f"src/{name}.c compares {left} with {word}, which this test has no name for")
        for first, last in re.findall(r"\bk >= ([A-Z_]+) && k <= ([A-Z_]+)", text):
            if first not in ORDER or last not in ORDER:
                self.fault(f"src/{name}.c has a range from {first} to {last}, which this test does not know")
            else:
                found.update(NAMES[key] for key in ORDER[ORDER.index(first):ORDER.index(last)+1])
        for word in re.findall(r"\bcase ([A-Z][A-Z0-9_]*): return i-|\bcase (PAGE_\w+):", text):
            found.add(NAMES.get(word[0] or word[1], word[0] or word[1]))
        if not found:
            self.fault(f"src/{name}.c: no key was found, so the test reads it wrongly")
        return found

    def tables(self, name):
        """The rows below each heading, without the head of the table."""
        found, place = {}, None
        for line in self.page(name).splitlines():
            if line.startswith("#"):
                place = line.lstrip("# ")
            elif line.startswith("|"):
                found.setdefault(place, []).append(tuple(cell.strip() for cell in line.strip("|").split("|")))
        return {place: rows[2:] for place, rows in found.items()}

    def proved(self, what, program, part, check=None):
        text = self.read(f"tests/{program.replace('-', '_')}_tests.c")
        body = re.search(rf"^static int {part}\([^)]*\) {{\n(.*?)^}}", text, re.S | re.M)
        if not body:
            self.fault(f"{what}: {program}-tests has no part {part}")
        elif not re.search(rf'\bCHECK\(!{part}\(|\{{L"\w+",{part}\}}', text.replace(body[0], "")):
            self.fault(f"{what}: {program}-tests does not run {part}")
        elif check and not re.search(check, body[1]):
            self.fault(f"{what}: {part} of {program}-tests does not check it any more")
        if f'self.native("{program}-tests.exe"' not in self.read("tests/test_window.py"):
            self.fault(f"{what}: no test runs {program}-tests")

    def rows(self, place, rows, tables, code):
        shown = [(", ".join(f"`{key}`" for key in keys.split(", ")) if code else keys, when, what) for keys, when, what, *_ in rows]
        there = tables.get(place, [])
        for row in shown:
            if row not in there:
                self.fault(f"keys.md, {place}: there is no row {' | '.join(row)}")
        for row in there:
            if row not in shown:
                self.fault(f"keys.md, {place}: the program has no {' | '.join(row)}")
        for keys, _, _, source, line, program, part, check in rows:
            if line not in self.source(source):
                self.fault(f"{place}, {keys}: src/{source}.c no longer has {line}")
            self.proved(f"{place}, {keys}", program, part, check)

    def keys(self):
        tables = self.tables("keys")
        for place, rows in KEYS.items():
            self.rows(place, rows, tables, True)
        self.rows("Mouse, touch and pen", POINTER, tables, False)
        for place in tables:
            if place not in KEYS and place != "Mouse, touch and pen":
                self.fault(f"keys.md: this test knows no table {place}")
        named = {key.split("+")[-1] for rows in KEYS.values() for keys, *_ in rows for key in keys.split(", ")}
        acted = set(MENU_KEYS)
        for source in KEY_SOURCES:
            keys = self.acted_on(source)
            for key in sorted(keys - named):
                self.fault(f"src/{source}.c acts on {key}, and keys.md has no row for it")
            acted |= keys
        for key in sorted(named - acted):
            self.fault(f"keys.md has {key}, and no source acts on it")
        self.holds("keys", NOT_YET["keys"])

    def playing(self):
        source = self.source("reading")
        ways = dict(re.findall(r'#define (\w+_WAYS) "([^"]+)"', source))
        rules = re.search(r"\brules\[\] = \{(.*?)\};", source, re.S)
        moves = re.search(r"\bmoves\[\]\[2\] = \{(.*?)\n\};", source, re.S)
        sentences = [text for text in re.findall(r'"([^"]*[.?!])"', rules[1])] if rules else []
        told = [f"**{name}** {ways.get(way)}" for name, way in re.findall(r'\{"([^"]+)",(\w+)\}', moves[1])] if moves else []
        if len(sentences) != 2 or len(told) != 3:
            self.fault("src/reading.c: the rules were not found, so the test reads them wrongly")
        for sentence in sentences + told:
            self.holds("playing", sentence)
        levels = re.findall(r'\.label="(\w+)",\.hint="([^"]+)"', self.source("menus"))
        if len(levels) != 3:
            self.fault("src/menus.c: the three levels were not found")
        rows = [row for table in self.tables("playing").values() for row in table]
        for name, hint in levels:
            size, _, mines = hint.partition(" · ")
            if (name, size, mines.removesuffix(" mines")) not in rows:
                self.fault(f"playing.md has no row {name} | {hint}")
        for text in ("The board is hidden while you are away.",):
            if text not in self.source("pause"):
                self.fault(f"src/pause.c no longer says: {text}")
            self.holds("playing", text)
        self.holds("playing", NOT_YET["playing"])

    def settings(self):
        source = self.source("settings")
        cards = re.search(r"\bcards\[COUNT\] = \{(.*?)\n\};", source, re.S)
        cards = re.findall(r'\{"([^"]+)","([^"]+)"\}', cards[1]) if cards else []
        themes = re.search(r"\btheme_names\[\] = \{([^}]+)\}", source)
        themes = re.findall(r'"([^"]+)"', themes[1]) if themes else []
        first = []
        for name, where in (("window", "view_init"), ("store_file", "file_load")):
            made = re.search(rf"\b{where}\(.*?\(Settings\)\{{([^}}]*)\}}", self.source(name), re.S)
            first.append(dict(re.findall(r"\.(\w+)=(\d)", made[1])) if made else {})
        if first[0] != first[1] or not first[0]:
            self.fault(f"the first settings differ: view_init has {first[0]}, file_load {first[1]}")
        fields = {"App theme": "theme", "Question marks": "questions", "Show the timer": "timer", "Sounds": "sounds", "Animations": "animations"}
        if len(cards) != 5 or len(themes) != 3:
            self.fault("src/settings.c: five cards and three themes were not found")
        rows = [row for table in self.tables("settings").values() for row in table]
        for title, caption in cards:
            value = int(first[0].get(fields.get(title), 0))
            row = (title, caption, themes[value] if title == "App theme" else "On" if value else "Off")
            if row not in rows:
                self.fault(f"settings.md has no row {' | '.join(row)}")
        if len(rows) != len(cards):
            self.fault("settings.md has a row that src/settings.c has no card for")
        for theme in themes:
            self.holds("settings", f"**{theme}**")
        self.holds("settings", RESET)
        self.holds("settings", NOT_YET["settings"])
        dialog = self.source("dialog")
        for text in ("Reset these statistics?", "Best times, games and streaks with square tiles will be lost.", '"Reset…"', '"Cancel"'):
            if text not in dialog:
                self.fault(f"src/dialog.c no longer says: {text}")
        if "for (int i = 0; i < 4; i++) g->scores[shape][i] = (Score){0};" not in self.read("engine/store.c"):
            self.fault("game_forget of engine/store.c clears something else than the guide says")

    def files(self):
        source, session = self.source("store_file"), self.source("session")
        folder = re.search(r'im_app_data_dir\("([^"]+)"', source)
        name = re.search(r'im_add\(&path,"\\\\([^"]+)"\)', source)
        damaged = re.search(r'im_add\(&archive,"(\.\w+)"\)', source)
        if not (folder and name and damaged):
            self.fault("src/store_file.c: its folder and file names were not found")
        else:
            for text in (f"%LOCALAPPDATA%\\{folder[1]}", name[1], name[1] + damaged[1], f"{name[1]}{damaged[1]}.1"):
                self.holds("files", f"`{text}`")
        rows = self.tables("files").get("What a notice means", [])
        shown = [(f"**{notice}**", happened, buttons) for notice, happened, buttons in NOTICES]
        for row in shown:
            if row not in rows:
                self.fault(f"files.md has no row {' | '.join(row)}")
        for row in rows:
            if row not in shown:
                self.fault(f"files.md: the program has no notice {' | '.join(row)}")
        told = set(re.findall(r'v->notice = (?:[^;"]*\? )?"([^"]+)"(?: : "([^"]+)")?', session))
        told = {text for pair in told for text in pair if text}
        if told != {notice for notice, _, _ in NOTICES}:
            self.fault(f"the notices of src/session.c are {sorted(told)}")
        buttons = set(re.findall(r'v->(?:primary|secondary) = "([^"]+)"', session))
        play_on = re.search(r'labels\[\] = \{v->primary,v->secondary,"([^"]+)"\}', self.source("window"))
        buttons.add(play_on[1] if play_on else "")
        if buttons != {button for *_, text in NOTICES for button in re.findall(r"\*\*(.+?)\*\*", text)}:
            self.fault(f"the buttons of the notices are {sorted(buttons)}")
        reasons = re.search(r"failure_reason\(FileStatus status\) \{(.*?)\n\}", session, re.S)
        reasons = re.findall(r'return "([^"]+)"', reasons[1]) if reasons else []
        if len(reasons) != 6:
            self.fault("src/session.c: six reasons were not found")
        for reason in reasons:
            self.holds("files", f"\"{reason.removesuffix(' write access to')}")
        for text in (NETWORK, REMOVE, "Until a save succeeds, moves made after Play on are only in the open window, and the foot says \"Not saved\"."):
            self.holds("files", text)
        if '"Not saved"' not in self.source("window"):
            self.fault("src/window.c no longer says Not saved")
        if not re.search(r"^impossible_add_program\(Minesweeper WINDOW TIER 1 ", self.read("CMakeLists.txt"), re.M):
            self.fault("Minesweeper is no longer built at tier 1, so what files.md says of a network has to be looked at again")

    def accessibility(self):
        rows = [row for table in self.tables("accessibility").values() for row in table]
        shown = [(claim, f"`{part}` of `{program}-tests`") for claim, program, part, _ in ACCESS]
        for row in shown:
            if row not in rows:
                self.fault(f"accessibility.md has no row {' | '.join(row)}")
        for row in rows:
            if row not in shown:
                self.fault(f"accessibility.md claims what this test does not hold: {row[0]}")
        for claim, program, part, check in ACCESS:
            self.proved(claim, program, part, check)
        self.holds("accessibility", "Larger text in Windows enlarges the title bar alone.")
        self.holds("accessibility", NOT_YET["accessibility"])
        scaled = [path.name for path in sorted((self.root / "src").glob("*.c")) if "text_scale_percent" in path.read_text(encoding="utf-8")]
        if scaled != ["session.c"]:
            self.fault(f"the text size of Windows is read in {scaled}, so accessibility.md has to be looked at again")

    def building(self):
        page = self.read("docs/building.md")
        commands = [line for block in re.findall(r"^```(?:sh|powershell)\n(.*?)^```", page, re.S | re.M) for line in block.splitlines() if line.strip()]
        if len(commands) < 6:
            self.fault("docs/building.md has no commands")
        for command in commands:
            for path in re.findall(r"(?<![\w./])((?:tools|tests|scripts|src)/[\w./-]+)", command):
                if not (self.root / path).is_file():
                    self.fault(f"docs/building.md: {path} is not there")
            for module in re.findall(r"\btests\.(\w+)", command):
                if not (self.root / "tests" / f"{module}.py").is_file():
                    self.fault(f"docs/building.md: tests.{module} is not there")
            for option in re.findall(r"(?:capture\S*|measure_input\.py) .*?(--[\w-]+)", command):
                if option not in self.read("src/capture.c") + self.read("tools/measure_input.py"):
                    self.fault(f"docs/building.md: nothing takes {option}")
        if "sdk.json" not in page:
            self.fault("docs/building.md does not name sdk.json")

    def links(self):
        listed = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-co", "--exclude-standard", "docs"], capture_output=True, text=True, timeout=60).stdout.split("\n")
        pages = [f"docs/guide/{name}.md" for name in GUIDE] + ["docs/building.md"]
        wanted = set(pages[1:])
        for page in pages:
            text = self.read(page)
            for title, link in re.findall(r"\[([^\]]+)\]\(([^)]+)\)", text):
                if "://" in link:
                    continue
                path, _, heading = link.partition("#")
                target = Path(os.path.normpath(self.root / Path(page).parent / path)) if path else self.root / page
                name = target.relative_to(self.root).as_posix() if target.is_relative_to(self.root) else link
                if name not in listed or not target.is_file():
                    self.fault(f"{page}: {link} leads nowhere")
                    continue
                other = target.read_text(encoding="utf-8")
                if heading and heading not in {re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-") for h in re.findall(r"^#+ (.+)$", other, re.M)}:
                    self.fault(f"{page}: {link} has no such heading")
                if page == pages[0]:
                    wanted.discard(name)
                    if f"# {title}\n" not in other:
                        self.fault(f"{page}: {link} is called {title}, and that page is not")
        for name in sorted(wanted):
            self.fault(f"docs/guide/README.md has no link to {name}")

    def private(self):
        own = {word.lower() for word in (getpass.getuser(), socket.gethostname()) if len(word) > 3}
        for page in [f"docs/guide/{name}.md" for name in GUIDE] + ["docs/building.md"]:
            text = self.read(page)
            for found in re.findall(r"/home/\S+|/mnt/\S+|[A-Za-z]:\\Users\\\S+|[\w.+-]+@[\w-]+\.\w+", text):
                self.fault(f"{page} holds a private path or address: {found}")
            for word in own:
                if re.search(rf"\b{re.escape(word)}\b", text.lower()):
                    self.fault(f"{page} holds the name of this user or computer")

    def check(self):
        for part in (self.keys, self.playing, self.settings, self.files, self.accessibility, self.building, self.links, self.private):
            part()
        return self.faults


class GuideTest(unittest.TestCase):
    maxDiff = None

    def test_guide_says_what_the_program_does(self):
        self.assertEqual(Guide(ROOT).check(), [])

    def test_each_fault_is_named(self):
        """One fault at a time in a copy. What it is told by has to name it."""
        cases = [
            ("docs/guide/keys.md", "| `H` | in practice | Shows a hint. |\n", "", "there is no row `H`"),
            ("docs/guide/keys.md", "`Ctrl+Z`", "`Z`", "there is no row `Ctrl+Z`"),
            ("docs/guide/keys.md", "`Alt+Down`", "`Down`", "there is no row `Alt+Down`"),
            ("docs/guide/keys.md", "Shows a hint.", "Pauses the game and goes on with it.", "there is no row `H`"),
            ("docs/guide/keys.md", "| `H` |", "| `J` | | Jumps. |\n| `H` |", "the program has no `J`"),
            ("docs/guide/keys.md", "left and right together", "left and left together", "there is no row Double click"),
            ("docs/guide/keys.md", "470 ms", "740 ms", "there is no row Long press"),
            ("src/play.c", "    if (k == 'P') {", "    if (k == 'Q') return true;\n    if (k == 'P') {", "src/play.c acts on Q"),
            ("src/menus.c", "event->key == F10)", "event->key == F10 || event->key == F2 || event->key == 'M')", "src/menus.c acts on M"),
            ("src/window.c", "event->key == 9)", "(event->key == 9 || event->key == 'W'))", "src/window.c acts on W"),
            ("src/dialog.c", "if (key && event->key == ALT) return true;", "if (key && (event->key == ALT || event->key == 'D')) return true;", "src/dialog.c acts on D"),
            ("src/session.c", "input->key == 27 &&", "(input->key == 27 || input->key == 'S') &&", "src/session.c acts on S"),
            ("src/settings.c", "if (key == ESCAPE && (in->held", "if (key == 'T') return false;\n        if (key == ESCAPE && (in->held", "src/settings.c acts on T"),
            ("src/play.c", "    if (k == F2) {", "    if (k == INSERT) return true;\n    if (k == F2) {", "which this test has no name for"),
            ("src/play.c", "HOLD_MS = 470", "HOLD_MS = 600", "no longer has HOLD_MS = 470"),
            ("docs/guide/playing.md", "**Flag** with a right click", "**Flag** with a left click", "playing.md does not say: **Flag**"),
            ("docs/guide/playing.md", "| Medium | 15 × 13 | 34 |", "| Medium | 15 × 13 | 43 |", "playing.md has no row Medium"),
            ("docs/guide/settings.md", "| Show the timer |", "| Show a timer |", "settings.md has no row Show the timer"),
            ("src/store_file.c", ".questions=1, .timer=1", ".questions=1, .timer=0", "the first settings differ"),
            ("docs/guide/settings.md", "of the tile shape in play", "of both tile shapes", "settings.md does not say: **Reset…**"),
            ("docs/guide/files.md", "`game.bin.damaged`", "`game.old`", "files.md does not say: `game.bin.damaged`"),
            ("docs/guide/files.md", " **Play on** goes on with the game.", "", "files.md has no row **Game not saved**"),
            ("docs/guide/files.md", "**Go back** returns to the notice before. **Close anyway** ends", "**Close anyway** returns to the notice before. **Go back** ends", "files.md has no row **Close without retrying?**"),
            ("src/session.c", 'v->notice = "Damaged save"', 'v->notice = "Broken save"', "the notices of src/session.c are"),
            ("docs/guide/accessibility.md", "The square that has the keyboard shows a ring.", "Everything is read aloud.", "accessibility.md claims what this test does not hold"),
            ("tests/board_view_tests.c", "    CHECK(!contrast());\n", "", "board-view-tests does not run contrast"),
            ("tests/board_view_tests.c", "    system.palette.theme = IM_CONTRAST;\n    for (int i", "    for (int i", "contrast of board-view-tests does not check it any more"),
            ("docs/guide/README.md", "(files.md)", "(file.md)", "file.md leads nowhere"),
            ("docs/guide/README.md", "(settings.md)", "(files.md)", "docs/guide/README.md has no link to docs/guide/settings.md"),
            ("docs/building.md", "tests.test_guide", "tests.test_guides", "tests.test_guides is not there"),
            ("docs/guide/files.md", "# Files", "# Files\n\nSee /home/someone/notes.", "holds a private path or address: /home/someone/notes."),
            ("docs/guide/files.md", "# Files", "# Files\n\nWrite to someone@example.com.", "holds a private path or address: someone@example.com"),
        ]
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder)
            for name in ("docs", "src", "engine", "tests", "tools"):
                shutil.copytree(ROOT / name, copy / name, ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copy(ROOT / "CMakeLists.txt", copy)
            for path, old, new, told in cases:
                with self.subTest(path=path, new=new or f"without {old}"):
                    whole = (copy / path).read_text(encoding="utf-8")
                    self.assertIn(old, whole)
                    (copy / path).write_text(whole.replace(old, new), encoding="utf-8")
                    faults = Guide(copy).check()
                    (copy / path).write_text(whole, encoding="utf-8")
                    self.assertTrue([fault for fault in faults if told in fault], f"not told: {told}\n" + "\n".join(faults[:6]))


if __name__ == "__main__":
    unittest.main()
