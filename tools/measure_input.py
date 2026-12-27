"""Time the real window from an input to the end of the paint that shows it.

    python3 tools/measure_input.py [--program Minesweeper.exe] [--boards easy,custom] [--busy 4] [--limit 50] [--sounds]
                                   [--commit <commit>]

At 150 percent, on a private desktop and in a profile of its own. What an input
shows is read from the pixels of the very square, so an input that never shows
is a failure. It exits 1 and names each input whose 95th percentile is over the
limit. A board that is over it is timed twice more, and the percentile is that of
all its times: no slow one is left out. An input that never shows fails at once.
Of the first opening of a fresh board three things are timed, each against its own
limit: its press, the deal, and from the end of the deal to the picture. The clock
of a game begins where its deal ends. P stops it, and the saved game says how long
it ran.

A hover, a press and a key count from the first picture that looks as design/SPEC.md
says, in the light theme. Another look is not taken for it, however soon it comes.

--commit times the program that the green Build of a commit made and tested, and no
other: tools/ci_tests.py fetches it and compares it with the manifest of that Build.

--busy 4 is four busy cores of the whole machine beside the game and this program: what others
take counts, and only what is missing is added. It is read each second for as long as the times
are taken, so a load is added when other work ends. The last line says how many cores were busy.
Fewer than that in one second is a failure, whatever the times are: they are taken again.

With --sounds the game plays its sounds meanwhile, and a mixer that does not know the
program after them is a failure.

A flag or an opening shows with the first picture on the way from what a covered
square looks like (at rest, below the pointer or pressed) to what stands there in
the end. A square that is only let go is one of the covered looks and does not count.
"""
import argparse
import hashlib
import math
import os
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import threading
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mixer import peaks

ROOT = Path(__file__).resolve().parents[1]
LEVELS = {"easy": (0, 10, 10, 14), "medium": (1, 15, 13, 34), "hard": (2, 24, 16, 81), "custom": (3, 40, 24, 180)}
SAMPLES = 100
FIRSTS = 20  # each needs a window of its own
SERIES = 3
DPI = 144
RING = 60  # so many pixels of a ring of 1 DIP at least have its full colour
FOCUS = 300  # and of that of the focus, which is 2 wide: a corner of the next one has 67
PLAIN = 20  # so many values of a picture have to differ
LIGHT = 1  # the choice of a theme in a saved game
READY, PLAYING = 0, 1
DEAL = {"custom": 2000}  # of a level it is 100 (D01 T01 §4)


def run_series(take, failures, series=SERIES, notice=lambda msg: print(msg, flush=True)):
    """Run one series; if only limit failures appear, take both remaining series and judge all times together."""
    retrying = False
    for index in range(series):
        before = len(failures)
        take()
        added = failures[before:]
        slow = [f for f in added if "the limit is" in f]
        if len(slow) < len(added):
            break
        if index == 0 and not slow:
            break
        if index + 1 == series:
            break
        if not retrying:
            retrying = True
            notice("  over the limit, so more times are taken: " + "; ".join(slow))
        del failures[before:]


def neighbours(shape, width, count, i):
    """As engine/board.c has them."""
    found, odd = [], i//width % 2
    for dy in (-1, 0, 1):
        row = i + dy*width
        if not 0 <= row < count:
            continue
        shifted = shape and dy
        if i % width and not (shifted and odd):
            found.append(row - 1)
        if dy:
            found.append(row)
        if i % width + 1 < width and (not shifted or odd):
            found.append(row + 1)
    return found


def spread(shape, width, height, mines):
    """Mines that give as many squares as possible a number, so that most open alone."""
    count, placed, numbered = width*height, set(), set()
    around = [neighbours(shape, width, count, i) for i in range(count)]
    for _ in range(mines):
        best = max((i for i in range(1, count) if i not in placed), key=lambda i: len(set(around[i]) - numbered - placed))
        placed.add(best)
        numbered.update(around[best])
    alone = [i for i in range(1, count) if i not in placed and i in numbered]
    return placed, alone


def placements(squares, count):
    """The squares to flag, one time after another, and whether each still has its flag: a board has fewer of them than the times."""
    marked = set()
    for n in range(count):
        square = squares[n*7 % len(squares)]
        yield square, square in marked
        marked.add(square)


def saved(board, shape, mines=None, sounds=0):
    """A game file: fresh, or one in play whose first square is open."""
    level, width, height, count = LEVELS[board]
    state = READY if mines is None else PLAYING
    cells = bytearray(width*height)
    head = bytearray(250)
    for i in mines or ():
        cells[i] = 1
    if state == PLAYING:
        cells[0] |= 2
    head[:18] = b"MSWP" + bytes((2 if state else 5, level, shape, 0, width, height)) + count.to_bytes(2, "little") + bytes(
        (state, LIGHT, 0, 1, sounds, 1))
    # The mines of a fresh one are dealt with its first move.
    body = bytes(head) + (bytes(cells) if state else bytes(2 + 2*width*height))
    return body + zlib.crc32(body).to_bytes(4, "little")


def board_size(shape, cols, rows, side):
    """Board box in DIPs, matching zoom_board_size in src/zoom.c."""
    if shape:
        pitch = side + 2
        return cols*pitch + pitch//2 + 16, 16 + 2*rows + side*(866*rows + 300)/1000
    step = side + 3
    return step*cols - 3 + 12, step*rows - 3 + 12


def tile_side(window, board, shape, maximized=False, dpi=DPI):
    """Effective base tile side in DIPs, matching zoom_tile_size in src/zoom.c."""
    _, cols, rows, _ = LEVELS[board]
    room_w = round(window.width*96/dpi) - 28
    room_h = round(window.height*96/dpi) - 174
    floor_s = 24 if cols >= 16 else 28
    ceil_s = 52 if maximized else 36
    if room_w <= 0 or room_h <= 0:
        return floor_s if maximized else 36
    for side in range(ceil_s, floor_s - 1, -1):
        bw, bh = board_size(shape, cols, rows, side)
        if int(bw) <= room_w and int(bh + 0.5) <= room_h:
            return side
    return floor_s


def capture_sizes(side, dpi=DPI):
    """Inner and outer square capture sizes in pixels for a tile of `side` DIPs."""
    tile_px = round(side*dpi/96)
    inner = max(12, round(tile_px*33/54))
    outer = tile_px + (9 if tile_px % 2 == 0 else 8)
    return inner, outer


def places(window, board, shape, side=None):
    """The centre of each square that sits cleanly inside the board viewport, in client pixels."""
    _, width, height, _ = LEVELS[board]
    if side is None:
        side = tile_side(window, board, shape)
    bw, bh = board_size(shape, width, height, side)
    w_dip = round(window.width*96/DPI)
    h_dip = round(window.height*96/DPI)
    wrap_w = min(bw, max(40, w_dip - 28))
    wrap_h = min(bh, max(40, h_dip - 174))
    ox = (w_dip - wrap_w)/2
    oy = 134
    _, outer = capture_sizes(side, DPI)
    margin = outer//2 + 1
    bar_pad = round(14*DPI/96) if bw > w_dip - 28 + 2 or bh > h_dip - 174 + 2 else 0
    left_px = ox*DPI/96 + margin
    right_px = (ox + wrap_w)*DPI/96 - margin - bar_pad
    top_px = oy*DPI/96 + margin
    bottom_px = (oy + wrap_h)*DPI/96 - margin - bar_pad
    found = {}
    for i in range(width*height):
        x, y = i % width, i//width
        if shape:
            pitch = side + 2
            centre = ox + 8 + pitch*x + (pitch/2)*(y % 2) + side/2, oy + 8 + (2 + 0.866*side)*y + 0.577*side
        else:
            step = side + 3
            centre = ox + 6 + step*x + side/2, oy + 6 + step*y + side/2
        at = tuple(round(c*DPI/96) for c in centre)
        if left_px <= at[0] <= right_px and top_px <= at[1] <= bottom_px:
            found[i] = at
    return found


def arrives(frame, looks, final):
    """Whether a picture is on the way from one of these looks to the final one."""
    def apart(a, b):
        return sum(abs(x - y) > 2 for x, y in zip(a, b))
    if any(apart(frame, look) < PLAIN for look in looks):
        return False
    return any(sum(min(l, f) - 2 <= v <= max(l, f) + 2 for v, l, f in zip(frame, look, final)) >= .98*len(frame) for look in looks)


def colours(text=None):
    """The light colours of the table in design/SPEC.md, each as red, green and blue. Those with an alpha are left out."""
    if text is None:
        text = (ROOT / "design/SPEC.md").read_text(encoding="utf-8")
    rows = re.findall(r"^\| `(\w+)` +\|.*\| `#([0-9a-f]{6})` +\|$", text, re.M)
    return {name: tuple(bytes.fromhex(value)) for name, value in rows}


def near(picture, colour, apart=24):
    """How many pixels of a picture, which is all its blue, then its green, then its red, are of this colour."""
    size = len(picture)//3
    return sum(all(abs(value - wanted) <= apart for value, wanted in zip(pixel, colour))
               for pixel in zip(picture[2*size:], picture[size:2*size], picture[:size]))


def looks_of(spec, side=36):
    """What a square has to look like after each input, by its picture with what lies around it.

    Default `side=36` matches 63x63 pixels at 150 percent; shrunk tiles scale inner, outer, and thresholds proportionally.
    A flag and an opening are told by where they lead: `arrives` takes the first picture on the way there."""
    ink, mark = (27, 27, 27), (168, 63, 0)  # primary text, 89 percent black on light; a flag on a covered square
    inner_side, outer_side = capture_sizes(side, DPI)
    scale_ratio = inner_side / 33
    face = inner_side*inner_side
    ring_need = max(20, round(RING*scale_ratio))
    focus_need = max(80, round(FOCUS*scale_ratio))
    min_sector = max(2, round(3*scale_ratio))
    lo = (outer_side - inner_side)//2
    hi = lo + inner_side
    mid = outer_side//2
    ring_radius = max(10, inner_side//2)
    LIGHT = (212, 226, 240)  # what a ring lies between: the gap and a lighter face
    plane_len = outer_side*outer_side

    def inside(picture):
        return bytes(picture[plane*plane_len + y*outer_side + x] for plane in range(3) for y in range(lo, hi) for x in range(lo, hi))

    def around(picture, colour):
        """Whether this colour goes all the way around the inside: each twelfth of the turn has some of it.

        A side that lies between two pixels shows in both, each with a part of the colour over the light around it. Two fifths are enough."""
        def has(pixel):
            part = 1 - (pixel[0] - colour[0])/(LIGHT[0] - colour[0])
            return part >= .4 and all(abs(value - light - (wanted - light)*min(part, 1)) <= 24 for value, wanted, light in zip(pixel, colour, LIGHT))
        found = [0]*12
        for i, pixel in enumerate(zip(picture[2*plane_len:], picture[plane_len:2*plane_len], picture[:plane_len])):
            x, y = i % outer_side - mid, i//outer_side - mid
            if max(abs(x), abs(y)) >= ring_radius and has(pixel):
                found[int((math.atan2(y, x)/math.tau) % 1*12)] += 1
        return min(found) >= min_sector

    def ringed(picture):
        return near(picture, ink) >= focus_need and around(picture, ink)

    def flat(picture):
        return near(inside(picture), spec["open"], 2)

    def accent(picture):
        return near(picture, spec["cyan"]) >= ring_need

    def lighter(picture):  # than the lightest that a covered square is at rest, which its top is
        middle = inside(picture)
        return sum(all(value > rest for value, rest in zip(pixel, spec["t1"]))
                   for pixel in zip(middle[2*face:], middle[face:2*face], middle[:face])) >= .95*face

    return {
        "hover": lambda picture: accent(picture) and around(picture, spec["cyan"]) and lighter(picture) and flat(picture) < face//2
        and not near(picture, ink) >= focus_need,
        "press": lambda picture: flat(picture) > .98*face and not accent(picture) and not near(picture, ink) >= focus_need,
        "key": ringed,
        "flag": lambda picture: near(picture, mark) >= ring_need and flat(picture) < face//2,
        "opening": lambda picture: flat(picture) >= face//2 and near(picture, mark) < ring_need,
    }


class Load:
    """Keeps `wanted` cores busy beside the game: told each second how many were, it starts what is missing and ends what is too much.

    start() gives a load of one core, with kill() and wait(seconds)."""
    SPARE = .5  # it aims so much higher, so that other work which varies a little does not go below

    def __init__(self, wanted, start):
        self.wanted, self.start, self.running, self.seconds = wanted, start, [], []

    def second(self, busy, counted=True):
        """`busy` cores were in use in the last second, the loads of its own among them."""
        if counted:
            self.seconds.append(busy)
        need = max(self.wanted - len(self.running), min(math.ceil(self.wanted + self.SPARE - busy), self.wanted + 1 - len(self.running)))
        for _ in range(max(0, need)):
            self.running.append(self.start())
        if len(self.running) > self.wanted and busy - 1 > self.wanted + 2*self.SPARE:
            self.end(self.running.pop())

    @staticmethod
    def end(one):
        one.kill()
        one.wait(10)

    def stop(self):
        while self.running:
            self.end(self.running.pop())

    def told(self):
        """What was seen, and what is wrong with it or None."""
        if not self.seconds:
            return "no second of the load was read", "no second of the load was read"
        short = sum(busy < self.wanted for busy in self.seconds)
        said = f"busy cores beside the game: {statistics.median(self.seconds):.1f} in the median, {min(self.seconds):.1f} at least, " \
               f"fewer than {self.wanted} in {short} of {len(self.seconds)} seconds"
        return said, f"the load was not there the whole time, take the times again: {said}" if short else None


def percentile(times, part):
    """The value that this part of the times does not pass. Of less than 20, 95 percent is the worst, whatever it was."""
    if part*len(times) > len(times) - 1:
        raise ValueError(f"{len(times)} times are too few for {part:.0%}")
    return sorted(times)[math.ceil(part*len(times)) - 1]


NO_SCALE = "the display of a hosted machine is not at 150 percent, where the limit is set"


def why_not(hosted, scale):
    """Why the times cannot be taken on this machine, or None. Only GitHub's machines are ever excused.

    scale() gives the percentage of the main display. When it cannot, that is a failure and no excuse."""
    if not hosted:
        return None
    percent = scale()
    if not isinstance(percent, int) or percent <= 0:
        raise ValueError(f"the scale of the display cannot be read: {percent!r}")
    return None if percent == DPI*100//96 else NO_SCALE


def main_scale():
    """The percentage of the main display, in Windows."""
    import ctypes as ct
    user = ct.WinDLL("user32")
    user.SetThreadDpiAwarenessContext.restype = ct.c_void_p
    if not user.SetThreadDpiAwarenessContext(ct.c_void_p(-4)):
        raise ct.WinError()
    return user.GetDpiForSystem()*100//96


def sdk_tools(program, environment=os.environ):
    """The tools of the SDK: the one that runs the tests, otherwise the one that built this program."""
    folder = environment.get("IMPOSSIBLE_SDK_DIR")
    if not folder:
        try:
            lines = Path(program).with_name("CMakeCache.txt").read_text(encoding="utf-8").splitlines()
        except OSError:
            lines = []
        folder = next((line.split("=", 1)[1] for line in lines if line.startswith("IMPOSSIBLE_SDK_DIR:")), "")
    if not (Path(folder) / "tools/private_desktop.py").is_file():
        raise SystemExit(f"measure_input: no SDK beside {program}: build the program first, or set IMPOSSIBLE_SDK_DIR")
    return Path(folder) / "tools"


def after_deal(began, handled, asked, answered, ran):
    """How many milliseconds after the release the deal ended, at the earliest and at the latest.

    began and handled are the times before and after the release, asked and answered those before and after P, in
    seconds, and ran the milliseconds that the clock of the game says between the deal and P. The program reads its
    clock in whole milliseconds, some time between asked and answered, so the end of the deal is known to a few. It ends
    within the release, however long P takes."""
    first, last = (asked - began)*1000 - ran - 1, (answered - began)*1000 - ran + 1
    if last < 0 or first > (handled - began)*1000:
        raise ValueError(f"the deal ended {first:.1f} to {last:.1f} ms after the release, which took {(handled - began)*1000:.1f}")
    return max(first, 0), min(max(last, 0), (handled - began)*1000)


def again(read, renew):
    """What read() gives, asked up to three times: renew() comes after each None."""
    for _ in range(3):
        got = read()
        if got is not None:
            return got
        renew()
    raise SystemExit("measure_input: the window cannot be read")


def picture_at(painted, read, renew, clock=time.perf_counter):
    """What read() gives and when it showed, which is when it was painted. After a read that failed another paint can have come in between, so
    then it is the time after the read that worked."""
    failed = []
    got = again(read, lambda: (failed.append(True), renew()))
    return got, clock() if failed else painted


def press_key(handle, key, held=()):
    """Send a key to a window of another thread, for which these keys are down and no others.

    Without this the window has the keyboard of the person at the machine: a Shift that was down for a moment made a
    Shift+P of its P. The two threads share one keyboard only while they are attached. Windows sets the window's own
    one anew as they part, so the key has to arrive before that."""
    import ctypes as ct
    from ctypes import wintypes as w
    user = ct.WinDLL("user32")
    mine, its = ct.WinDLL("kernel32").GetCurrentThreadId(), user.GetWindowThreadProcessId(handle, None)
    state = (ct.c_ubyte*256)()
    for one in held:
        state[one] = 0x80
    if not user.AttachThreadInput(mine, its, True):
        raise SystemExit("measure_input: the keyboard of the window cannot be shared")
    try:
        if not user.SetKeyboardState(state):
            raise SystemExit("measure_input: the keyboard of the window cannot be set")
        user.SendMessageW(handle, 0x100, ct.c_size_t(key), ct.c_ssize_t(0))
    finally:
        user.AttachThreadInput(mine, its, False)


def inside(program, boards, busy, limit, sounds):
    """On Windows, on the desktop that this process was started on."""
    import ctypes as ct
    from ctypes import wintypes as w
    user, gdi, kernel = ct.WinDLL("user32"), ct.WinDLL("gdi32"), ct.WinDLL("kernel32")
    for function in (user.GetDC, gdi.CreateCompatibleDC, gdi.CreateDIBSection, gdi.SelectObject, user.SetThreadDpiAwarenessContext):
        function.restype = w.HANDLE
    user.SetThreadDpiAwarenessContext(w.HANDLE(-4))
    user.SendMessageW.argtypes = [w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t]
    failures, apps, spec_colours = [], [], colours()
    print(f"{program}: SHA-256 {hashlib.sha256(Path(program).read_bytes()).hexdigest()}", flush=True)

    class Window:
        def __init__(self, app):
            found = []

            @ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
            def visit(handle, pid):
                owner = w.DWORD()
                user.GetWindowThreadProcessId(w.HWND(handle), ct.byref(owner))
                if owner.value == pid and user.IsWindowVisible(w.HWND(handle)):
                    found.append(handle)
                return True

            for _ in range(200):
                user.EnumWindows(visit, app.pid)
                if found or app.poll() is not None:
                    break
                time.sleep(.05)
            if not found:
                raise SystemExit("measure_input: no window")
            self.handle = w.HWND(found[0])
            user.WaitForInputIdle(w.HANDLE(int(app._handle)), 5000)
            now = user.GetDpiForWindow(self.handle)
            if now != DPI:  # the SDK draws at the scale of the display, whatever a message says
                raise SystemExit(f"measure_input: this display is at {now*100//96} percent, and the limit is set at {DPI*100//96}")
            # Windows makes it active some time after it is shown. Nobody types into it before.
            info = (w.DWORD*18)(72)
            for _ in range(1000):
                if user.GetGUIThreadInfo(user.GetWindowThreadProcessId(self.handle, None), info) and info[2] and info[4]:
                    break
                time.sleep(.01)
            if not (info[2] and info[4]):
                raise SystemExit("measure_input: the window did not become active")
            self.paint()
            self.app, self.screen, self.memory = app, user.GetDC(self.handle), gdi.CreateCompatibleDC(None)
            r = w.RECT()
            user.GetClientRect(self.handle, ct.byref(r))
            self.width, self.height = r.right, r.bottom

        def paint(self):
            user.SendMessageW(self.handle, 0xF, 0, 0)

        def send(self, message, wide=0, point=(0, 0)):
            if message == 0x100:
                press_key(self.handle, wide)
            else:
                user.SendMessageW(self.handle, message, wide, (point[0] & 0xFFFF) | (point[1] & 0xFFFF) << 16)

        def pixels(self, centre, side):
            """A square of the client as it is shown. Windows refused one of thousands of these reads while the machine was busy, with a
            window that was there: what could not be read is no result, so it is read again with new handles."""
            return self.picture(0, centre, side)[0]

        def picture(self, painted, centre, side):
            return picture_at(painted, lambda: self.read(centre, side), self.renew)

        def renew(self):
            if self.app.poll() is not None:
                raise SystemExit(f"measure_input: the game ended by itself with {self.app.returncode}")
            user.ReleaseDC(self.handle, w.HANDLE(self.screen))
            gdi.DeleteDC(w.HANDLE(self.memory))
            self.screen, self.memory = user.GetDC(self.handle), gdi.CreateCompatibleDC(None)

        def read(self, centre, side):
            head = (w.DWORD*10)(40, side, side, 1 | 32 << 16)
            bits = ct.c_void_p()
            sheet = gdi.CreateDIBSection(w.HANDLE(self.memory), head, 0, ct.byref(bits), None, 0)
            if not sheet:
                return None
            old = gdi.SelectObject(w.HANDLE(self.memory), w.HANDLE(sheet))
            if not gdi.BitBlt(w.HANDLE(self.memory), 0, 0, side, side, w.HANDLE(self.screen),
                              centre[0]-side//2, centre[1]-side//2, 0xCC0020):
                gdi.SelectObject(w.HANDLE(self.memory), w.HANDLE(old))
                gdi.DeleteObject(w.HANDLE(sheet))
                return None
            gdi.GdiFlush()
            data = ct.string_at(bits, side*side*4)
            data = data[::4] + data[1::4] + data[2::4]
            gdi.SelectObject(w.HANDLE(self.memory), w.HANDLE(old))
            gdi.DeleteObject(w.HANDLE(sheet))
            return data

        def shows(self, act, centre, side, looks, right):
            """Milliseconds from the message to the end of the paint after which the square looks like none of these and right."""
            start = time.perf_counter()
            act()
            done = time.perf_counter()
            while True:
                self.paint()
                seen = time.perf_counter()
                now, seen = self.picture(seen, centre, side)
                if now not in looks and right(now):
                    return (seen - start)*1000, now
                if seen - done > 2:
                    return None, now
                time.sleep(.001)

        def watch(self, act, centre, side):
            """Each new picture of a square with its time, until none has come for as long as a frame of a fade can take."""
            found = []
            start = time.perf_counter()
            act()
            self.began, self.handled = start, time.perf_counter()
            done = last = self.handled
            while time.perf_counter() - last < .06 or time.perf_counter() - done < .15:
                self.paint()
                seen = time.perf_counter()
                now, seen = self.picture(seen, centre, side)
                if not found or now != found[-1][1]:
                    found.append(((seen - start)*1000, now))
                    last = seen
                time.sleep(.001)
            return found

        def settle(self):
            time.sleep(.25)
            self.paint()

    def report(name, times, extra=0):
        missing = sum(t is None for t in times)
        times = [t for t in times if t is not None]
        if missing or len(times) < FIRSTS:
            failures.append(f"{name}: {len(times)} showed and {missing} never did")
            print(f"  {failures[-1]}", flush=True)
        if len(times) < FIRSTS:
            return
        middle, most, worst = percentile(times, .5), percentile(times, .95), max(times)
        print(f"  {name}: {len(times)}, median {middle:.1f} ms, 95th percentile {most:.1f}, worst {worst:.1f}", flush=True)
        if limit and most >= limit + extra:
            failures.append(f"{name}: 95th percentile {most:.1f} ms, the limit is {limit + extra:g}")

    def start(data):
        folder = Path(tempfile.mkdtemp(prefix="minesweeper-input-"))
        (folder / "Minesweeper").mkdir()
        (folder / "Minesweeper" / "game.bin").write_bytes(data)
        app = subprocess.Popen([program], cwd=folder, env=dict(os.environ, LOCALAPPDATA=str(folder), USERPROFILE=str(folder)))
        apps.append(app)
        return folder, app

    def stop(folder, app, window):
        try:
            if window:
                if sounds and app.pid not in (peaks() or {}):  # the last move is less than ten seconds ago
                    failures.append("the mixer of Windows does not know the program, so it played no sound")
                user.PostMessageW(window.handle, 0x10, 0, 0)
                began = time.perf_counter()
                app.wait(60)
                if time.perf_counter() - began > 3:
                    failures.append(f"a close took {time.perf_counter() - began:.1f} s")
                if (folder / "Minesweeper" / "game.bin").read_bytes()[16] != sounds:
                    failures.append(f"the game did not keep Sounds as {bool(sounds)}")
        finally:
            if app.poll() is None:
                app.kill()
                app.wait(10)
            shutil.rmtree(folder, ignore_errors=True)

    def clock_of(folder):
        """The milliseconds that a paused game says it was played, from the moment that its board was dealt."""
        data = (folder / "Minesweeper" / "game.bin").read_bytes()
        if data[12] != PLAYING:
            failures.append(f"the first opening left the game in state {data[12]}, whose clock does not run")
        return int.from_bytes(data[18:26], "little")

    def one(board, shape, every):
        name = f"{board}, {'hexagons' if shape else 'squares'}"
        inner, outer = capture_sizes(36, DPI)
        right = looks_of(spec_colours, 36)
        times = {key: [] for key in ("hover", "press", "flag", "opening", "key")}
        waiting = {}  # what has to be seen in the end where a move was timed

        def prove(window):
            """What was asked for stands there now, so the first picture on the way to it can be told."""
            if waiting:
                window.settle()
            for point, (times, side, looks, pictures, asked) in waiting.items():
                window.send(0x200, 0, point)
                window.paint()
                final = window.pixels(point, side)
                there = right[asked](window.pixels(point, outer))
                times.append(next((t for t, frame in pictures if there and arrives(frame, looks, final)), None))
            waiting.clear()

        def covered(window, away, point, side):
            """A covered square at rest and below the pointer."""
            looks = []
            for place in (away, point):
                window.send(0x200, 0, place)
                window.paint()
                looks.append(window.pixels(point, side))
            return looks
        mines, alone = spread(shape, *LEVELS[board][1:])
        for _ in range(12):
            if len(times["opening"]) >= SAMPLES:
                break
            folder, app = start(saved(board, shape, mines, sounds))
            window = None
            try:
                window = Window(app)
                window.send(0x100, 13)  # Resume has the focus
                window.send(0x101, 13)
                window.settle()
                side = tile_side(window, board, shape)
                inner, outer = capture_sizes(side, DPI)
                right = looks_of(spec_colours, side)
                at = places(window, board, shape, side)
                squares = [i for i in alone if i in at]
                away = (round(60*DPI/96), window.height - 8)
                if not times["hover"]:
                    print(f"{name}: client {window.width} by {window.height} pixels", flush=True)
                    # Windows takes a pointer that it was only told of away again at once, but not while a button
                    # is down. The middle one means nothing to the game.
                    window.send(0x207, 16, away)
                    for n in range(SAMPLES):
                        point = at[squares[n*7 % len(squares)]]
                        window.send(0x200, 16, away)
                        window.settle() if n < 2 else window.paint()
                        rest = window.pixels(point, outer)
                        t, _ = window.shows(lambda: window.send(0x200, 16, point), point, outer, (rest,), right["hover"])
                        times["hover"].append(t)
                    window.send(0x208, 0, away)
                    for square, flagged in placements(squares, SAMPLES):
                        point = at[square]
                        if flagged:  # taken off untimed, so that each time is of a flag that is placed
                            if point in waiting:
                                prove(window)
                            window.send(0x204, 2, point)
                            window.send(0x205, 0, point)
                        looks = covered(window, away, point, inner)
                        t, _ = window.shows(lambda: window.send(0x204, 2, point), point, outer, (), right["press"])
                        times["press"].append(t)
                        down = window.pixels(point, inner)
                        pictures = window.watch(lambda: window.send(0x205, 0, point), point, inner)
                        waiting[point] = times["flag"], inner, looks + [down], pictures, "flag"
                    prove(window)
                    data = (folder / "Minesweeper" / "game.bin").read_bytes()
                    placed = {i for i in range(LEVELS[board][1]*LEVELS[board][2]) if data[250+i] >> 2 == 1}
                    if placed != {square for square, _ in placements(squares, SAMPLES)}:
                        failures.append(f"{name}, flag: the saved game does not have the flags that were timed")
                    # Go on to none.
                    for i in range(LEVELS[board][1]*LEVELS[board][2]):
                        for _ in range({0: 0, 1: 1, 2: 0}[data[250+i] >> 2]):
                            window.send(0x204, 2, at[i])
                            window.send(0x205, 0, at[i])
                    window.send(0x200, 0, away)
                    window.settle()
                    # The focus goes along the first row that is seen, five squares there and five back.
                    row = [i for i in at if i//LEVELS[board][1] == 0][:7]
                    window.send(0x201, 1, at[row[0]])
                    window.send(0x202, 0, at[row[0]])
                    column = 0
                    for n in range(-1, SAMPLES):
                        step = 1 if n < 0 or n//5 % 2 == 0 else -1
                        column += step
                        point = at[row[column]]
                        rest = window.pixels(point, outer)
                        t, _ = window.shows(lambda: window.send(0x100, 38 + step), point, outer, (rest,), right["key"])
                        window.send(0x101, 38 + step)
                        if n >= 0:
                            times["key"].append(t)
                for i in squares[:-3]:
                    if len(times["opening"]) + len(waiting) >= SAMPLES:
                        break
                    point = at[i]
                    looks = covered(window, away, point, inner)
                    window.send(0x201, 1, point)
                    window.paint()
                    looks.append(window.pixels(point, inner))
                    pictures = window.watch(lambda: window.send(0x202, 0, point), point, inner)
                    waiting[point] = times["opening"], inner, looks, pictures, "opening"
                prove(window)
            finally:
                stop(folder, app, window)
        for key, values in times.items():
            if len(values) < SAMPLES:
                failures.append(f"{name}, {key}: only {len(values)} timed")
            every.setdefault(key, []).extend(values)
            report(f"{name}, {key}", every[key])
        firsts = {key: [] for key in ("first press", "deal", "first opening after its deal")}
        for n in range(FIRSTS):
            folder, app = start(saved(board, shape, sounds=sounds))
            window = None
            try:
                window = Window(app)
                side = tile_side(window, board, shape)
                inner, outer = capture_sizes(side, DPI)
                right = looks_of(spec_colours, side)
                at = places(window, board, shape, side)
                point = at[list(at)[len(at)//2 + n]]
                # An empty square that is open looks as it did pressed, so its neighbours count.
                wide, away = 160, (round(60*DPI/96), window.height - 8)
                looks = covered(window, away, point, wide)
                t, _ = window.shows(lambda: window.send(0x201, 1, point), point, outer, (), right["press"])
                firsts["first press"].append(t)
                window.settle()
                looks.append(window.pixels(point, wide))
                pictures = window.watch(lambda: window.send(0x202, 0, point), point, wide)
                began, handled, shown = window.began, window.handled, []
                time.sleep(.5)
                waiting[point] = shown, wide, looks, pictures, "opening"
                prove(window)
                asked = time.perf_counter()
                window.send(0x100, 0x50)  # P
                answered = time.perf_counter()
                window.send(0x101, 0x50)
                ran = clock_of(folder)
                # Each of the two times is as long as it can have been.
                first, last = after_deal(began, handled, asked, answered, ran)
                firsts["deal"].append(last)
                firsts["first opening after its deal"].append(None if shown[0] is None else shown[0] - first)
            finally:
                stop(folder, app, window)
        for key, values in firsts.items():
            every.setdefault(key, []).extend(values)
            report(f"{name}, {key}", every[key], DEAL.get(board, 100) - limit if key == "deal" else 0)

    def spent():
        """The seconds of processor time so far: of all cores, and of all programs but the game and this one."""
        def read(function, *first):
            times = [ct.c_ulonglong() for _ in range(4 if first else 3)]
            if not function(*first, *map(ct.byref, times)):
                raise ct.WinError()
            return [t.value/1e7 for t in times]
        idle, kernel, others = read(ct.windll.kernel32.GetSystemTimes)
        own = sum(sum(read(ct.windll.kernel32.GetProcessTimes, w.HANDLE(int(app._handle)))[2:]) for app in list(apps))
        return kernel + others, kernel + others - idle - own - time.process_time()  # the kernel's time holds the idle time

    def cores_busy(before, after):
        whole, used = (b - a for a, b in zip(before, after))
        return used/whole*os.cpu_count()

    def keep_busy():
        try:
            before = spent()
            while not over.wait(1):
                after = spent()
                load.second(cores_busy(before, after))
                before = after
        except Exception as problem:  # a thread that ends says nothing by itself
            failures.append(f"the load could not be read: {problem!r}")

    spin = "import sys,threading,time\nthreading.Thread(target=lambda:(sys.stdin.read(),__import__('os')._exit(0)),daemon=True).start()\n" \
           "end=time.time()+3500\nwhile time.time()<end: pass"
    flags = getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0) | getattr(subprocess, "CREATE_NO_WINDOW", 0)
    load = Load(busy, lambda: subprocess.Popen([sys.executable, "-c", spin], stdin=subprocess.PIPE, creationflags=flags))
    over, keeper = threading.Event(), threading.Thread(target=keep_busy)
    try:
        if busy:
            load.second(0, counted=False)
            for _ in range(15):  # nothing is timed before the load is there
                before = spent()
                time.sleep(1)
                seen = cores_busy(before, spent())
                if seen >= busy and len(load.running) >= busy:
                    break
                load.second(seen, counted=False)
            print(f"before the times: {seen:.1f} of {os.cpu_count()} cores busy, {len(load.running)} loads of its own", flush=True)
            keeper.start()
        for board in boards:
            for shape in (0, 1):
                every = {}
                run_series(lambda: one(board, shape, every), failures)
    finally:
        over.set()
        if keeper.ident:
            keeper.join()
        load.stop()
    if busy:
        said, wrong = load.told()
        print(said)
        if wrong:
            failures.append(wrong)
    for failure in failures:
        print("FAIL:", failure)
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=Path(os.environ.get("IMPOSSIBLE_BUILD") or ROOT / "build" / ("windows" if os.name == "nt" else "linux")) / "Minesweeper.exe")
    parser.add_argument("--boards", default=",".join(LEVELS))
    parser.add_argument("--busy", type=int, default=0, help="so many cores have other work: what the machine does already counts")
    parser.add_argument("--limit", type=float, default=50, help="milliseconds, 0 for none")
    parser.add_argument("--sounds", action="store_true", help="with the sounds of the game on")
    parser.add_argument("--commit", help="time the program of the green Build of this commit, and no other")
    parser.add_argument("--read", action="store_true", help="a person has read what the commit changes of the rules of the Build")
    parser.add_argument("--inside", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    boards = args.boards.split(",")
    if not set(boards) <= set(LEVELS):
        parser.error(f"--boards takes {', '.join(LEVELS)}")
    if args.inside:
        return inside(str(args.program), boards, args.busy, args.limit, int(args.sounds))
    if not args.commit:
        return started(args, dict(os.environ))
    import ci_tests
    # A folder of its own: another run that times another commit at the same time leaves this one's program alone.
    (ROOT / "build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="timed-") as folder:
        try:
            ci_tests.newest()
            print("the program of", ci_tests.handed(args.commit, Path(folder) / "build", args.read), flush=True)
            sdk = ci_tests.sdk_module("bootstrap").tools_root() / f"sdk-{ci_tests.pinned()}"
        except (ci_tests.Refused, ci_tests.NotKnown) as refused:
            raise SystemExit(f"measure_input: {refused}") from None
        args.program = Path(folder) / "build/Minesweeper.exe"
        return started(args, {**os.environ, "IMPOSSIBLE_SDK_DIR": str(sdk)})


def started(args, environment):
    """Run the measurement in Windows, on a desktop of its own."""
    sys.path.insert(0, str(sdk_tools(args.program, environment)))
    sys.dont_write_bytecode = True
    import private_desktop

    def windows(path):
        path = Path(path).resolve()
        return str(path) if os.name == "nt" else subprocess.check_output(["wslpath", "-w", path], text=True).strip()
    if os.name == "nt":
        python = [sys.executable]
    else:
        found = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
        python = [found] if found else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
    done = private_desktop.run([*python, "-B", windows(__file__), "--inside", "--program", windows(args.program), "--boards", args.boards,
                                "--busy", str(args.busy), "--limit", str(args.limit), *["--sounds"]*args.sounds], timeout=3500, capture_output=True, text=True)
    print(done.stdout, end="")
    print(done.stderr[-3000:], end="", file=sys.stderr)
    return done.returncode


if __name__ == "__main__":
    sys.exit(main())
