"""Time the real window from an input to the end of the paint that shows it.

    python3 tools/measure_input.py [--program Minesweeper.exe] [--boards easy,custom] [--busy 4] [--limit 50]

At 150 percent, on a private desktop and in a profile of its own. What an input
shows is read from the pixels of the very square, so an input that never shows
is a failure. It exits 1 and names each input whose 95th percentile is over the
limit. Other work on the computer can only add time, so a board that is over the
limit is timed again, three times at most, and has to be over it each time to
fail. An input that never shows fails at once. The first opening of a fresh board deals it as well, so it has the time
that a deal may take on top.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

LEVELS = {"easy": (0, 10, 10, 14), "medium": (1, 15, 13, 34), "hard": (2, 24, 16, 81), "custom": (3, 40, 24, 180)}
SAMPLES = 100
TRIES = 3
DPI = 144
READY, PLAYING = 0, 1
DEAL = {"custom": 2000}  # of a level it is 100 (D01 T01 §4)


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


def saved(board, shape, mines=None):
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
        (state, 0, 0, 1, 0, 1))
    # The mines of a fresh one are dealt with its first move.
    body = bytes(head) + (bytes(cells) if state else bytes(2 + 2*width*height))
    return body + zlib.crc32(body).to_bytes(4, "little")


def percentile(values, part):
    values = sorted(values)
    return values[min(len(values) - 1, int(len(values)*part))]


def inside(program, boards, busy, limit):
    """On Windows, on the desktop that this process was started on."""
    import ctypes as ct
    from ctypes import wintypes as w
    user, gdi = ct.WinDLL("user32"), ct.WinDLL("gdi32")
    for function in (user.GetDC, gdi.CreateCompatibleDC, gdi.CreateDIBSection, gdi.SelectObject, user.SetThreadDpiAwarenessContext):
        function.restype = w.HANDLE
    user.SetThreadDpiAwarenessContext(w.HANDLE(-4))
    user.SendMessageW.argtypes = [w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t]
    failures = []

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
            if now != DPI:
                r = w.RECT()
                user.GetWindowRect(self.handle, ct.byref(r))
                to = w.RECT(r.left, r.top, r.left + (r.right-r.left)*DPI//now, r.top + (r.bottom-r.top)*DPI//now)
                user.SendMessageW(self.handle, 0x2E0, DPI | DPI << 16, ct.addressof(to))
            # Windows makes it active some time after it is shown. Nobody types into it before.
            info = (w.DWORD*18)(72)
            for _ in range(1000):
                if user.GetGUIThreadInfo(user.GetWindowThreadProcessId(self.handle, None), info) and info[2] and info[4]:
                    break
                time.sleep(.01)
            if not (info[2] and info[4]):
                raise SystemExit("measure_input: the window did not become active")
            self.paint()
            self.screen, self.memory = user.GetDC(self.handle), gdi.CreateCompatibleDC(None)
            r = w.RECT()
            user.GetClientRect(self.handle, ct.byref(r))
            self.width, self.height = r.right, r.bottom

        def paint(self):
            user.SendMessageW(self.handle, 0xF, 0, 0)

        def send(self, message, wide=0, point=(0, 0)):
            user.SendMessageW(self.handle, message, wide, (point[0] & 0xFFFF) | (point[1] & 0xFFFF) << 16)

        def pixels(self, centre, side):
            """A square of the client as it is shown."""
            head = (w.DWORD*10)(40, side, side, 1 | 32 << 16)
            bits = ct.c_void_p()
            sheet = gdi.CreateDIBSection(w.HANDLE(self.memory), head, 0, ct.byref(bits), None, 0)
            old = gdi.SelectObject(w.HANDLE(self.memory), w.HANDLE(sheet))
            if not gdi.BitBlt(w.HANDLE(self.memory), 0, 0, side, side, w.HANDLE(self.screen),
                              centre[0]-side//2, centre[1]-side//2, 0xCC0020):
                raise ct.WinError()
            gdi.GdiFlush()
            data = ct.string_at(bits, side*side*4)
            gdi.SelectObject(w.HANDLE(self.memory), w.HANDLE(old))
            gdi.DeleteObject(w.HANDLE(sheet))
            return data

        def shows(self, act, centre, side, unlike):
            """Milliseconds from the message to the end of the paint after which the square looks like none of these."""
            start = time.perf_counter()
            act()
            while True:
                self.paint()
                seen = time.perf_counter()
                now = self.pixels(centre, side)
                if now not in unlike:
                    return (seen - start)*1000, now
                if seen - start > .5:
                    return None, now
                time.sleep(.001)

        def settle(self):
            time.sleep(.25)
            self.paint()

    def report(name, times, extra=0):
        missing = sum(t is None for t in times)
        times = [t for t in times if t is not None]
        if missing or not times:
            failures.append(f"{name}: {missing} never showed")
            print(f"  {name}: {missing} never showed", flush=True)
        if not times:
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
        return folder, app

    def stop(folder, app, window):
        try:
            if window:
                user.PostMessageW(window.handle, 0x10, 0, 0)
                began = time.perf_counter()
                app.wait(60)
                if time.perf_counter() - began > 3:
                    failures.append(f"a close took {time.perf_counter() - began:.1f} s")
        finally:
            if app.poll() is None:
                app.kill()
                app.wait(10)
            shutil.rmtree(folder, ignore_errors=True)

    def places(window, board, shape):
        """The centre of each square that is on the screen, in client pixels."""
        _, width, height, _ = LEVELS[board]
        found = {}
        for i in range(width*height):
            x, y = i % width, i//width
            if shape:
                left = (window.width*96/DPI - (width*38 + 35))/2 + 8
                centre = left + 38*x + 19*(y % 2) + 18, 134 + 8 + 33.176*y + 20.8
            else:
                left = (window.width*96/DPI - (39*width + 9))/2 + 6
                centre = left + 39*x + 18, 134 + 6 + 39*y + 18
            at = tuple(round(c*DPI/96) for c in centre)
            if 40 < at[0] < window.width - 40 and at[1] < window.height - 40:
                found[i] = at
        return found

    def one(board, shape):
        name = f"{board}, {'hexagons' if shape else 'squares'}"
        inner, outer = 33, 63  # inside a square, and with its focus ring
        times = {key: [] for key in ("hover", "press", "flag", "opening", "key")}
        mines, alone = spread(shape, *LEVELS[board][1:])
        for _ in range(12):
            if len(times["opening"]) >= SAMPLES:
                break
            folder, app = start(saved(board, shape, mines))
            window = None
            try:
                window = Window(app)
                window.send(0x100, 13)  # Resume has the focus
                window.send(0x101, 13)
                window.settle()
                at = places(window, board, shape)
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
                        rest = window.pixels(point, inner)
                        t, _ = window.shows(lambda: window.send(0x200, 16, point), point, inner, (rest,))
                        times["hover"].append(t)
                    window.send(0x208, 0, away)
                    for n in range(SAMPLES):
                        point = at[squares[n*7 % len(squares)]]
                        window.send(0x200, 0, point)
                        window.paint()
                        over = window.pixels(point, inner)
                        t, down = window.shows(lambda: window.send(0x204, 2, point), point, inner, (over,))
                        times["press"].append(t)
                        t, _ = window.shows(lambda: window.send(0x205, 0, point), point, inner, (over, down))
                        times["flag"].append(t)
                    # What the first pass marked stands on some squares: go on to none.
                    data = (folder / "Minesweeper" / "game.bin").read_bytes()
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
                        t, _ = window.shows(lambda: window.send(0x100, 38 + step), point, outer, (rest,))
                        window.send(0x101, 38 + step)
                        if n >= 0:
                            times["key"].append(t)
                for i in squares[:-3]:
                    if len(times["opening"]) >= SAMPLES:
                        break
                    point = at[i]
                    window.send(0x200, 0, point)
                    window.paint()
                    over = window.pixels(point, inner)
                    window.send(0x201, 1, point)
                    window.paint()
                    down = window.pixels(point, inner)
                    t, _ = window.shows(lambda: window.send(0x202, 0, point), point, inner, (over, down))
                    times["opening"].append(t)
            finally:
                stop(folder, app, window)
        for key, values in times.items():
            if len(values) < SAMPLES:
                failures.append(f"{name}, {key}: only {len(values)} timed")
            report(f"{name}, {key}", values)
        firsts = []
        for n in range(5):
            folder, app = start(saved(board, shape))
            window = None
            try:
                window = Window(app)
                at = places(window, board, shape)
                point = at[list(at)[len(at)//2 + n]]
                window.send(0x200, 0, point)
                window.send(0x201, 1, point)
                window.settle()
                # An empty square that is open looks as it did pressed, so its neighbours count.
                near = 160
                down = window.pixels(point, near)
                firsts.append(window.shows(lambda: window.send(0x202, 0, point), point, near, (down,))[0])
            finally:
                stop(folder, app, window)
        report(f"{name}, first opening with its deal", firsts, DEAL.get(board, 100))

    load = "import sys,threading,time\nthreading.Thread(target=lambda:(sys.stdin.read(),__import__('os')._exit(0)),daemon=True).start()\n" \
           "end=time.time()+3500\nwhile time.time()<end: pass"
    others = [subprocess.Popen([sys.executable, "-c", load], stdin=subprocess.PIPE) for _ in range(busy)]
    try:
        for board in boards:
            for shape in (0, 1):
                for again in range(TRIES):
                    before = len(failures)
                    one(board, shape)
                    slow = [f for f in failures[before:] if "the limit is" in f]
                    if not slow or len(slow) < len(failures) - before or again + 1 == TRIES:
                        break
                    print("  over the limit, once more:", "; ".join(slow), flush=True)
                    del failures[before:]
    finally:
        for other in others:
            other.kill()
            other.wait(10)
    for failure in failures:
        print("FAIL:", failure)
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=Path(os.environ.get("IMPOSSIBLE_BUILD", "build")) / "Minesweeper.exe")
    parser.add_argument("--boards", default=",".join(LEVELS))
    parser.add_argument("--busy", type=int, default=0, help="so many cores have other work")
    parser.add_argument("--limit", type=float, default=50, help="milliseconds, 0 for none")
    parser.add_argument("--inside", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    boards = args.boards.split(",")
    if not set(boards) <= set(LEVELS):
        parser.error(f"--boards takes {', '.join(LEVELS)}")
    if args.inside:
        return inside(str(args.program), boards, args.busy, args.limit)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.path.insert(0, str(Path(os.environ["IMPOSSIBLE_SDK_DIR"]) / "tools"))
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
                                "--busy", str(args.busy), "--limit", str(args.limit)], timeout=3500, capture_output=True, text=True)
    print(done.stdout, end="")
    print(done.stderr[-3000:], end="", file=sys.stderr)
    return done.returncode


if __name__ == "__main__":
    sys.exit(main())
