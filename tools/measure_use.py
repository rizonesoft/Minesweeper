"""What the game takes at its heaviest: memory, handles, drawing objects, wake-ups and the time to its first picture.

    python3 tools/measure_use.py [--program Minesweeper.exe] [--times 1000] [--only start,hint,rest]

Impossible SDK measures every program as it opens (tools/program_limits.py, with each build). This measures what only the
game knows: a kept Hard game on hexagons, each thing that a player does again and again, and rest in each state. It uses
the SDK's own instrument, on a private desktop, with a profile of its own. Exit code 0 when all is within its limit, 1 when
something is not, and 2 when it could not be measured: a computer that is too busy, a full disk, a program that does not open.

Each time that an act is repeated, both of its halves have to show in the picture or in the saved game. One that did not is a
fault of the program, unless the game could not be saved: then nothing after it was measured.
A wake-up is a switch to a thread of the program, as Windows counts them.
"""
import argparse
import ctypes as ct
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
from measure_input import DPI, LEVELS, ROOT, places, saved, sdk_tools, spread

FIRST_MS, PRIVATE_KB = 300, 16600  # D01 T01 §27 and §30: what it took and a tenth
WORK_MS = 300  # of processor time until then, which other programs hardly change
KEPT = {"memory_kb": 256, "handles": 4, "drawing objects": 0, "window objects": 0}  # in SERIES times, what the SDK holds every program to
SERIES = 900
SPANS = 8  # so many series at most, as in the SDK
RESTS = ("before the first move", "paused", "after the end", "minimised", "locked")  # nothing at all is drawn or woken
CLOCK = "in play with the clock"
TICKS = 15  # pictures in 10 s: one a second, and now and then one more, when the timer of Windows comes a moment early
TICKING_MS = 50  # of processor time in those 10 s
# How much of the picture each act changes at its deepest point, at least. Less, and it did not reach the game.
ACTS = {"hover": .0002, "flag": .0002, "deal": .001, "hint": .01, "menu": .02, "dialog": .3, "pause": .1, "theme": .5}
PARTS = ("start", *ACTS, "rest")
NEW, REST = "changes nothing that is seen", "does not go back"  # what is wrong when a half of an act does not show
PATCH = 48  # pixels: so large is the part of the picture that tells the halves of an act apart
SECONDS = 10


def budget(only, times):
    """Seconds allowed for these parts at this count: full 1,000-time runs across all parts need more than 25 minutes."""
    return max(1500, 600 * len(only) * max(1, times // 500))


def judged(first, work, wait, busy, privates=()):
    """What is wrong with a start, and why its time cannot be judged: over the limit while a ready thread waits this long for a processor.
    The processor time and private memory are judged whatever else the computer does."""
    wrong = [f"first picture: {work:.0f} ms of processor time, the limit is {WORK_MS}"] if work > WORK_MS else []
    if privates and max(privates) > PRIVATE_KB:
        wrong.append(f"private memory {max(privates)} KB, the limit is {PRIVATE_KB}")
    late = f"first picture {first:.0f} ms, the limit is {FIRST_MS}"
    if first <= FIRST_MS:
        return wrong, None
    if wait > busy:
        return wrong, f"{late}, and a thread that is ready waits {wait:.0f} ms for a processor, more than {busy}"
    return wrong + [late], None


class Wrong(Exception):
    """The program did not do what it was told to."""


def allowed(count):
    """What so many times may leave behind. A shorter series has a smaller limit in the same proportion, so that a slow leak shows
    in it as well."""
    return {what: limit*count//SERIES for what, limit in KEPT.items()}


def grown(spans, limit, row=2):
    """What still grows after these series, as far as it is over the limit. So many quiet ones in a row end it. Two are needed,
    because Windows lets go of a few handles of its own at some time, which hides a slow leak, and a heap or store that fills up
    once has two quiet series after it."""
    least = min(max(spans[i:i + row]) for i in range(len(spans) - row + 1))
    return least if least > limit else 0


def growing(series, limits, row=2):
    """What grows in these series, by its name. Passes only when row consecutive series stay within every limit together."""
    if len(series) >= row and any(
        all(one[what] <= limits[what] for one in series[i:i + row] for what in KEPT)
        for i in range(len(series) - row + 1)
    ):
        return {}
    found = {}
    if len(series) >= row:
        found = {what: growth for what in KEPT if (growth := grown([one[what] for one in series], limits[what], row))}
    if found:
        return found
    return {what: peak for what in KEPT if (peak := max(one[what] for one in series)) > limits[what]}


def growth_failures(name, series, step, row=2):
    """Failure lines for every resource in KEPT that kept growing or never settled together."""
    limits = allowed(step)
    over = growing(series, limits, row)
    if not over:
        return []
    continuous = len(series) >= row and any(grown([one[what] for one in series], limits[what], row) for what in over)
    if continuous:
        return [f"{name}: {growth} {what} more with every {step} times, the limit is {limits[what]}"
                for what, growth in over.items()]
    if len(series) >= row:
        return [f"{name}: no {row} consecutive series within every limit together "
                f"(peak {peak} {what} in {step} times, limit {limits[what]})"
                for what, peak in over.items()]
    return [f"{name}: peak {peak} {what} in {step} times, the limit is {limits[what]}"
            for what, peak in over.items()]


def crop(frame, width, corner, size=PATCH):
    """The square patch of a top-down 32-bit picture at this corner."""
    left, top = corner
    stride = width*4
    return b"".join(frame[(top + y)*stride + left*4:(top + y)*stride + (left + size)*4] for y in range(size))


def check_step(name, n, half, wanted, before, shown, now):
    """The fault message when one half of an act did not show in its patch, or None."""
    if wanted == NEW and now == shown or wanted == REST and now != before:
        return f"{name}: at time {n + 1} its half {half} {wanted}"
    return None


def series_lines(series):
    """One line per series with signed deltas for every resource in KEPT."""
    return [f"  series {index}: " + ", ".join(f"{one[what]} {what}" for what in KEPT)
            for index, one in enumerate(series, 1)]


def start_act(game, name):
    """Resume the kept game and clear keyboard focus before pointer acts."""
    game.key(0x0D)  # Resume has the focus
    if name in ("hover", "flag"):
        game.click((2, 2))  # empty margin left of Difficulty (x < 6 px at 100% DPI)
    game.settle(.3)


def switches(process, program):
    """How often Windows has switched to a thread that runs the program's own code. Windows puts threads of its own into
    every process with a window; the one of its text input looks around some five times a second, whatever the program does."""
    kernel, native, own = ct.WinDLL("kernel32", use_last_error=True), ct.WinDLL("ntdll"), ct.WinDLL("psapi")
    kernel.OpenThread.restype = ct.c_void_p
    base, needed = ct.c_void_p(), ct.c_ulong()
    if not own.EnumProcessModules(process, ct.byref(base), ct.sizeof(base), ct.byref(needed)):  # the first is the program
        raise OSError("Windows does not say where the program is in memory")
    span = (ct.c_uint64*3)()
    if not own.GetModuleInformation(process, base, span, ct.sizeof(span)):
        raise OSError("Windows does not say how large the program is in memory")
    size = 1 << 20
    while True:
        data, need = ct.create_string_buffer(size), ct.c_ulong()
        state = native.NtQuerySystemInformation(5, data, size, ct.byref(need)) & 0xFFFFFFFF
        if state != 0xC0000004:
            break
        size *= 2
    if state:
        raise OSError(f"Windows gave no list of threads: {state:#x}")

    def number(at, wide=4):
        return int.from_bytes(ct.string_at(ct.addressof(data) + at, wide), "little")
    at = 0
    while number(at + 0x50, 8) != program:
        if not number(at):
            raise OSError("Windows does not list the process")
        at += number(at)
    found = {}
    for i in range(number(at + 4)):
        thread = at + 0x100 + 0x50*i
        name = number(thread + 0x30, 8)
        handle, start = ct.c_void_p(kernel.OpenThread(0x40, 0, name)), ct.c_uint64()
        if not handle:
            continue  # it ended meanwhile
        refused = native.NtQueryInformationThread(handle, 9, ct.byref(start), 8, None)
        kernel.CloseHandle(handle)
        if refused:
            raise OSError(f"Windows does not say what a thread runs: {refused & 0xFFFFFFFF:#x}")
        if base.value <= start.value < base.value + (span[1] & 0xFFFFFFFF):
            found[name] = number(thread + 0x40)
    if not found:
        raise OSError("no thread of the program was found")
    return found


def kept(state="play", practice=False, other=False):
    """The kept game: Hard on hexagons, with its first square open. The other one has one of its mines elsewhere."""
    mines, alone = spread(1, *LEVELS["hard"][1:])
    if other:
        mines = {*sorted(mines)[:-1], alone[-1]}
    data = bytearray(saved("hard", 1, None if state == "fresh" else mines)[:-4])
    data[7], data[13], data[14] = practice, 1, 1  # the light theme, whatever Windows has, and question marks
    return bytes(data) + zlib.crc32(data).to_bytes(4, "little")


def inside(path, times, only, warm, spans, arguments):
    import private_desktop
    import program_limits
    private_desktop.require_private_job()
    ct.WinDLL("winmm").timeBeginPeriod(1)
    failures, unmeasured = [], []
    mines, alone = spread(1, *LEVELS["hard"][1:])

    def differ(a, b):
        """How much of the picture is another."""
        a, b = (memoryview(one).cast("I")[::7] for one in (a, b))
        return sum(x != y for x, y in zip(a, b))/len(a)

    class Game(program_limits.Program):
        """One start of the real program with a game of its own."""

        def __init__(self, data):
            self.folder = Path(tempfile.mkdtemp(prefix="minesweeper-use-"))
            try:
                (self.folder / "Minesweeper").mkdir()
                (self.folder / "Minesweeper" / "game.bin").write_bytes(data)
                # From a folder of Windows, as a player starts it: a disk of WSL is a network to Windows, and takes a second.
                super().__init__([shutil.copy(path, self.folder), *arguments], self.folder)
                self.first = self.open()
                worked = self.cycles()
                self.worked = worked/self.cycles_per_ms()
                self.settle(.3)
                now = self.user.GetDpiForWindow(self.window)
                self.dpi = now
                rect = self.w.RECT()
                self.user.GetClientRect(self.window, self.c.byref(rect))
                self.width, self.height = rect.right, rect.bottom
                # Places are told for the scale of the times. All but the first picture is counted, at any scale.
                scale = now/DPI
                told = SimpleNamespace(width=rect.right/scale, height=rect.bottom/scale)
                self.at = {i: tuple(round(v*scale) for v in at) for i, at in places(told, "hard", 1).items()}
                if max(alone) not in self.at:
                    raise Wrong("the window did not show the kept game: its size is another")
            except BaseException:
                self.close()
                raise

        def close(self):
            if hasattr(self, "child"):
                super().close()
            shutil.rmtree(self.folder, ignore_errors=True)

        def file(self):
            return (self.folder / "Minesweeper" / "game.bin").read_bytes()

        def restored(self, data):
            """This very game is on the window: a flag set on one of its squares is the one square that its file then has changed."""
            tile = alone[0]
            self.key(13)  # Resume has the focus
            self.settle(.3)
            self.click(self.at[tile], True)
            self.settle(.3)
            now = self.file()
            same = len(now) >= len(data) and now[4:13] == data[4:13]  # level, shape, size, mines and state
            if not same or [i for i in range(250, len(data) - 4) if now[i] != data[i]] != [250 + tile] or list(self.folder.glob("Minesweeper/*.damaged*")):
                self.missed("the window did not show the kept game, so nothing was measured on it")

        def missed(self, text):
            """What did not happen is a fault, unless a move shows and is not saved: a full disk, or a file that another holds."""
            at = self.at[max(alone)]
            for keys in ((27, 27), (13,)):  # close what is open, then resume: Escape may have hidden the board
                for code in keys:
                    self.key(code)
                self.send(0x200, 0, at[0] | at[1] << 16)
                before, data = self.look(self.around(at)), self.file()
                self.click(at, True)
                if self.look(self.around(at)) != before:
                    if self.file() == data:
                        raise program_limits.NotMeasured(f"{text}: the game could not be saved")
                    break
            raise Wrong(text)

        def around(self, at):
            """The part of the picture with this point in its middle."""
            return tuple(max(0, min(v - PATCH//2, size - PATCH)) for v, size in zip(at, (self.width, self.height)))

        def most(self, a, b):
            """The part of the picture in which most pixels differ between two whole ones."""
            count = {}
            for y in range(0, self.height, 4):
                for x in range(0, self.width, 4):
                    if a[(y*self.width + x)*4:(y*self.width + x)*4 + 4] != b[(y*self.width + x)*4:(y*self.width + x)*4 + 4]:
                        place = x//PATCH, y//PATCH
                        count[place] = count.get(place, 0) + 1
            place = max(count, key=count.get) if count else (0, 0)
            return self.around(tuple(v*PATCH + PATCH//2 for v in place))

        def change(self, act):
            """How much of the picture an act changes."""
            before = self.look()
            act()
            self.settle(.3)
            return differ(before, self.look())

        def key(self, code, message=0x100):
            self.send(message, code, 1)
            self.send(message + 1, code, 0xC0000001 - (1 << 32))

        def click(self, at, right=False):
            down = 0x204 if right else 0x201
            point = at[0] | at[1] << 16
            self.send(0x200, 0, point)
            self.send(down, 2 if right else 1, point)
            self.send(down + 1, 0, point)

        def paint(self):
            self.send(0xF)

        def look(self, corner=None):
            """The picture of the window as it is shown, or the part of it at this corner."""
            (left, top), wide, high = corner or (0, 0), PATCH if corner else self.width, PATCH if corner else self.height
            user, gdi, w = self.user, ct.WinDLL("gdi32"), self.w
            for function in (user.GetDC, gdi.CreateCompatibleDC, gdi.CreateDIBSection, gdi.SelectObject):
                function.restype = w.HANDLE
            self.paint()
            screen = w.HANDLE(user.GetDC(self.window))
            memory, bits = w.HANDLE(gdi.CreateCompatibleDC(None)), ct.c_void_p()
            sheet = w.HANDLE(gdi.CreateDIBSection(memory, (w.DWORD*10)(40, wide, -high, 1 | 32 << 16), 0, ct.byref(bits), None, 0))
            old = w.HANDLE(gdi.SelectObject(memory, sheet))
            if not gdi.BitBlt(memory, 0, 0, wide, high, screen, left, top, 0xCC0020):
                raise ct.WinError()
            gdi.GdiFlush()
            data = ct.string_at(bits, wide*high*4)
            gdi.SelectObject(memory, old)
            gdi.DeleteObject(sheet)
            gdi.DeleteDC(memory)
            user.ReleaseDC(self.window, screen)
            return data

        def uses_now(self):
            memory, handles, drawing, window = self.sample()
            return dict(zip(KEPT, (memory//1024, handles, drawing, window)))

    def fail(text):
        failures.append(text)
        print("  over:", text, flush=True)

    def start():
        firsts, works, waits, privates, dpi = [], [], [], [], DPI
        data = kept()
        for _ in range(12):
            game = Game(data)
            try:
                dpi = game.dpi
                firsts.append(game.first)
                works.append(game.worked)
                privates.append(game.uses_now()["memory_kb"])
                for _ in range(100):
                    game.rest()
                waits += game.waits
                game.restored(data)
            finally:
                game.close()
            if min(firsts) <= FIRST_MS and len(firsts) >= 3:
                break
        print(f"start with a kept Hard game: first picture {min(firsts):.0f} ms, best of {len(firsts)} (median {statistics.median(firsts):.0f}), "
              f"{min(works):.0f} ms of processor time; private memory {max(privates)} KB", flush=True)
        # Two at once: each has its own game, and what one saves is not in the file of the other.
        games, both = [], (kept(), kept(other=True))
        try:
            for data in both:
                games.append(Game(data))
            for game, data in zip(games, both):
                game.restored(data)
        finally:
            for game in games:
                game.close()
        if dpi != DPI:
            wrong, _ = judged(0, min(works), 0, program_limits.BUSY, privates)
            reason = f"this display is at {dpi*100//96} percent, and the first picture has its limit at {DPI*100//96}"
        else:
            wrong, reason = judged(min(firsts), min(works), statistics.median(waits), program_limits.BUSY, privates)
        for text in wrong:
            fail(text)
        if reason:
            unmeasured.append(reason)

    def acts():
        RIGHT, DOWN, HOME, END, TAB, ENTER, ESCAPE, F2, F10 = 0x27, 0x28, 0x24, 0x23, 9, 13, 27, 0x71, 0x79

        def more(game, letter=None):
            game.key(F10, 0x104)
            game.key(RIGHT)
            game.key(DOWN)
            if letter:
                game.key(ord(letter))
                game.key(ENTER)

        def closed(game):
            game.key(ESCAPE)
            game.key(ESCAPE)

        # Each act stops where one of its halves has to show: in the picture, NEW or as at REST, and in what byte of the saved game.
        def hover(game, n):
            """With the middle button down, which means nothing to the game: Windows takes away a pointer that it was only told of."""
            at = game.at[alone[n % 200]]
            game.send(0x207, 16, at[0] | at[1] << 16)
            game.send(0x200, 16, at[0] | at[1] << 16)
            yield NEW, None
            game.send(0x208, 0, at[0] | at[1] << 16)
            yield NEW, None  # changes the picture by itself, and must not pass for the press
            game.send(0x201, 1, at[0] | at[1] << 16)
            yield NEW, None
            game.send(0x200, 1, 2 | 2 << 16)  # let go elsewhere, which opens nothing
            game.send(0x202, 0, 2 | 2 << 16)
            yield REST, None

        def flag(game, n):
            tile = alone[n % 200]
            for mark in (1, 2, 0):  # flag, question mark, empty
                game.click(game.at[tile], True)
                yield NEW, (250 + tile, mark << 2)

        def deal(game, n):
            game.key(F2)
            yield None, (12, 0)
            game.click(game.at[alone[n % 200]])
            yield None, (12, 1)

        def hint(game, n):
            game.key(ord("H"))
            yield NEW, None
            game.key(ESCAPE)
            yield REST, None

        def menu(game, n):
            more(game)
            yield NEW, None
            closed(game)
            yield REST, None

        def dialog(game, n):
            more(game, "SH"[n % 2])
            yield NEW, None
            closed(game)
            yield REST, None

        def pause(game, n):
            game.key(ord("P"))
            yield NEW, None
            game.key(ord("P"))
            yield REST, None

        def theme(game, n):
            """Dark and light in turn, chosen in Settings."""
            more(game)
            game.key(END)
            game.key(ENTER)
            game.key(TAB)
            game.key(ENTER)
            game.key(HOME)
            game.key(DOWN)
            if not n % 2:
                game.key(DOWN)
            game.key(ENTER)
            closed(game)
            yield NEW, (13, 2 - n % 2)

        def once(game, act, n, corner):
            """One time of an act, each part of it seen."""
            before = shown = game.look(corner)
            for half, (wanted, byte) in enumerate(act(game, n), 1):
                now = game.look(corner)
                fault = check_step(act.__name__, n, half, wanted, before, shown, now)
                if fault:
                    game.missed(fault)
                if byte and game.file()[byte[0]] != byte[1]:
                    game.missed(f"{act.__name__}: at time {n + 1} its half {half} is not in the saved game")
                shown = now

        for act in (hover, flag, deal, hint, menu, dialog, pause, theme):
            name, share, began_at = act.__name__, ACTS[act.__name__], time.perf_counter()
            if name not in only:
                continue
            game = None
            try:
                game = Game(kept(practice=name == "hint"))
                start_act(game, name)
                seen, corners = [], []
                for n in range(2):  # how much it changes, and where that is seen best
                    before = game.look()
                    frames, steps, most = [], [], (0, before)
                    for half, (wanted, byte) in enumerate(act(game, n), 1):
                        now = game.look()
                        if byte and game.file()[byte[0]] != byte[1]:
                            game.missed(f"{name}: at time {n + 1} its half {half} is not in the saved game")
                        frames.append(now)
                        steps.append((half, wanted))
                        most = max(most, (differ(before, now), now), key=lambda one: one[0])
                    seen.append(most[0])
                    corner = game.most(before, most[1])
                    corners.append(corner)
                    patch_at = game.around(game.at[alone[n % 200]]) if act in (hover, flag) else corner
                    before_patch = shown_patch = crop(before, game.width, patch_at)
                    for (half, wanted), frame in zip(steps, frames):
                        now_patch = crop(frame, game.width, patch_at)
                        fault = check_step(name, n, half, wanted, before_patch, shown_patch, now_patch)
                        if fault:
                            game.missed(fault)
                        shown_patch = now_patch
                if min(seen) < share:
                    game.missed(f"{name}: changed {min(seen):.4f} of the picture, and at least {share} was to change: the act did not reach the game")

                def run(count):
                    for n in range(count):
                        once(game, act, n, game.around(game.at[alone[n % 200]]) if act in (hover, flag) else corners[n % 2])
                    game.settle(.3)
                run(warm - 2)
                last, limits = game.uses_now(), allowed(times - warm)
                series = []
                for _ in range(spans):
                    run(times - warm)
                    now = game.uses_now()
                    series.append({what: now[what] - last[what] for what in KEPT})
                    last = now
                    if len(series) > 1 and not growing(series, limits):
                        break
                total = warm + len(series)*(times - warm)
                print(f"{name}, {total} times: " + ", ".join(f"{max(0, series[-1][what])} {what}" for what in KEPT) + f" more with {times - warm} times after {warm}; "
                      f"changes {min(seen):.2%} of the picture; {time.perf_counter() - began_at:.0f} s, {len(series)} series", flush=True)
                for line in series_lines(series):
                    print(line, flush=True)
                for text in growth_failures(name, series, times - warm):
                    fail(text)
            except Wrong as error:
                fail(str(error))
            finally:
                if game:
                    game.close()

    def reached(game, name):
        """The game was in this state all along, and goes on from it."""
        P, F2 = ord("P"), 0x71
        if name.startswith("before"):
            return game.file()[12] == 0 and game.change(lambda: game.click(game.at[0])) >= .0002 and game.file()[12] == 1
        if name == "paused":
            return game.change(lambda: game.key(13)) >= ACTS["pause"]
        if name == "after the end":
            return game.file()[12] == 3 and game.change(lambda: game.key(F2)) >= .001 and game.file()[12] == 0
        if name == "minimised":
            iconic = game.user.IsIconic(game.window)
            game.send(0x112, 0xF120)
            game.settle(.5)
            return iconic and not game.user.IsIconic(game.window) and game.change(lambda: game.key(P)) >= ACTS["pause"]
        if name == "locked":
            deaf = game.change(lambda: game.key(P)) == 0
            game.send(0x2B1, 8)
            game.settle(.3)
            return deaf and game.change(lambda: game.key(P)) >= ACTS["pause"]
        return game.file()[12] == 1 and game.change(lambda: game.key(P)) >= ACTS["pause"]

    def rest():
        for name in (*RESTS, CLOCK):
            game = Game(kept("fresh" if name.startswith("before") else "play"))
            try:
                at = game.at
                if not name.startswith("before") and name != "paused":
                    game.key(13)
                if name == "after the end":
                    game.click(at[min(m for m in mines if m in at)])
                if name == "minimised":
                    game.send(0x112, 0xF020)
                if name == "locked":
                    game.send(0x2B1, 7)
                game.paint()
                game.settle(1)
                time.sleep(2)
                shown = game.frames()[0]
                each, cycles, before = game.cycles_per_ms(), game.cycles(), switches(game.handle, game.child.pid)
                time.sleep(SECONDS)
                after = switches(game.handle, game.child.pid)
                woke, spent = sum(after[name] - before.get(name, 0) for name in after), (game.cycles() - cycles)/each
                shown = game.frames()[0] - shown  # one that ended or hangs rests as well, and does not answer this
                print(f"{name}, {SECONDS} s without input: {shown} pictures, {woke} wake-ups, {spent:.1f} ms of processor time", flush=True)
                if name in RESTS and (woke or shown):
                    fail(f"{name}: {woke} wake-ups and {shown} pictures in {SECONDS} s, and there was nothing to do")
                if name == CLOCK and not SECONDS - 1 <= shown <= TICKS:
                    fail(f"{name}: {shown} pictures in {SECONDS} s, the limit is {TICKS}, and less than {SECONDS - 1} is no clock")
                if name == CLOCK and spent > TICKING_MS:
                    fail(f"{name}: {spent:.1f} ms of processor time in {SECONDS} s, the limit is {TICKING_MS}")
                if not reached(game, name):
                    game.missed(f"{name}: the game was not in that state")
            except Wrong as error:
                fail(str(error))
            finally:
                game.close()

    try:
        with tempfile.TemporaryDirectory(prefix="minesweeper-player-") as player:
            # Should a game ever miss its own folder, it finds this one and never that of the player.
            os.environ.update(dict.fromkeys(("LOCALAPPDATA", "APPDATA", "USERPROFILE"), player))
            (Path(player) / "Minesweeper").mkdir()
            decoy = saved("easy", 0)  # a real game of another size, so that a window which reads it is told by its own
            (Path(player) / "Minesweeper" / "game.bin").write_bytes(decoy)
            if arguments:
                arguments = [*arguments, player]  # for the fault that reads it
            try:
                if "start" in only:
                    try:
                        start()
                    except Wrong as error:
                        fail(str(error))
                acts()
                if "rest" in only:
                    rest()
            except (OSError, program_limits.NotMeasured, subprocess.SubprocessError) as error:
                unmeasured.append(f"{type(error).__name__}: {error}")
            left = [path for path in Path(player).rglob("*") if path.is_file()]
            if len(left) != 1 or left[0].read_bytes() != decoy:
                fail("a game was read or written outside its own folder")
    except (OSError, program_limits.NotMeasured, subprocess.SubprocessError) as error:
        unmeasured.append(f"{type(error).__name__}: {error}")
    for failure in failures:
        print("FAIL:", failure)
    for text in unmeasured:
        print("NOT MEASURED:", text)
    return 1 if failures else 2 if unmeasured else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=Path(os.environ.get("IMPOSSIBLE_BUILD") or ROOT / "build" / ("windows" if os.name == "nt" else "linux")) / "Minesweeper.exe")
    parser.add_argument("--times", type=int, default=1000)
    parser.add_argument("--only", default=",".join(PARTS), help=f"of {', '.join(PARTS)}")
    parser.add_argument("--warm", type=int, default=100, help="so many times come before the count")
    parser.add_argument("--spans", type=int, default=SPANS, help="so many series at most, before growth counts as growth")
    parser.add_argument("arguments", nargs="*", help="of the program, which is a test's")
    parser.add_argument("--inside", type=Path, help=argparse.SUPPRESS)  # the tools of the SDK as Windows names them
    args = parser.parse_args()
    only = args.only.split(",")
    if not set(only) <= set(PARTS) or args.warm < 2 or args.times < 2*args.warm or args.spans < 2:
        parser.error(f"--only takes {', '.join(PARTS)}, --times is at least twice --warm, and --spans at least 2")
    tools = args.inside or sdk_tools(args.program)
    sys.path.insert(0, str(tools))
    sys.dont_write_bytecode = True
    if args.inside:
        return inside(str(args.program), args.times, only, args.warm, args.spans, args.arguments)
    import private_desktop

    def windows(path):
        path = Path(path).resolve()
        return str(path) if os.name == "nt" else subprocess.check_output(["wslpath", "-w", path], text=True).strip()
    if os.name == "nt":
        python = [sys.executable]
    else:
        found = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
        python = [found] if found else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
    done = private_desktop.run([*python, "-B", windows(__file__), "--inside", windows(tools), "--program", windows(args.program), "--times", str(args.times),
                                "--only", args.only, "--warm", str(args.warm), "--spans", str(args.spans), "--", *args.arguments],
                               timeout=budget(only, args.times), capture_output=False, text=True, force_private=True, normal_priority=True)
    return done.returncode


if __name__ == "__main__":
    sys.exit(main())
