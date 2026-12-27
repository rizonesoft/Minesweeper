"""docs/guide and docs/building.md say what the program does.

Each row and sentence below stands in its page word for word, and each names the line of the program that does it. What acts on a key,
a label, a notice or a first value is read from the sources, so that a new one cannot be left out.
"""
import ast
import getpass
import json
import os
import re
import shutil
import socket
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GUIDE = ("start", "playing", "keys", "settings", "files", "accessibility")
KEY_SOURCES = ("play", "menus", "window", "dialog", "session", "settings", "custom", "zoom")
NAMES = {"ENTER": "Enter", "ALT": "Alt", "ESCAPE": "Escape", "SPACE": "Space", "PAGE_UP": "Page Up", "PAGE_DOWN": "Page Down", "END": "End",
         "HOME": "Home", "LEFT": "Left", "UP": "Up", "RIGHT": "Right", "DOWN": "Down", "F2": "F2", "F10": "F10", "TAB": "Tab",
         "BACKSPACE": "Backspace", "DEL": "Delete", "INS": "Insert", "27": "Escape", "9": "Tab",
         "VK_ADD_KEY": "Plus", "VK_OEM_PLUS_KEY": "Plus", "VK_SUBTRACT_KEY": "Minus", "VK_OEM_MINUS_KEY": "Minus", "VK_NUMPAD0_KEY": "0"}
ORDER = ("PAGE_UP", "PAGE_DOWN", "END", "HOME", "LEFT", "UP", "RIGHT", "DOWN")
MENU_KEYS = ("Up", "Down", "Home", "End", "Enter", "Space", "Escape", "A letter")  # the SDK's menu acts on them

# keys, when, what, source, the line that does it, test program, its part, what that part has to hold
KEYS = {
    "While no menu, dialog or notice is open": [
        ("F2", "", "Starts a new game on the same board, without asking.",
         "play", "if (k == F2)", "play", "focus_repeat",
         (r"\{'F',113,32,13\}",
          r"k == 113\) CHECK\(!v\.game\.cells\[1\]\.mark\)",)),
        ("P", "", "Pauses the game and goes on with it.",
         "play", "if (k == 'P')", "play", "paused_game",
         (r"key\('P',true\)",
          r"CHECK\(b->paused && v\.focus == RESUME",)),
        ("Tab", "", "Goes to the next control.",
         "window", "event->key == 9", "hint", "focus",
         (r"press\(TAB\);\n    CHECK\(v->focus == CLOSE_HINT\)",)),
        ("Shift+Tab", "", "Goes to the control before.",
         "window", "event->mods & IM_MOD_SHIFT ? -1 : 1", "hint", "focus",
         (r"window\.event\(&window,&tab\);\n    CHECK\(v->focus == CLOSE_HINT\)",
          r"\.mods=IM_MOD_SHIFT",)),
        ("Space, Enter", "on a button", "Presses it when the key is let go.",
         "play", "v->action_key = k;", "play", "controls",
         (r"press\(32\);\n    CHECK\(v\.flag_mode\);\n    press\(13\);\n    CHECK\(!v\.flag_mode\)",)),
        ("F", "off the board", "Turns flag mode on and off. A click or a tap then flags.",
         "play", "act(v,v->focus == GRID ? GRID : FLAGS", "play", "controls",
         (r"press\('F'\);\n    CHECK\(v\.flag_mode\);\n    press\('F'\);\n    CHECK\(!v\.flag_mode\)",)),
        ("H", "in practice", "Shows a hint.",
         "play", "if (k == 'H' && !event->mods && v->game.practice", "hint", "focus",
         (r"press\('H'\);\n        CHECK\(v->focus == WHY && v->keyboard\)",)),
        ("Escape", "a hint or board offer is open", "Closes the hint or offer.",
         "play", "if (k == ESCAPE && (v->hint_open || v->offer_open)", "hint", "focus",
         (r"press\(ESCAPE\);\n    CHECK\(v->focus == FLAGS && v->keyboard && silent\(\)\)",)),
        ("Ctrl+Z", "in practice", "Takes the last move back.",
         "play", "if (k == 'Z' && event->mods == IM_MOD_CTRL)", "hint", "keys",
         (r"chord_key\('Z',IM_MOD_CTRL,i > 0\);\n    CHECK\(!g->entries && g->board\.state == READY\)",)),
        ("Alt, F10", "pressed alone", "Goes to the first row of the window, and back to where you were.",
         "play", "bool alone = !(event->mods & (IM_MOD_CTRL|IM_MOD_SHIFT)) && (k == ALT || (k == F10 && !event->mods));", "menu", "keyboard",
         (r"taps\[\] = \{ALT,F10\}",
          r"CHECK\(key\(taps\[i\],false\) && v->focus == LEVEL",
          r"CHECK\(v->focus == GRID && v->tile_focus == 55\)",)),
    ],
    "In the first row": [
        ("Left, Right", "", "Goes between the level and More.",
         "play", "v->focus = v->focus == LEVEL ? MORE : LEVEL;", "menu", "keyboard",
         (r"press\(RIGHT\);\n        CHECK\(v->focus == MORE\)",
          r"press\(LEFT\);\n        CHECK\(v->focus == MORE\)",)),
        ("Down", "", "Opens the menu.",
         "play", "if (!repeat) menu_open(v,v->focus);", "menu", "keyboard",
         (r"CHECK\(key\(opens\[i\],true\) && v->menu\.open == \(opens\[i\] == DOWN\)\)",)),
        ("Escape", "you came with Alt or F10", "Goes back to where you were.",
         "play", "if (k == ESCAPE && v->bar)", "menu", "keyboard",
         (r"press\(ESCAPE\);\n        CHECK\(v->focus == GRID\)",)),
    ],
    "On the board": [
        ("Left, Right, Up, Down", "", "Goes to the next square that way.",
         "play", "if (key == UP && i >= w) return i-w;", "play", "finish",
         (r"else if \(i\) press\(39\);\n            CHECK\(v\.tile_focus == i\)",
          r"press\(36\); press\(40\)",)),
        ("Shift+Up, Shift+Down", "on hexagons", "Goes to the other of the two squares above or below.",
         "play", "hex_arrow(w,b->count,i,directions[key-LEFT],shift)", "play", "controls",
         (r"\.key=40,\.mods=IM_MOD_SHIFT\}\);\n        CHECK\(v\.tile_focus == 22\)",
          r"\.key=38,\.mods=IM_MOD_SHIFT\}\);\n        CHECK\(v\.tile_focus == 11\)",)),
        ("Home, End", "", "Goes to the first or last square of the row.",
         "play", "case HOME: return i-x;", "play", "controls",
         (r"press\(35\); press\(39\);\n    CHECK\(v\.tile_focus == 9\)",
          r"press\(36\); press\(39\); press\(38\);\n    CHECK\(v\.tile_focus == 81\)",)),
        ("Page Up, Page Down", "", "Goes to the top or bottom square of the column.",
         "play", "case PAGE_UP: return x;", "play", "controls",
         (r"press\(34\); press\(40\);\n    CHECK\(v\.tile_focus == 99\)",
          r"press\(33\); press\(40\);\n    CHECK\(v\.tile_focus == 11\)",)),
        ("Space", "", "Opens the square.",
         "play", "else v->gesture = OPEN;", "reading", "ways",
         (r"way == 2\) press\(SPACE\)",
          r"way < 3\) CASE\(g->cells\[tile\]\.open",)),
        ("Enter", "", "Opens the square. On an open number it opens the neighbours.",
         "play", "if (k == ENTER && v->focus == GRID && v->game.cells[v->tile_focus].open)", "reading", "ways",
         (r"else press\(ENTER\)",
          r"CASE\(after > before && g->cells\[16\]\.open",)),
        ("F", "", "Goes from flag to question mark to empty.",
         "play", "v->tile_focus,MARK);", "play", "mark_cycles",
         (r"press\('F'\);\n",
          r"CHECK\(v\.game\.cells\[0\]\.mark == \(i\+1\)%\(2\+q\)\)",)),
        ("Ctrl+Plus", "", "Zooms the board in.",
         "zoom", "if (is_zoom_in_key(event))", "zoom", "zoom_inputs",
         (r"ctrl_key\(0xBB,0\);\n    CHECK\(zoom_scale\(v\) > base_z",
          r"ctrl_key\(0x6B,0\);\n    CHECK\(zoom_scale\(v\) > IM_ONE\*3/2\)",)),
        ("Ctrl+Minus", "", "Zooms the board out.",
         "zoom", "if (is_zoom_out_key(event))", "zoom", "zoom_inputs",
         (r"ctrl_key\(0xBD,0\);\n    ctrl_key\(0x6D,0\);",)),
        ("Ctrl+0", "", "Returns the board to its fitted size.",
         "zoom", "if (is_zoom_reset_key(event))", "zoom", "zoom_inputs",
         (r"ctrl_key\('0',0\);\n    CHECK\(zoom_scale\(v\) == IM_ONE",
          r"ctrl_key\(0x60,0\);\n    CHECK\(zoom_scale\(v\) == IM_ONE\)",)),
    ],
    "In menus": [
        ("Up, Down", "", "Goes to the entry above or below.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         (r'press\(DOWN\);\n    CHECK\(focused\(\"Easy\"\)\)',
          r'press\(UP\);\n    CHECK\(focused\(\"Hexagon tiles\"\)\)',)),
        ("Home, End", "", "Goes to the first or last entry.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         (r'press\(END\);\n    CHECK\(focused\(\"Hexagon tiles\"\)\)',
          r'press\(HOME\);\n    CHECK\(focused\(\"Easy\"\)\)',)),
        ("Enter, Space", "", "Chooses the entry.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         (r"key\(ENTER,false\);\n    CHECK\(!v->menu\.open && !v->entry && v->dialog\.owner",)),
        ("Left, Right", "in the level and More menus", "Goes to the other of the two.",
         "menus", "Control other = v->menu_button == LEVEL ? MORE : LEVEL", "menu", "keyboard",
         (r'press\(LEFT\);\n    CHECK\(focused\(\"Practice mode\"\)',
          r'press\(RIGHT\);\n    CHECK\(focused\(\"Easy\"\) && v->menu_button == LEVEL\)',)),
        ("Escape, Alt, F10", "", "Closes the menu.",
         "menus", "event->key == F10) input.key = IM_VK_MENU;", "menu", "keyboard",
         (r"press\(ESCAPE\);\n        CHECK\(!v->menu\.open",
          r"press\(ALT\);\n    CHECK\(!v->menu\.open",
          r"CHECK\(key\(F10,true\) && !v->menu\.open\)",)),
        ("A letter", "", "Goes to the next entry that begins with it.",
         "menus", "im_menu_input(m,&input,v->scale);", "menu", "keyboard",
         (r"CHECK\(letter\('m'\) && focused\(\"Medium\"\)\)",)),
    ],
    "In dialogs": [
        ("Tab", "", "Goes to the next control of the dialog.",
         "settings", "if (key == TAB && !(event->mods & IM_INPUT_MOD_CTRL))", "settings", "opened",
         (r"press\(TAB\); CASE\(v->focus == order\[i%6\]",)),
        ("Shift+Tab", "", "Goes to the control before.",
         "settings", "event->mods & IM_INPUT_MOD_SHIFT ? COUNT : 1", "settings", "opened",
         (r"combined\(TAB,IM_MOD_SHIFT,true\);\n            CASE\(v->focus == order\[i%6\]",)),
        ("Enter, Space", "", "Presses the button or turns the switch.",
         "settings", "(key != ENTER && key != SPACE)", "settings", "turned",
         (r"press\(device == SPACED \? SPACE : ENTER\)",
          r"CASE\(\*value\(id\) == !before",)),
        ("Alt+Down", "on the theme", "Opens the list of themes.",
         "dialog", "event->key == DOWN && event->mods & IM_MOD_ALT && v->focus == THEME", "settings", "listed",
         (r"CHECK\(!list\(way\)\)",
          ("list", r"combined\(DOWN,IM_MOD_ALT,true\)"),
          ("list", r"CASE\(v->menu\.open && v->menu_button == THEME"),)),
        ("Up, Down", "", "Scrolls the text by a line.",
         "dialog", "event->key == PAGE_UP || event->key == UP ? -step : step", "reading", "scrolled",
         (("roll", r"way == 3\) press\(down \? DOWN : UP\)"),
          r"CASE\(v->dialog\.offset == \(down \? l->limit : 0\)",)),
        ("Page Up, Page Down", "", "Scrolls the text by a page.",
         "dialog", "event->key == PAGE_UP || event->key == PAGE_DOWN ? page : PX(LINE)", "reading", "scrolled",
         (("roll", r"way == 2\) press\(down \? 34 : 33\)"),
          r"CASE\(v->dialog\.offset == \(down \? l->limit : 0\)",)),
        ("Up, Down", "in a number box", "Steps the number by 1.",
         "custom", "return key == UP || key == DOWN || key == PAGE_UP || key == PAGE_DOWN;", "custom", "editing",
         (r"press\(UP\);\n    CHECK\(im_equal\(custom_field_text\(v,CUSTOM_WIDTH\),\"19\"\)\)",
          r"press\(DOWN\);\n    CHECK\(im_equal\(custom_field_text\(v,CUSTOM_WIDTH\),\"18\"\)\)")),
        ("Page Up, Page Down", "in a number box", "Steps the number by 10.",
         "custom", "return key == UP || key == DOWN || key == PAGE_UP || key == PAGE_DOWN;", "custom", "editing",
         (r"press\(PAGE_UP\);\n    CHECK\(im_equal\(custom_field_text\(v,CUSTOM_WIDTH\),\"28\"\)\)",
          r"press\(PAGE_DOWN\);\n    CHECK\(im_equal\(custom_field_text\(v,CUSTOM_WIDTH\),\"18\"\)\)")),
        ("Left, Right, Home, End, Backspace, Delete, Insert", "in a number box", "Moves the caret or edits the number.",
         "custom", "if (key == LEFT || key == RIGHT || key == HOME || key == END || key == BACKSPACE || key == DEL || key == INS) return true;", "custom", "editing",
         (r"press\(BACKSPACE\)", r"press\(DEL\)", r"press\(INS\)")),
        ("Ctrl+A, Ctrl+C, Ctrl+V, Ctrl+X, Ctrl+Z, Ctrl+Y", "in a number box", "Selects, copies, pastes, cuts, undoes or redoes text.",
         "custom", "return key == 'A' || key == 'C' || key == 'V' || key == 'X' || key == 'Z' || key == 'Y';", "custom", "clipboard",
         (r"chord\('A'\)", r"chord\('C'\)", r"chord\('V'\)", r"chord\('X'\)", r"chord\('Z'\)", r"chord\('Y'\)")),
        ("Enter", "in a number box", "Applies the value, or starts the board when it is already applied.",
         "custom", "if (cur >= 0 && event->kind == IM_INPUT_KEY_DOWN && event->key == ENTER)", "custom", "editing",
         (r"press\(ENTER\);\n    CHECK\(v->dialog\.owner && v->dialog_kind == CUSTOM_BOARD",)),
        ("Escape", "", "Closes the dialog, as Cancel or Close does.",
         "dialog", "im_content_dialog_input(d,&input,false)", "menu", "question",
         (r"way == 0\) press\(ESCAPE\)",
          r"CHECK\(!v->dialog\.owner && !same\(\)\)",)),
    ],
    "When a board offer is open": [
        ("Tab, Shift+Tab", "", "Moves between Change and Play with.",
         "window", "event->key == 9", "custom", "offers",
         (r"CHECK\(v->focus == OFFER_CHANGE\);\n        press\(TAB\);\n        CHECK\(v->focus == OFFER_PLAY\)",
          r"\.mods=IM_MOD_SHIFT")),
        ("Enter, Space", "on Play with or Change", "Plays the offered board or reopens Custom board.",
         "play", "if (control == OFFER_PLAY || control == OFFER_CHANGE)", "custom", "offers",
         (r"CHECK\(v->focus == OFFER_CHANGE\);\n        press\(SPACE\);\n        CHECK\(is_custom_open\(\) && v->inside\.focus == CUSTOM_MINES\)",
          r"offer_show\(v,crowded\.mines,true\);\n        press\(ENTER\);\n        CHECK\(!v->offer_open && g->board\.state == PLAYING\)")),
        ("Escape", "", "Closes the offer without starting a board.",
         "play", "if (k == ESCAPE && (v->hint_open || v->offer_open)", "custom", "offers",
         (r"CHECK\(v->focus == OFFER_PLAY\);\n        press\(ESCAPE\);\n        CHECK\(!v->offer_open && g->board\.state == READY\)",)),
    ],
    "In a notice about saving": [
        ("Tab, Shift+Tab", "", "Goes between its buttons.",
         "window", "event->key == 9", "session", "failures",
         (r"press\(9\);\n    press\(32\);\n    CHECK\(session\.confirming",)),
        ("Enter, Space", "", "Presses the button.",
         "play", "if (v->notice && k != SPACE && k != ENTER) return false;", "session", "failures",
         (r"press\(32\);\n    CHECK\(session\.confirming",
          r"press\(13\);\n    CHECK\(!session\.confirming",)),
        ("Escape", "it has Play on or Go back", "Does what that button does.",
         "session", "if (s->confirming) choose(w,ACCEPT);", "session", "failures",
         (r"press\(27\);\n    CHECK\(!v->notice && v->unsaved\)",)),
    ],
}
POINTER = [
    ("Left click", "", "Opens a covered square.",
     "play", "v->gesture = v->flag_mode ? MARK : OPEN;", "reading", "ways",
     (r"way < 2\) tap\(way \? TOUCH : MOUSE,x,y\)",
      r"way < 3\) CASE\(g->cells\[tile\]\.open",)),
    ("Right click", "", "Goes from flag to question mark to empty.",
     "play", "if (event->mouse_button == IM_MOUSE_BUTTON_SECONDARY) v->gesture = MARK;", "play", "right_click",
     (r"CHECK\(v\.game\.cells\[0\]\.mark == \(i\+1\)%\(2\+q\)\)",)),
    ("Double click or middle click", "on an open number", "Opens the neighbours.",
     "play", "else if (event->mouse_button == IM_MOUSE_BUTTON_MIDDLE ||", "play", "chords",
     (("around", r"route == 1 \? left : IM_MOUSE_BUTTON_MIDDLE"),
      r"CHECK\(!near\[j\] \|\| b->cells\[near\[j\]\]\.open\)",)),
    ("Left and right button together", "on an open number", "Opens the neighbours.",
     "play", "event->mouse_buttons != both", "play", "chords",
     (("around", r"down \? primary \| secondary : 0"),
      r"CHECK\(!near\[j\] \|\| b->cells\[near\[j\]\]\.open\)",)),
    ("The second button", "on another square than the first", "Ends both. Nothing happens.",
     "play", "tile != v->tile_held ||", "play", "right_click",
     (r"mouse\(3,buttons\[second\]",
      r"v\.game\.revision == revision && v\.game\.board\.state == READY",)),
    ("Wheel", "over the text of a dialog", "Scrolls it.",
     "dialog", "input.kind == IM_INPUT_POINTER_WHEEL", "reading", "scrolled",
     (("roll", r"e\.kind = IM_POINTER_WHEEL"),
      r"CASE\(v->dialog\.offset == \(down \? l->limit : 0\)",)),
    ("Wheel", "over a number box", "Steps the number.",
     "custom", "if (event->kind == IM_INPUT_POINTER_WHEEL && cur >= 0 && box_at(v,event) == cur)", "custom", "editing",
     (("wheel_at", r"IM_POINTER_WHEEL"),)),
    ("Tap", "", "Opens a covered square.",
     "play", "v->gesture = v->flag_mode ? MARK : OPEN;", "reading", "ways",
     (r"way < 2\) tap\(way \? TOUCH : MOUSE,x,y\)",
      r"way < 3\) CASE\(g->cells\[tile\]\.open",)),
    ("Long press", "finger or pen, 470 ms", "Goes from flag to question mark to empty.",
     "play", "HOLD_MS = 470", "play", "holds",
     (r"click\(2,d,470\);\n            CHECK\(v\.game\.cells\[2\]\.mark == FLAG",)),
    ("Pen with its button held", "", "Goes from flag to question mark to empty.",
     "play", "(event->pen_flags & IM_PEN_FLAG_BARREL)) v->gesture = MARK;", "play", "holds",
     (r"IM_PEN_FLAG_BARREL",
      r"CHECK\(v\.game\.cells\[2\]\.mark == \(held \? FLAG : NONE\)",)),
    ("Letting go on another square", "", "Does nothing.",
     "play", "over == v->held && (over != GRID || tile == v->tile_held)", "play", "outside_release",
     (r"e\.x = -1",
      r"CHECK\(v\.game\.revision == revision",)),
    ("Ctrl and wheel", "over the board", "Zooms the board around the pointer.",
     "zoom", "if (event->mods & IM_MOD_CTRL)", "zoom", "zoom_inputs",
     (r"wheel\(px,py,0,120,IM_MOD_CTRL\);",
      r"CASE\(iabs\(cx1-px\) <= 4 && iabs\(cy1-py\) <= 4",)),
    ("Wheel or Shift and wheel", "over a large board", "Moves the board up, down or across.",
     "zoom", "if ((event->mods & IM_MOD_SHIFT) && !dx && dy)", "zoom", "scrolling",
     (r"wheel\(wx,wy,0,-240,0\);",
      r"wheel\(wx,wy,0,-240,IM_MOD_SHIFT\);",)),
    ("Pinch", "with two fingers on the board", "Zooms the board around the fingers.",
     "zoom", "im_fixed cx = v->board_pane.view.gesture.pinch_last_cx;", "zoom", "zoom_inputs",
     (r"IM_TOUCH_MOVE",
      r"CHECK\(peak_z > IM_ONE\*125/100 && zoom_scrollable\(v\)\)",)),
]
# notice, what happened, its buttons in their order and what each does; the test reads which buttons a notice has from `present`
AGAIN, LEAVE, PLAY_ON = "Tries again.", "Asks once more and then ends the program.", "Goes on with the game."
NOTICES = [
    ("Game not saved", "The last move could not be written. The reason stands below it.",
     [("Retry", AGAIN), ("Close", LEAVE), ("Play on", PLAY_ON)]),
    ("Save unconfirmed", "The move was written, but the program could not make sure of it by reading it back. It may be saved or not.",
     [("Retry", AGAIN), ("Close", LEAVE), ("Play on", PLAY_ON)]),
    ("Close without retrying?", "You chose Close, and your latest moves may not be saved.",
     [("Go back", "Returns to the notice before."), ("Close anyway", "Ends the program. Your latest moves may be lost.")]),
    ("Cannot open this game", "The saved game is there and cannot be read now. It stays as it is.",
     [("Retry", "Reads it again."), ("Check again", "Reads it again. It stands in place of Retry when the game is of a newer version."), ("Close", "Ends the program.")]),
    ("Damaged save", "The saved game was not whole and was set aside. At the start of the program a fresh game begins. "
     "While you play, your game goes on and is saved anew.",
     [("Continue", "Closes the notice.")]),
]
# the line of src/session.c that does what a button says
BUTTONS = ("if (choice == CONTINUE_GAME && v->allow_play) {",
           "if (v->loading || s->confirming) {\n            v->pending_replace = false;\n            v->pending_question = NULL;\n            im_window_close(w);",
           "s->confirming = true;",
           "else if (s->archived) s->archived = false;", "else if (s->confirming) s->confirming = false;", "else if (v->loading) { load(w); return; }",
           "else {\n        if (!save(s,true)) return;")
# claim, test program, its part, and what in that part checks the claim
ACCESS = [
    ("Menus work with the keyboard alone.", "menu", "keyboard",
     (r"press\(END\);\n    CHECK\(focused", r"key\(ENTER,false\);\n    CHECK\(!v->menu\.open && !v->entry && v->dialog\.owner")),
    ("A practice game can be finished with the keyboard alone.", "hint", "focus",
     (r"while \(g->board\.state == PLAYING\) \{\n        press\('H'\)", r"CHECK\(v->focus == \(g->board\.state == PLAYING \? GRID : AGAIN\)")),
    ("The square that has the keyboard shows a ring.", "board-view", "focus_pixels",
     (r"im_stroke_argb", r"CHECK\(image\[i\] == fresh\[i\]\)")),
    ("In a contrast theme squares have the line colour of Windows.", "board-view", "contrast",
     (r"IM_CONTRAST", r"CHECK\(\(image\[sides\[j\]\]&0xffffff\) == outline\)")),
    ("In a contrast theme a hint has the highlight colour.", "hex-view", "contrast",
     (r"IM_SLOT_COLOR_HIGHLIGHT\] = 0xff112233", r"CHECK\(\(pixels\[29\*W\+14\]&0xffffff\) == 0x112233\)")),
    ("Squares do not fade when Windows has animations off.", "motion", "followed",
     (r"reduced_animation = way == SYSTEM", r"CHECK\(!paint\(\) && !v->motion\.length")),
    ("Squares do not fade when Animations is off.", "motion", "followed",
     (r"way != SETTING\)", r"CHECK\(!paint\(\) && !v->motion\.length")),
    ("From 100 to 300 percent all squares have one size.", "board-view", "geometry",
     (r"q = 4; q <= 12", r"CHECK\(r\.right-r\.left == PX\(9\*q\) && r\.bottom-r\.top == PX\(9\*q\)\)")),
    ("In a low window long texts can be scrolled into view.", "reading", "scrolled", (r"CASE\(whole == all",)),
    ("The board can be zoomed by keys, wheel and pinch.", "zoom", "zoom_inputs",
     (r"ctrl_key\(0xBB,0\);", r"wheel\(px,py,0,120,IM_MOD_CTRL\);", r"IM_TOUCH_MOVE")),
]
RESET = ("**Reset…** in Statistics asks \"Reset these statistics?\" first. Reset clears the best times, the games and the streaks of the tile shape in play, "
         "of all its levels. Those of the other shape, the game and the settings stay. Cancel changes nothing.")
NETWORK = ("Nothing leaves your computer. There is no account, no update check and no telemetry, and the program is built without any function of "
           "Windows for a network: the build refuses each function that is not on the list of its tier.")
REMOVE = "Close the program and delete the folder `%LOCALAPPDATA%\\Minesweeper`. That removes the game, the settings and the statistics."
# What there is to hear is held to these words by tests/test_sounds.py, and when by tests/play_tests.c.
HEARD = ("With Sounds on you hear one soft tap for an opening, however many squares it opens, two for a flag, three rising notes when a board is "
         "cleared and a low falling one after a mine. Undo and a new game are silent.")
# Every command of docs/building.md, as they were run in a new folder in WSL and in PowerShell. Whoever changes one runs them again.
COMMANDS = {
    "powershell": [
        "python ../SDK/tools/app_build.py . --no-test",
        '$env:IMPOSSIBLE_BUILD = "build/windows"',
        "python -m unittest tests.test_guide tests.test_engine tests.test_store",
        "mkdir build/frames",
        "build/windows/Minesweeper-capture.exe --design-state playing --theme dark --out build/frames",
    ],
    "sh": [
        "git clone https://github.com/rizonesoft/ImpossibleSDK.git SDK",
        "git clone https://github.com/rizonesoft/Minesweeper.git",
        "cd Minesweeper",
        "python3 ../SDK/tools/app_build.py . --no-test",
        "export IMPOSSIBLE_BUILD=build/linux",
        "python3 -m unittest tests.test_guide tests.test_engine tests.test_store",
        "python3 -m venv build/venv",
        ". build/venv/bin/activate",
        "python3 -m pip install -r tools/ci-requirements.txt",
        "python3 -m playwright install chromium",
        "python3 tools/ci_tests.py of HEAD",
        "mkdir -p build/frames",
        "build/linux/Minesweeper-capture.exe --design-state playing --theme dark --out build/frames",
        "python3 tools/readme_kit.py screenshots",
        "python3 tools/readme_kit.py readme",
        "python3 tools/readme_kit.py guide",
        "python3 tools/readme_kit.py check",
        "python3 tools/readme_kit.py check --live",
        "npm ci --prefix ../SDK/tools/site/a11y",
        "npx --prefix ../SDK/tools/site/a11y playwright-core install chromium-headless-shell",
        "python3 tools/readme_kit.py site --out build/site --audit",
        "python3 tools/readme_kit.py audit build/site",
        "python3 tools/readme_kit.py live same build/site --base https://minesweeper.impossibleos.co/",
    ],
}
NOT_YET = {"accessibility": "A screen reader is not told what is on the board yet."}
# The commands within a sentence, each of which was run as it stands there. No page has another one.
SPOKEN = [
    "git -C ../SDK fetch",
    "python3 tools/measure_input.py --busy 4 --sounds",
    "python3 -m unittest tests.test_sounds.Played.test_real_program",
    "python3 -m unittest tests.test_readme.Readme.test_production_audit_rejects_planted_fault",
]
# What tiers 0 to 3 of the SDK may use. None of these has a function for a network.
LIBRARIES = {"kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "winmm.dll", "oleaut32.dll", "uiautomationcore.dll"}


class Guide:
    def __init__(self, root):
        self.root, self.faults = Path(root), []

    def fault(self, text):
        self.faults.append(text)

    def read(self, path):
        file = self.root / path
        try:
            if file.resolve() != self.root.resolve() / path:
                raise OSError("a link")
            return file.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            self.fault(f"{path}: {type(error).__name__}")
            return ""

    def page(self, name):
        return self.read(f"docs/guide/{name}.md")

    def source(self, name):
        return re.sub(r"/\*.*?\*/", " ", self.read(f"src/{name}.c"), flags=re.S)

    def holds(self, name, sentence):
        if sentence not in re.sub(r"\s+", " ", self.page(name)):
            self.fault(f"docs/guide/{name}.md does not say: {sentence}")

    def acted_on(self, name):
        """The keys that a source compares with, in the words of the guide. Spaces between the parts do not matter."""
        text, found = self.source(name), set()
        key, value = r"(?<![\w.])(?:\w+(?:->|\.))?(?:key|k)\b", r"('.'|0[xX][0-9a-fA-F]+|\d+|[A-Z][A-Z0-9_]*)"
        words = re.findall(rf"{key}\s*(?:==|!=)\s*{value}", text) + re.findall(rf"{value}\s*(?:==|!=)\s*{key}", text)
        for block in re.findall(rf"switch\s*\(\s*{key}\s*\)\s*\{{(.*?)\n    \}}", text, re.S):
            words += re.findall(rf"\bcase\s+{value}\s*:", block)
        for first, last in re.findall(rf"{key}\s*>=\s*{value}\s*&&\s*{key}\s*<=\s*{value}", text):
            if first in ORDER and last in ORDER:
                words += ORDER[ORDER.index(first):ORDER.index(last)+1]
            else:
                self.fault(f"src/{name}.c has a range from {first} to {last}, which this test does not know")
        for bound in re.findall(rf"{key}\s*(?:<=?|>=?)\s*{value}", text):
            if bound not in ORDER and bound != "256":
                self.fault(f"src/{name}.c has a range with {bound}, which this test does not know")
        for word in words:
            if word[0] == "'":
                found.add(word[1])
            elif word in NAMES:
                found.add(NAMES[word])
            else:
                self.fault(f"src/{name}.c compares a key with {word}, which this test has no name for")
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

    def proved(self, what, program, part, checks):
        """The part is run, and it holds each check: a pattern in it, or one in a helper that it calls."""
        text = self.read(f"tests/{program.replace('-', '_')}_tests.c")

        def body(name):
            return re.search(rf"^static \w+ {name}\([^)]*\) {{\n(.*?)^}}", text, re.S | re.M)

        own = body(part)
        if not own:
            self.fault(f"{what}: {program}-tests has no part {part}")
            return
        if not re.search(rf'\bCHECK\(!{part}\(|\{{L"\w+",{part}\}}', text.replace(own[0], "")):
            self.fault(f"{what}: {program}-tests does not run {part}")
        for check in checks:
            helper, pattern = (part, check) if isinstance(check, str) else check
            where = own if helper == part else body(helper) if re.search(rf"\b{helper}\(", own[1]) else None
            if not where or not re.search(pattern, where[1]):
                self.fault(f"{what}: {part} of {program}-tests does not check it any more: {pattern}")
        if f'self.native("{program}-tests.exe"' not in self.read("tests/test_window.py"):
            self.fault(f"{what}: no test runs {program}-tests")

    def exact(self, page, place, shown, there):
        """The rows of a table, each once and in this order."""
        for row in shown:
            if row not in there:
                self.fault(f"{page}, {place}: there is no row {' | '.join(row)}")
        for row in there:
            if row not in shown:
                self.fault(f"{page}, {place}: the program has no {' | '.join(row)}")
        if there != shown and sorted(set(there)) == sorted(set(shown)):
            self.fault(f"{page}, {place}: the rows are in another order or stand there twice")

    def rows(self, place, rows, tables, code):
        shown = [(", ".join(f"`{key}`" for key in keys.split(", ")) if code else keys, when, what) for keys, when, what, *_ in rows]
        self.exact("docs/guide/keys.md", place, shown, tables.get(place, []))
        for keys, _, _, source, line, program, part, checks in rows:
            if line not in self.source(source):
                self.fault(f"{place}, {keys}: src/{source}.c no longer has {line}")
            self.proved(f"{place}, {keys}", program, part, checks)

    def keys(self):
        tables = self.tables("keys")
        for place, rows in KEYS.items():
            self.rows(place, rows, tables, True)
        self.rows("Mouse, touch and pen", POINTER, tables, False)
        for place in tables:
            if place not in KEYS and place != "Mouse, touch and pen":
                self.fault(f"docs/guide/keys.md: this test knows no table {place}")
        named = {key.split("+")[-1] for rows in KEYS.values() for keys, *_ in rows for key in keys.split(", ")}
        acted = set(MENU_KEYS)
        for source in KEY_SOURCES:
            keys = self.acted_on(source)
            for key in sorted(keys - named):
                self.fault(f"src/{source}.c acts on {key}, and keys.md has no row for it")
            acted |= keys
        for key in sorted(named - acted):
            self.fault(f"docs/guide/keys.md has {key}, and no source acts on it")
        for page in ("keys", "accessibility"):
            if "The board cannot be zoomed yet." in re.sub(r"\s+", " ", self.page(page)):
                self.fault(f"docs/guide/{page}.md still says: The board cannot be zoomed yet.")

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
                self.fault(f"docs/guide/playing.md has no row {name} | {hint}")
        for text in ("The board is hidden while you are away.",):
            if text not in self.source("pause"):
                self.fault(f"src/pause.c no longer says: {text}")
            self.holds("playing", text)
        self.holds("playing", "Choose **Custom…** in the level menu to pick a board from 8 to 40 squares wide, 8 to 24 high and 5 up to 22 percent mines.")
        self.holds("playing", "No board with ... mines can be solved here without a guess.")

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
                self.fault(f"docs/guide/settings.md has no row {' | '.join(row)}")
        if len(rows) != len(cards):
            self.fault("docs/guide/settings.md has a row that src/settings.c has no card for")
        for theme in themes:
            self.holds("settings", f"**{theme}**")
        self.holds("settings", RESET)
        self.holds("settings", HEARD)
        dialog = self.source("dialog")
        for text in ("Reset these statistics?", "Best times, games and streaks with square tiles will be lost.", '"Reset…"', '"Cancel"'):
            if text not in dialog:
                self.fault(f"src/dialog.c no longer says: {text}")
        if "for (int i = 0; i < 4; i++) g->scores[shape][i] = (Score){0};" not in self.read("engine/store.c"):
            self.fault("game_forget of engine/store.c clears something else than the guide says")

    def buttons(self, session):
        """Each notice that `present` of src/session.c shows, with its buttons in their order."""
        body = re.search(r"^static void present\(.*?^}", session, re.S | re.M)
        parts = re.split(r"\n    (?:\} else )?if \((?:s->archived|s->confirming|v->loading|s->status != FILE_SAVED)\) \{\n", body[0]) if body else []
        first = re.search(r'v->primary = "([^"]+)"', parts[0]) if parts else None
        play_on = re.search(r'labels\[\] = \{v->primary,v->secondary,"([^"]+)"\}', self.source("window"))
        if len(parts) != 5 or not first or not play_on:
            self.fault("src/session.c: the four kinds of notices were not found")
            return {}
        shown = {}
        for part in parts[1:]:
            part = part.split("\n    } else {")[0]
            always = re.sub(r"if \([^{]*\) \{[^}]*\}", "", part)
            buttons = re.findall(r'v->primary = "([^"]+)"', always) or [first[1]]
            buttons += re.findall(r'v->primary = "([^"]+)"', "".join(re.findall(r"if \([^{]*\) \{[^}]*\}", part)))
            buttons += re.findall(r'v->secondary = "([^"]+)"', part)
            if "v->allow_play = true;" in part:
                buttons.append(play_on[1])
            for pair in re.findall(r'v->notice = (?:[^;"]*\? )?"([^"]+)"(?: : "([^"]+)")?', part):
                shown.update({notice: buttons for notice in pair if notice})
        return shown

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
        page = self.page("files")
        for notice, happened, buttons in NOTICES:
            block = f"### {notice}\n\n{happened}\n\n" + "".join(f"- **{button}** {does}\n" for button, does in buttons) + "\n"
            if block not in page:
                self.fault(f"docs/guide/files.md does not say of {notice} what the program does")
        if re.findall(r"^### (.+)$", page, re.M) != [notice for notice, *_ in NOTICES]:
            self.fault("docs/guide/files.md has a notice twice, or one that the program does not have")
        shown = self.buttons(session)
        if shown != {notice: [button for button, _ in buttons] for notice, _, buttons in NOTICES}:
            self.fault(f"src/session.c shows other notices or buttons: {shown}")
        for line in BUTTONS:
            if line not in session:
                self.fault(f"src/session.c no longer has {line}")
        for name in (".lock", ".part"):
            if "im_file_lock_write(lock," not in source:
                self.fault(f"src/store_file.c no longer saves in the way that leaves {name}")
            self.holds("files", f"`{name if name == '.part' else 'game.bin' + name}`")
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
        if not re.search(r"^impossible_add_program\(Minesweeper WINDOW TIER 3 ", self.read("CMakeLists.txt"), re.M):
            self.fault("Minesweeper is no longer built at tier 3, so what docs/guide/files.md says of a network has to be looked at again")
        try:
            pin, tiers = (json.loads(self.read(path)) for path in ("sdk.json", "tests/sdk_tiers.json"))
        except json.JSONDecodeError as error:
            return self.fault(f"sdk.json or tests/sdk_tiers.json: {error}")
        if tiers["commit"] != pin["commit"]:
            self.fault("tests/sdk_tiers.json is of another SDK than sdk.json: python3 tests/test_sdk_facts.py --write")
        for tier in range(4):
            for more in sorted(set(tiers["libraries"][tier]) - LIBRARIES):
                self.fault(f"tier {tier} of the SDK has {more} now, so what docs/guide/files.md says of a network has to be looked at again")

    def accessibility(self):
        rows = [row for table in self.tables("accessibility").values() for row in table]
        self.exact("docs/guide/accessibility.md", "claims", [(claim, f"`{part}` of `{program}-tests`") for claim, program, part, _ in ACCESS], rows)
        for claim, program, part, checks in ACCESS:
            self.proved(claim, program, part, checks)
        self.holds("accessibility", "Larger text in Windows enlarges the title bar alone.")
        self.holds("accessibility", NOT_YET["accessibility"])
        scaled = [path.name for path in sorted((self.root / "src").glob("*.c")) if "text_scale_percent" in path.read_text(encoding="utf-8")]
        if scaled != ["session.c"]:
            self.fault(f"the text size of Windows is read in {scaled}, so docs/guide/accessibility.md has to be looked at again")

    def building(self):
        page = self.read("docs/building.md")
        blocks = re.findall(r"^```(\w*)\n(.*?)^```", page, re.S | re.M)
        for shell, body in blocks:
            for line in body.splitlines():
                if line.strip() and line not in COMMANDS.get(shell, ()):
                    self.fault(f"docs/building.md: nobody has run in {shell or 'a block without a shell'}: {line}")
        for shell, lines in COMMANDS.items():
            found = [line for name, body in blocks if name == shell for line in body.splitlines() if line.strip()]
            if found != lines and set(found) <= set(lines):
                self.fault(f"docs/building.md has not each command of {shell} once and in its order")
        commands = [line for _, body in blocks for line in body.splitlines() if line.strip()]
        perf_blocks = re.findall(r"^```(?:sh|powershell)\n(.*?)^```", self.read("docs/performance.md"), re.S | re.M)
        perf_commands = [line for body in perf_blocks for line in body.splitlines() if line.strip()]
        capture = self.read("src/capture.c")
        scenes = re.findall(r'\{"([^"]+)",', capture)
        known = {"app_build.py": {"--no-test": (), "--only-limits": ()}, "Minesweeper-capture.exe": {"--design-state": scenes, "--theme": ("dark", "light"), "--out": ("build/frames",)}, "readme_kit.py": {"--out": ("build/site",), "--audit": (), "--links": (), "--base": ("https://minesweeper.impossibleos.co/",), "--live": ()}, "npm": {"--prefix": ("../SDK/tools/site/a11y",)}, "npx": {"--prefix": ("../SDK/tools/site/a11y",)}, "requirements": {"-r": ("tools/ci-requirements.txt",)}, "mkdir": {"-p": ()}, "python3 -m": {"-m": ()}, "python -m": {"-m": ()}}
        for tool in ("measure_input.py", "measure_use.py"):
            known[tool] = {option: () for option in re.findall(r'add_argument\("(--[\w-]+)"', self.read(f"tools/{tool}"))}
        for option in known["Minesweeper-capture.exe"]:
            if f'"{option}"' not in capture:
                self.fault(f"src/capture.c no longer takes {option}")
        for name, found, least in (("docs/building.md", commands, 6), ("docs/performance.md", perf_commands, 2)):
            if len(found) < least:
                self.fault(f"{name} has no commands")
        if "playwright" not in self.read("tools/ci-requirements.txt"):
            self.fault("docs/building.md installs a browser for playwright, which tools/ci-requirements.txt no longer has")
        for name, command in (*(("docs/building.md", c) for c in commands), *(("docs/performance.md", c) for c in perf_commands)):
            for path in re.findall(r"(?<![\w./])((?:tools|tests|scripts|src)/[\w./-]+)", command):
                if not (self.root / path).is_file():
                    self.fault(f"{name}: {path} is not there")
            for module in re.findall(r"\btests\.(\w+)", command):
                if not (self.root / "tests" / f"{module}.py").is_file():
                    self.fault(f"{name}: tests.{module} is not there")
            words = command.split()
            takes = {option: values for program, options in known.items() if program in command for option, values in options.items()}
            for word, value in zip(words, words[1:] + [""]):
                if word.startswith("-") and (word not in takes or takes[word] and value not in takes[word]):
                    self.fault(f"{name}: nothing takes {word} {value}".rstrip())
        spans = [span for part in re.split(r"^```.*?^```", page, flags=re.S | re.M) for span in re.findall(r"`([^`\n]+)`", part)]
        if [span for span in spans if " " in span] != SPOKEN:
            self.fault("docs/building.md: the commands within its sentences are not the ones that were run")
        for span in spans:
            if span.startswith("-") and not any(span in line.split() for lines in COMMANDS.values() for line in lines):
                self.fault(f"docs/building.md: no command there has {span}")
        for name in GUIDE:
            for span in re.findall(r"`((?:python|git|pip|mkdir|cmake|py|pwsh)\d? [^`\n]*)`|^```", self.page(name), re.M):
                self.fault(f"docs/guide/{name}.md has a command, which nobody has run: {span}")
        if "sdk.json" not in page:
            self.fault("docs/building.md does not name sdk.json")
        self.hosted(page)

    def hosted(self, page):
        """The jobs of the workflow with their systems, and each test that cannot run there with its reason and its command."""
        rows = [tuple(cell.strip() for cell in line.strip("|").split("|")) for line in page.splitlines() if line.startswith("| ")]
        flow = self.read(".github/workflows/build.yml")
        jobs = re.findall(r"^    name: ([^\n($]+?)(?: \([^\n]*)?\n(?:    (?!name:|steps:)[^\n]*\n)*?    runs-on: (\w+)-", flow, re.M)
        if len(jobs) != len(re.findall(r"^  [\w-]+:\n    name:", flow, re.M)) or not jobs:
            self.fault(".github/workflows/build.yml: its jobs were not found")
        jobs = [(name, {"windows": "Windows", "ubuntu": "Linux"}.get(system, system)) for name, system in jobs]
        there = [row[:2] for row in rows if len(row) == 3 and row[1] in ("Windows", "Linux")]
        for job in jobs:
            if job not in there:
                self.fault(f"docs/building.md has no row {' | '.join(job)}")
        for job in there:
            if job not in jobs:
                self.fault(f"docs/building.md: build.yml has no {' | '.join(job)}")
        script = self.read("tools/ci_tests.py")
        table = re.search(r"^NOT_THERE = (\{.*?^\})", script, re.S | re.M)
        excused = {name.split(".")[-1]: (name, reason) for name, reason in ast.literal_eval(table[1]).items()} if table else {}
        if not excused:
            self.fault("tools/ci_tests.py: NOT_THERE was not found")
        said = dict((name, (reason, how)) for name, reason, how in re.findall(r"^- `(test_\w+)`: (.+)\. Run `python3 ([^`]+)`\.$", page, re.M))
        bodies = "\n".join(path.read_text(encoding="utf-8") for path in sorted((self.root / "tests").glob("test_*.py")))
        for name, (whole, reason) in excused.items():
            body = re.search(rf"^    def {name}\(.*?(?=^    def |^class |\Z)", bodies, re.S | re.M)
            there, how = said.get(name, ("", ""))
            alone = how == f"-m unittest tests.{whole}"  # the test itself, or the words of the command that it runs
            if there != reason or not how or not body or not alone and ", ".join(f'"{word}"' for word in how.split()) not in body[0]:
                self.fault(f"docs/building.md does not say of {name}: {reason}, with the command that it runs")
        for name in set(said) - set(excused):
            self.fault(f"docs/building.md: {name} is not in NOT_THERE")

    def links(self):
        tracked_file = os.environ.get("IMPOSSIBLE_TRACKED_FILES")
        if tracked_file and Path(tracked_file).is_file():
            raw = Path(tracked_file).read_bytes().decode("utf-8", "replace")
            listed = [p for p in raw.split("\0") if p.startswith("docs/")]
        else:
            raw = subprocess.run(["git", "-c", f"safe.directory={self.root.resolve().as_posix()}", "-C", str(self.root), "ls-files", "-z", "docs"], capture_output=True, text=True, timeout=60).stdout
            listed = [p for p in raw.split("\0") if p]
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
                if name not in listed or not target.is_file() or target.resolve() != self.root.resolve() / name:
                    self.fault(f"{page}: {link} leads nowhere")
                    continue
                other = target.read_text(encoding="utf-8")
                if heading and heading not in {re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-") for h in re.findall(r"^#+ (.+)$", other, re.M)}:
                    self.fault(f"{page}: {link} has no such heading")
                if not heading and not other.startswith(f"# {title}\n"):
                    self.fault(f"{page}: {link} is called {title}, and that page is not")
                if page == pages[0]:
                    wanted.discard(name)
        for name in sorted(wanted):
            self.fault(f"docs/guide/start.md has no link to {name}")

    def private(self):
        """Says where, and never what: the report of a test is public."""
        own = [re.escape(word) for word in (getpass.getuser(), socket.gethostname()) if len(word) > 3]
        secret = re.compile(r"/home/|/mnt/|\b[a-z]:[\\/]+users\b|\\\\wsl|[\w.+-]+@[\w-]+\.\w+" + "".join(rf"|\b{word}\b" for word in own), re.I)
        for page in [f"docs/guide/{name}.md" for name in GUIDE] + ["docs/building.md"]:
            for number, line in enumerate(self.read(page).splitlines(), 1):
                if secret.search(line):
                    self.fault(f"{page}:{number} holds a private path, address or name")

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
            ("docs/guide/keys.md", "Left and right button together", "Left and left button together", "there is no row Left and right"),
            ("docs/guide/keys.md", "470 ms", "740 ms", "there is no row Long press"),
            ("docs/guide/keys.md", "| `Tab`, `Shift+Tab` |  | Moves between Change and Play with. |\n", "", "there is no row `Tab`, `Shift+Tab`"),
            ("docs/guide/keys.md", "| `Enter`, `Space` | on Play with or Change | Plays the offered board or reopens Custom board. |\n", "", "there is no row `Enter`, `Space`"),
            ("docs/guide/keys.md", "| `Escape` |  | Closes the offer without starting a board. |\n", "", "there is no row `Escape`"),
            ("docs/guide/keys.md", "| `Ctrl+Plus` |  | Zooms the board in. |\n", "", "there is no row `Ctrl+Plus`"),
            ("docs/guide/keys.md", "# Keys and pointer", "# Keys and pointer\n\nThe board cannot be zoomed yet.", "keys.md still says: The board cannot be zoomed yet."),
            ("docs/guide/accessibility.md", "# Accessibility", "# Accessibility\n\nThe board cannot be zoomed yet.", "accessibility.md still says: The board cannot be zoomed yet."),
            ("src/play.c", "    if (k == 'P') {", "    if (k == 'Q') return true;\n    if (k == 'P') {", "src/play.c acts on Q"),
            ("src/menus.c", "event->key == F10)", "event->key == F10 || event->key == F2 || event->key == 'M')", "src/menus.c acts on M"),
            ("src/window.c", "event->key == 9)", "(event->key == 9 || event->key == 'W'))", "src/window.c acts on W"),
            ("src/play.c", "    if (k == F2) {", "    if (k=='Q') return true;\n    if (k == F2) {", "src/play.c acts on Q"),
            ("src/play.c", "    if (k == F2) {", "    if (0x51 == k) return true;\n    if (k == F2) {", "compares a key with 0x51"),
            ("src/play.c", "    case HOME:", "    case INSERT: return 0;\n    case HOME:", "compares a key with INSERT"),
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
            ("docs/guide/files.md", "- **Play on** Goes on with the game.\n", "", "files.md does not say of Game not saved"),
            ("docs/guide/files.md", "- **Go back** Returns to the notice before.\n- **Close anyway** Ends", "- **Close anyway** Returns to the notice before.\n- **Go back** Ends", "files.md does not say of Close without retrying?"),
            ("src/session.c", 'v->notice = "Damaged save"', 'v->notice = "Broken save"', "src/session.c shows other notices or buttons"),
            ("src/session.c", 'v->primary = "Continue"', 'v->primary = "Retry"', "src/session.c shows other notices or buttons"),
            ("src/session.c", "        v->allow_play = true;\n", "", "src/session.c shows other notices or buttons"),
            ("docs/guide/accessibility.md", "The square that has the keyboard shows a ring.", "Everything is read aloud.", "accessibility.md, claims: the program has no Everything is read aloud."),
            ("tests/board_view_tests.c", "    CHECK(!contrast());\n", "", "board-view-tests does not run contrast"),
("tests/board_view_tests.c", "            CHECK((image[sides[j]]&0xffffff) == outline);\n", "", "contrast of board-view-tests does not check it any more"),
            ("tests/reading_tests.c", "    else if (way == 3) press(down ? DOWN : UP);\n", "", "scrolled of reading-tests does not check it any more"),
            ("docs/guide/keys.md", "| `H` | in practice | Shows a hint. |\n", "| `H` | in practice | Shows a hint. |\n" * 2, "stand there twice"),
            ("docs/guide/playing.md", "(keys.md)", "(files.md)", "files.md is called Keys and pointer"),
            ("docs/building.md", "--no-test", "--bogus", "nothing takes --bogus"),
            ("docs/performance.md", "--only-limits", "--only-bogus", "docs/performance.md: nothing takes --only-bogus"),
            ("docs/performance.md", "--busy 4", "--bogus 4", "docs/performance.md: nothing takes --bogus 4"),
            ("docs/performance.md", "tools/measure_use.py\n", "tools/measure_use.py --bogus\n", "docs/performance.md: nothing takes --bogus"),
            ("docs/performance.md", "tools/measure_use.py\n", "tools/measure_using.py\n", "docs/performance.md: tools/measure_using.py is not there"),
            ("tools/measure_input.py", 'add_argument("--busy"', 'add_argument("--loaded"', "docs/performance.md: nothing takes --busy"),
            ("docs/building.md", "--theme dark", "--bogus dark", "nothing takes --bogus dark"),
            ("docs/building.md", "python3 ../SDK/tools/app_build.py", "python3 ../SDK/tool/app_build.py", "nobody has run in sh: python3 ../SDK/tool/app_build.py"),
            ("docs/building.md", "python ../SDK/tools/app_build.py", "python3 ../SDK/tools/app_build.py", "nobody has run in powershell: python3 ../SDK"),
            ("docs/building.md", "pip install -r", "pip install -q", "nothing takes -q tools/ci-requirements.txt"),
            ("docs/building.md", "playwright install", "playright install", "nobody has run in sh: python3 -m playright"),
            ("docs/building.md", "mkdir -p build/frames\n", "", "has not each command of sh once and in its order"),
            ("docs/building.md", "```sh\npython3 tools/ci_tests.py", "```\npython3 tools/ci_tests.py", "nobody has run in a block without a shell"),
            ("docs/building.md", "--design-state playing", "--design-state plying", "nothing takes --design-state plying"),
            ("docs/building.md", "| Test on Linux | Linux |", "| Test on Linux | Windows |", "has no row Test on Linux | Linux"),
            ("docs/building.md", "| Every test ran |", "| Every test runs |", "build.yml has no Every test runs | Linux"),
            (".github/workflows/build.yml", "    name: Every test ran\n", "    name: Sum\n", "has no row Sum | Linux"),
            (".github/workflows/build.yml", "    name: Build on Linux\n    runs-on: ubuntu-24.04", "    name: Build on Linux\n    runs-on: windows-2025",
             "has no row Build on Linux | Windows"),
            ("docs/building.md", "- `test_input_is_seen_at_once`:", "- `test_input`:", "does not say of test_input_is_seen_at_once"),
            ("docs/building.md", "tests.test_sounds.Played.test_real_program", "tests.test_sounds", "does not say of test_real_program"),
            ("docs/building.md", "a hosted machine is not at 150 percent", "a hosted machine is small", "does not say of test_input_is_seen_at_once"),
            ("docs/building.md", "Run `python3 tools/measure_input.py --busy 4 --sounds`.", "Run it somehow.", "with the command that it runs"),
            ("docs/building.md", "python3 tools/measure_input.py --busy 4 --sounds", "python3 tools/ci_tests.py sdk", "with the command that it runs"),
            ("docs/building.md", "--busy 4 --sounds", "--busy --sounds", "the commands within its sentences are not the ones that were run"),
            ("docs/building.md", "--busy 4 --sounds", "--busy 4", "the commands within its sentences are not the ones that were run"),
            ("docs/building.md", "--busy 4 --sounds", "--sounds 4 --busy", "the commands within its sentences are not the ones that were run"),
            ("docs/building.md", "git -C ../SDK fetch", "git -C ../SDK", "the commands within its sentences are not the ones that were run"),
            ("docs/building.md", "`python3 tools/measure_input.py", "`python3 -B tools/measure_input.py", "the commands within its sentences are not the ones that were run"),
            ("docs/building.md", "Without `--no-test`", "Without `--test`", "no command there has --test"),
            ("tests/test_window.py", '"--busy", "4", "--sounds"', '"--busy", "3", "--sounds"', "with the command that it runs"),
            ("docs/guide/files.md", "# Files", "# Files\n\nRun `git status`.", "files.md has a command, which nobody has run: git status"),
            ("tools/ci_tests.py", "NOT_THERE = {\n", "NOT_THERE = {\n    \"test_play.Play.test_more\": \"why\",\n", "does not say of test_more: why"),
            ("docs/guide/files.md", "`game.bin.lock`", "`bad.lock`", "files.md does not say: `game.bin.lock`"),
            ("tests/sdk_tiers.json", '"winmm.dll"', '"winmm.dll", "ws2_32.dll"', "tier 3 of the SDK has ws2_32.dll now"),
            ("sdk.json", '"commit": "', '"commit": "0', "tests/sdk_tiers.json is of another SDK than sdk.json"),
            ("docs/guide/start.md", "(files.md)", "(file.md)", "file.md leads nowhere"),
            ("docs/guide/start.md", "(settings.md)", "(files.md)", "docs/guide/start.md has no link to docs/guide/settings.md"),
            ("docs/building.md", "tests.test_guide", "tests.test_guides", "tests.test_guides is not there"),
            ("docs/guide/files.md", "# Files", "# Files\n\nSee /home/someone/notes.", "docs/guide/files.md:3 holds a private path"),
            ("docs/guide/files.md", "# Files", "# Files\n\nSee C:/users/someone/notes.", "docs/guide/files.md:3 holds a private path"),
            ("docs/guide/files.md", "# Files", "# Files\n\nWrite to someone@example.com.", "docs/guide/files.md:3 holds a private path"),
        ]
        with tempfile.TemporaryDirectory() as folder:
            copy = Path(folder)
            for name in ("docs", "src", "engine", "tests", "tools"):
                shutil.copytree(ROOT / name, copy / name, ignore=shutil.ignore_patterns("__pycache__"))
            for name in ("CMakeLists.txt", "sdk.json"):
                shutil.copy(ROOT / name, copy)
            shutil.copytree(ROOT / ".github", copy / ".github")
            tracked_file = copy / ".tracked-docs.lst"
            tracked_docs = subprocess.run(["git", "-c", f"safe.directory={ROOT.resolve().as_posix()}", "-C", str(ROOT), "ls-files", "-z", "docs"], capture_output=True, check=True, timeout=60).stdout
            tracked_file.write_bytes(tracked_docs)
            from unittest import mock
            with mock.patch.dict(os.environ, IMPOSSIBLE_TRACKED_FILES=str(tracked_file)):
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
