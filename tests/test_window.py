import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from measure_input import sdk_tools


def windows_runner():
    tools = sdk_tools(Path(os.environ["IMPOSSIBLE_BUILD"]) / "Minesweeper.exe")
    previous = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(tools))
    try:
        import private_desktop
        return private_desktop
    finally:
        sys.path.pop(0)
        sys.dont_write_bytecode = previous


def read_saved(path):
    """What the game kept. While the program puts a new file in its place, Windows refuses to open it for a moment."""
    end = time.monotonic() + 2
    while True:
        try:
            return path.read_bytes()
        except PermissionError:
            if time.monotonic() > end:
                raise
            time.sleep(.005)


def board_size_dip(shape, columns, rows, side):
    if shape:
        pitch = side + 2
        return columns*pitch + pitch//2 + 16, 16 + 2*rows + side*(866*rows + 300)/1000
    step = side + 3
    return step*columns - 3 + 12, step*rows - 3 + 12


def expected_tile_size(shape, columns, rows, room_w, room_h, maximized):
    floor_s = 24 if columns >= 16 else 28
    ceil_s = 52 if maximized else 36
    for side in range(ceil_s, floor_s - 1, -1):
        bw, bh = board_size_dip(shape, columns, rows, side)
        if bw <= room_w and bh <= room_h:
            return side
    return floor_s


def board_corner_coords(width, height, cols, rows, side):
    """Mirror src/zoom.c zoom_layout two-pass scrollbar gutter coupling for corner hit coordinates."""
    bw, bh = board_size_dip(0, cols, rows, side)
    room_w, room_h = width - 28, height - 174
    wrap_w, wrap_h = min(room_w, bw), min(room_h, bh)
    over_x, over_y = bw > wrap_w, bh > wrap_h
    for _ in range(2):
        if over_y:
            wrap_w = min(room_w, bw + 14)
        if over_x:
            wrap_h = min(room_h, bh + 14)
        over_x = bw > wrap_w - (14 if over_y else 0)
        over_y = bh > wrap_h - (14 if over_x else 0)
    pad_r = 14 if over_y else 0
    pad_b = 14 if over_x else 0
    fx = (width - wrap_w)/2 + 6 + side/2
    fy = 134 + 6 + side/2
    lx = (width + wrap_w)/2 - pad_r - 6 - side/2
    ly = 134 + wrap_h - pad_b - 6 - side/2
    return bw, bh, over_x, over_y, fx, fy, lx, ly


class Kept(unittest.TestCase):
    def test_a_file_that_is_being_replaced_is_read_again(self):
        path = mock.Mock(read_bytes=mock.Mock(side_effect=[PermissionError(13, "Permission denied")]*3 + [b"MSWP"]))
        self.assertEqual(read_saved(path), b"MSWP")

    def test_one_that_stays_locked_is_an_error(self):
        path = mock.Mock(read_bytes=mock.Mock(side_effect=PermissionError(13, "Permission denied")))
        with mock.patch.object(time, "monotonic", side_effect=[0, 1, 3]), self.assertRaises(PermissionError):
            read_saved(path)
        self.assertEqual(path.read_bytes.call_count, 2)

    def test_coupled_scrollbar_corner_coords(self):
        # 1280x720 Custom 40x24: vertical bar consumes 14 DIP inside room_w == bw, coupling horizontal bar.
        _, _, over_x, over_y, _, _, lx, ly = board_corner_coords(1117, 672, 40, 24, 24)
        self.assertTrue(over_x)
        self.assertTrue(over_y)
        self.assertEqual(lx, (1117 + 1089)/2 - 14 - 6 - 12)
        self.assertEqual(ly, 134 + (672 - 174) - 14 - 6 - 12)
        # Unclamped Easy has no scrollbars.
        _, _, over_x, over_y, _, _, _, _ = board_corner_coords(427, 573, 10, 10, 36)
        self.assertFalse(over_x)
        self.assertFalse(over_y)
        # Vertical-only overflow when room_w leaves space for the 14-DIP right gutter.
        _, _, over_x, over_y, _, _, _, ly = board_corner_coords(1264, 672, 40, 24, 24)
        self.assertFalse(over_x)
        self.assertTrue(over_y)
        self.assertEqual(ly, 134 + (672 - 174) - 6 - 12)


class Window(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "preview requires Node")
    def test_preview_surplus(self):
        page = (ROOT / "design/minesweeper.html").read_text(encoding="utf8")
        pad = re.search(r"const pad=.*", page)[0]
        expression = re.search(r"#left'\).textContent=([^;]+)", page)[1]
        script = pad + "\nfor(const left of [14,0,-1,-100,-955]) console.log(" + expression + ")"
        self.assertEqual(subprocess.check_output(["node", "-e", script]).decode().splitlines(),
                         ["014", "000", "−01", "−100", "−955"])

    @unittest.skipUnless(shutil.which("node"), "preview requires Node")
    def test_preview_results(self):
        page = (ROOT / "design/minesweeper.html").read_text(encoding="utf8")
        source = "\n".join(re.search(pattern, page)[0] for pattern in
                           (r"const LV=.*", r"function finish.*", r"const clockText=.*"))
        script = source + """
        let took, st, start=null, msg
        function win(level, hex, time, practice=false) {
            Object.assign(G,{level,hex,practice})
            took=time
            finish('Cleared')
            console.log(msg)
        }
        win('Custom',false,42)
        win('Easy',true,42)
        win('Easy',false,42)
        win('Easy',true,32,true)
        win('Easy',true,42)
        """
        self.assertEqual(subprocess.check_output(["node", "-e", script], text=True).splitlines(), [
            "<b>Cleared in 00:42.</b>",
            "<b>Cleared in 00:42.</b> That is your best Easy time.",
            "<b>Cleared in 00:42.</b> Your best Easy time is 00:38.",
            "<b>Cleared in 00:32.</b> Practice games are not counted.",
            "<b>Cleared in 00:42.</b> Your best Easy time is 00:42."])

    def native(self, name, timeout, *parts):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / name
        windows_runner().run([exe, *parts], check=True, timeout=timeout)

    def test_shell(self):
        self.native("window-tests.exe", 60)

    def test_session(self):
        self.native("session-tests.exe", 60)

    def test_menus(self):
        self.native("menu-tests.exe", 300)

    def test_hints(self):
        self.native("hint-tests.exe", 300)

    def test_reading(self):
        self.native("reading-tests.exe", 600)

    def test_settings(self):
        self.native("settings-tests.exe", 600)

    def test_custom(self):
        self.native("custom-tests.exe", 600)

    def test_zoom(self):
        self.native("zoom-tests.exe", 600)

    def test_motion(self):
        self.native("motion-tests.exe", 900)

    def test_damage(self):
        self.native("damage-tests.exe", 900, "others")

    def test_damage_by_chance(self):
        self.native("damage-tests.exe", 900, "apart")

    def test_input_is_seen_at_once(self):
        """95 of 100 inputs show within 50 ms at 150 percent, on every board, with sounds and beside four busy cores."""
        sys.path.insert(0, str(ROOT / "tools"))
        self.addCleanup(sys.path.remove, str(ROOT / "tools"))
        import measure_input
        if reason := measure_input.why_not(os.environ.get("GITHUB_ACTIONS") == "true", measure_input.main_scale):
            self.skipTest(reason)
        subprocess.run([sys.executable, ROOT / "tools/measure_input.py", "--busy", "4", "--sounds", "--program",
                        Path(os.environ["IMPOSSIBLE_BUILD"]) / "Minesweeper.exe"], check=True, timeout=3600)

    def test_play(self):
        self.native("play-tests.exe", 120)

    def test_hex_board(self):
        self.native("hex-view-tests.exe", 120)

    def test_square_board(self):
        self.native("board-view-tests.exe", 900)

    def test_square_frames(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "Minesweeper-capture.exe"
        for args in (["Ready", "Playing", "Medium", "Hexagon tiles"],
                     ["Lost", "Cleared", "Paused"],
                     ["Difficulty menu", "More menu", "Practice hint"],
                     ["Statistics", "How to play", "Settings", "Custom board"]):
            subprocess.run([sys.executable, ROOT / "tools/check_native.py", "--program", exe, *args], check=True)

    def test_launch_and_capture(self):
        self.observe()

    def test_chosen_sizes(self):
        self.observe("--choices")

    @staticmethod
    def _set_display_resolution(width, height):
        """Set the Windows display resolution (hosted CI only) and verify it directly from Windows."""
        import ctypes as ct
        from ctypes import wintypes as w

        user = ct.WinDLL("user32")
        user.SetThreadDpiAwarenessContext.restype = w.HANDLE
        if not user.SetThreadDpiAwarenessContext(w.HANDLE(-4)):
            raise AssertionError("SetThreadDpiAwarenessContext failed")
        shell = shutil.which("pwsh") or shutil.which("powershell") or "powershell"
        # Set-DisplayResolution emits UTF-16: keep stdout/stderr as bytes and read size from Windows.
        done = subprocess.run(
            [shell, "-NoProfile", "-Command", f"Set-DisplayResolution -Width {int(width)} -Height {int(height)} -Force"],
            capture_output=True, timeout=60)
        if done.returncode != 0:
            detail = done.stderr.decode("utf-16-le", errors="replace").strip() or done.stderr.decode("utf-8", errors="replace").strip()
            raise AssertionError(f"Set-DisplayResolution {width}x{height} failed ({done.returncode}): {detail}")
        deadline = time.monotonic() + 5.0
        while True:
            got = (user.GetSystemMetrics(0), user.GetSystemMetrics(1))
            if got == (int(width), int(height)):
                return got
            if time.monotonic() >= deadline:
                raise AssertionError(f"expected display resolution {width}x{height}, got {got[0]}x{got[1]}")
            time.sleep(0.1)

    def test_display_corners(self):
        """Open first and last squares of Custom 40x24 and Hard 24x16 with zero post-selection resize."""
        if os.name == "nt" and os.environ.get("GITHUB_ACTIONS") == "true":
            import ctypes as ct
            from ctypes import wintypes as w

            user = ct.WinDLL("user32")
            user.SetThreadDpiAwarenessContext.restype = w.HANDLE
            self.assertTrue(user.SetThreadDpiAwarenessContext(w.HANDLE(-4)))
            orig_w, orig_h = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
            self._set_display_resolution(1280, 720)
            try:
                self.observe("--display-corners", "--expect-size", "1280x720")
            finally:
                self._set_display_resolution(orig_w, orig_h)
        else:
            self.observe("--display-corners")

    def display_corners(self, build, folder, expect_size=None):
        self.choices(build, folder, mode="display-corners", expect_size=expect_size)

    def observe(self, *options):
        build = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve()
        if os.name == "nt":
            command = [sys.executable, "-B", __file__, str(build)]
        else:
            def windows(path):
                return subprocess.check_output(["wslpath", "-w", path], text=True).strip()
            python = os.environ.get("WINDOWS_PYTHON") or shutil.which("python.exe")
            launcher = [python] if python else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
            command = [*launcher, "-B", windows(Path(__file__).resolve()), windows(build)]
        # Run the observer and the game together so EnumWindows sees the game.
        runner = windows_runner()
        tools = Path(runner.__file__).parent
        command.append(str(tools) if os.name == "nt" else windows(tools))
        # On the desktop that is shown, GitHub's too, Windows tells a window of the real pointer, which ends a press.
        runner.run([*command, "--expect-private", *options], timeout=180, check=True, force_private=True)

    def choices(self, build, folder, mode="choices", expect_size=None):
        """Choose boards in the built program and measure its window."""
        import ctypes as ct
        from ctypes import wintypes as w
        from contextlib import contextmanager
        import time

        user = ct.WinDLL("user32")
        user.SetThreadDpiAwarenessContext.restype = w.HANDLE
        self.assertTrue(user.SetThreadDpiAwarenessContext(w.HANDLE(-4)))
        env = dict(os.environ, LOCALAPPDATA=str(folder), USERPROFILE=str(folder))
        target = Path(folder) / "Minesweeper" / "game.bin"
        levels = {0: (10, 10, 14), 1: (15, 13, 34), 2: (24, 16, 81)}

        def wanted(level, shape):
            """The design's measures: tiles of 36 with gaps of 3 or hexagons 38 wide, and what stands around them."""
            columns, rows, _ = levels[level]
            if shape:
                board = columns*38 + 19 + 16, 16 + 2*rows + 36*(866*rows + 300)/1000
            else:
                board = 39*columns - 3 + 12, 39*rows - 3 + 12
            return max(360, board[0] + 28), 134 + int(board[1] + .5) + 40

        class Copy:
            def __init__(self, app):
                found = []

                @ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
                def visit(handle, pid):
                    owner = w.DWORD()
                    user.GetWindowThreadProcessId(w.HWND(handle), ct.byref(owner))
                    if owner.value == pid and user.IsWindowVisible(w.HWND(handle)):
                        found.append(handle)
                    return True

                for _ in range(100):
                    user.EnumWindows(visit, app.pid)
                    if found or app.poll() is not None:
                        break
                    time.sleep(.05)
                assert found, "no window"
                user.WaitForInputIdle(w.HANDLE(app._handle), 5000)
                self.app, self.window = app, w.HWND(found[0])
                self.paint()
                # Windows makes it active some time after its first paint. Nobody types into it before.
                info = (w.DWORD*18)(72)
                for _ in range(1000):
                    if user.GetGUIThreadInfo(user.GetWindowThreadProcessId(self.window, None), info) and info[2] and info[4]:
                        break
                    time.sleep(.01)
                assert info[2] and info[4], "the window did not become active"

            def paint(self):
                for _ in range(2):
                    user.InvalidateRect(self.window, None, False)
                    user.SendMessageTimeoutW(self.window, 0x000F, 0, 0, 2, 5000, None)

            def key(self, code, system=False):
                for message, bits in ((0x104 if system else 0x100, 1), (0x105 if system else 0x101, 0xC0000001)):
                    user.SendMessageW(self.window, message, code, ct.c_ssize_t(bits))

            def command(self, code):
                user.SendMessageW(self.window, 0x112, code, 0)
                self.paint()
                time.sleep(.1)
                self.paint()

            def choose(self, entry, tap=18, more=False):
                self.key(tap, system=True)
                if more:
                    self.key(39)
                self.key(13)
                self.key(36)
                for _ in range(entry):
                    self.key(40)
                self.key(13)
                self.paint()

            def size(self):
                rect = w.RECT()
                user.GetClientRect(self.window, ct.byref(rect))
                dpi = user.GetDpiForWindow(self.window)
                return rect.right*96/dpi, rect.bottom*96/dpi

            def zoomed(self):
                return bool(user.IsZoomed(self.window))

            def click(self, x, y):
                dpi = user.GetDpiForWindow(self.window)
                point = round(x*dpi/96) | (round(y*dpi/96) << 16)
                user.SendMessageW(self.window, 0x201, 1, point)
                user.SendMessageW(self.window, 0x202, 0, point)

        @contextmanager
        def launch(crash=False):
            with subprocess.Popen([build / "Minesweeper.exe"], cwd=folder, env=env) as app:
                try:
                    copy = Copy(app)
                    yield copy
                    if not crash:
                        self.assertTrue(user.PostMessageW(copy.window, 0x10, 0, 0))
                        self.assertEqual(app.wait(timeout=10), 0)
                finally:
                    if app.poll() is None:
                        app.kill()

        def saved():
            """Level, shape, columns, rows and state in the file."""
            data = read_saved(target)
            return data[5], data[6], data[8], data[9], data[12]

        def opened():
            data = read_saved(target)
            count = data[8]*data[9]
            entries = int.from_bytes(data[250:252], "little") if data[4] in (3, 4, 5) else 0
            offset = 252 + count + 10*entries if data[4] in (3, 4, 5) else 250
            return [i for i in range(count) if data[offset+i] & 2]

        def marks():
            data = read_saved(target)
            count = data[8]*data[9]
            entries = int.from_bytes(data[250:252], "little") if data[4] in (3, 4, 5) else 0
            offset = 252 + count + 10*entries if data[4] in (3, 4, 5) else 250
            return [i for i in range(count) if data[offset+i] & 12]

        class MONITORINFO(ct.Structure):
            _fields_ = [("cbSize", w.DWORD), ("rcMonitor", w.RECT), ("rcWork", w.RECT), ("dwFlags", w.DWORD)]

        def work_area(copy):
            monitor = user.MonitorFromWindow(copy.window, 2)
            info = MONITORINFO(cbSize=ct.sizeof(MONITORINFO))
            self.assertTrue(user.GetMonitorInfoW(monitor, ct.byref(info)))
            dpi = user.GetDpiForWindow(copy.window)
            r = info.rcWork
            return r.left, r.top, r.right, r.bottom, dpi

        def fits(copy, size):
            """Whether the board fits inside the monitor's work area."""
            wl, wt, wr, wb, dpi = work_area(copy)
            return (size[0]*dpi/96 + 16 <= wr - wl and
                    size[1]*dpi/96 + 39 <= wb - wt)

        def measure(copy, size, before=None):
            """The client has this size, or fits within the monitor's work area when shrunk."""
            if not fits(copy, size):
                wl, wt, wr, wb, dpi = work_area(copy)
                rect = w.RECT()
                user.GetWindowRect(copy.window, ct.byref(rect))
                self.assertGreaterEqual(rect.left, wl)
                self.assertGreaterEqual(rect.top, wt)
                self.assertLessEqual(rect.right, wr)
                self.assertLessEqual(rect.bottom, wb)
                return
            if size:
                for have, want in zip(copy.size(), size, strict=True):
                    self.assertLess(abs(have - want), 1.01, (copy.size(), size))

        if mode == "display-corners":
            self._run_display_corners(launch, user, work_area, expected_tile_size, board_size_dip, levels, saved, opened, expect_size)
            return

        with launch() as game:
            size = wanted(0, 0)
            measure(game, size)
            for entry, level, shape in ((1, 1, 0), (2, 2, 0), (0, 0, 0), (5, 0, 1), (1, 1, 1), (4, 1, 0), (0, 0, 0)):
                before = game.size()
                game.choose(entry, tap=121 if entry == 2 else 18)
                self.assertEqual(saved(), (level, shape, *levels[level][:2], 0))
                measure(game, wanted(level, shape), before)
            # The first square has the focus: F marks it.
            game.key(39)
            game.choose(1)
            game.key(ord("F"))
            self.assertEqual(marks(), [0])
            game.key(ord("F"))
            game.key(ord("F"))
            self.assertEqual(marks(), [])
            game.key(13)
            self.assertEqual(saved()[4], 1)
            playing = read_saved(target)
            # The question changes nothing until Start, by Enter, answers it.
            game.choose(0)
            self.assertEqual(read_saved(target), playing)
            game.key(27)
            game.key(27)  # from the level button, where the menu was opened, to the board
            self.assertEqual(read_saved(target), playing)
            game.choose(0)
            game.key(13)
            self.assertEqual(saved(), (0, 0, 10, 10, 0))
            measure(game, wanted(0, 0))
        with launch(crash=True) as game:
            game.choose(1)
        # It ended without a close. What was chosen is there, in its size.
        with launch() as game:
            self.assertEqual(saved(), (1, 0, 15, 13, 0))
            measure(game, wanted(1, 0))
            game.key(ord("F"))
            self.assertEqual(marks(), [0])
            game.key(ord("F"))
            game.key(ord("F"))
            # Maximised, the window stays so, and the new board can be hit where it is drawn.
            game.command(0xf030)
            self.assertTrue(game.zoomed())
            for entry, level in ((0, 0), (1, 1)):
                game.choose(entry)
                self.assertTrue(game.zoomed())
                self.assertEqual(saved()[:4], (level, 0, *levels[level][:2]))
                width, height = game.size()
                columns, rows, _ = levels[level]
                side = expected_tile_size(0, columns, rows, width - 28, height - 174, True)
                bw, bh = board_size_dip(0, columns, rows, side)
                left = (width - bw)/2 + 6
                top = 134 + max(0, (height - 174 - bh)/2) + 6
                step = side + 3
                game.key(ord("F"))
                game.key(ord("F"))
                game.key(ord("F"))
                game.click(width - 110, 52)  # flag mode
                for column, row in ((columns-1, 0), (3, 2), (0, rows-1), (columns-1, rows-1)):
                    x, y = left + step*column + side/2, top + step*row + side/2
                    self.assertLess(y, height - 40, (level, column, row, y, height))
                    game.click(x, y)
                    self.assertEqual(marks(), [row*columns + column])
                    game.click(x, y)
                    game.click(x, y)
                    self.assertEqual(marks(), [])
                game.click(width - 110, 52)
            game.choose(0)
            game.command(0xf120)
            self.assertFalse(game.zoomed())
            measure(game, wanted(0, 0))
            # Chosen while maximised and closed so: the restore comes in the next run. A size
            # that the player had given the window before says nothing of the new board.
            rect = w.RECT()
            user.GetWindowRect(game.window, ct.byref(rect))
            wide = round(100*user.GetDpiForWindow(game.window)/96)
            user.SetWindowPos(game.window, None, 0, 0, rect.right - rect.left + wide, rect.bottom - rect.top, 0x16)
            game.paint()
            self.assertAlmostEqual(game.size()[0], wanted(0, 0)[0] + 100, delta=1.01)
            game.command(0xf030)
            game.choose(5)
        with launch() as game:
            self.assertTrue(game.zoomed())
            self.assertEqual(saved(), (0, 1, 10, 10, 0))
            game.command(0xf120)
            self.assertFalse(game.zoomed())
            measure(game, wanted(0, 1))
        # Two running copies choose different games. The file holds the last one whole.
        with launch() as first, launch() as second:
            first.choose(1)
            self.assertEqual(saved(), (1, 1, 15, 13, 0))
            second.choose(4)
            self.assertEqual(saved(), (0, 0, 10, 10, 0))
        self.practise(launch, measure, target, user)
        self.read(launch, target)
        self.turn(launch, target, user)
        self.move(launch, target, user)
        self.custom(launch, target, user)
        self.offset_hard(launch, target, user, work_area, expected_tile_size, board_size_dip, levels, saved, marks, opened)

    def _run_display_corners(self, launch, user, work_area, expected_tile_size, board_size_dip, levels, saved, opened, expect_size):
        """Live menu/dialog selection of Custom 40x24 and Hard 24x16 with zero post-selection resize."""
        import ctypes as ct
        from ctypes import wintypes as w

        if expect_size is not None:
            got = (user.GetSystemMetrics(0), user.GetSystemMetrics(1))
            self.assertEqual(got, expect_size)

        def open_matrix(game, cols, rows, fx, fy, clx, cly):
            last = cols*rows - 1
            game.key(113)
            game.key(36)
            game.key(33)
            game.click(fx, fy)
            self.assertEqual(saved()[4], 1)
            self.assertIn(0, opened())
            game.key(113)
            game.key(36)
            game.key(33)
            game.key(32)
            self.assertEqual(saved()[4], 1)
            self.assertIn(0, opened())
            game.key(113)
            game.key(35)
            game.key(34)
            game.key(32)
            self.assertEqual(saved()[4], 1)
            self.assertIn(last, opened())
            game.key(113)
            game.key(35)
            game.key(34)
            game.click(clx, cly)
            self.assertEqual(saved()[4], 1)
            self.assertIn(last, opened())
            game.key(113)

        def corner_coords(width, height, cols, rows, side):
            bw, bh, _, _, fx, fy, lx, ly = board_corner_coords(width, height, cols, rows, side)
            return bw, bh, fx, fy, lx, ly

        rect = w.RECT()
        with launch() as game:
            # Case 1: Custom 40x24 with 180 mines chosen from the live menu with zero post-selection resize.
            game.choose(3)
            for text in ("40", "24", "180"):
                for ch in text:
                    user.SendMessageW(game.window, 0x102, ord(ch), 1)
                game.key(9)
            game.key(13)
            game.paint()
            self.assertEqual(saved()[:4], (3, 0, 40, 24))
            wl, wt, wr, wb, _ = work_area(game)
            user.GetWindowRect(game.window, ct.byref(rect))
            self.assertGreaterEqual(rect.left, wl)
            self.assertGreaterEqual(rect.top, wt)
            self.assertLessEqual(rect.right, wr)
            self.assertLessEqual(rect.bottom, wb)
            w2, h2 = game.size()
            side2 = expected_tile_size(0, 40, 24, w2 - 28, h2 - 174, False)
            _, bh2, fx2, fy2, lx2, ly2 = corner_coords(w2, h2, 40, 24, side2)
            if expect_size == (1280, 720):
                self.assertEqual(wr - wl, 1280)
                self.assertLessEqual(wb - wt, 720)
                self.assertEqual(side2, 24)
                self.assertGreater(bh2, h2 - 174)
            open_matrix(game, 40, 24, fx2, fy2, lx2, ly2)

            # Case 2: Hard 24x16 chosen from bottom-right Easy with zero post-selection resize.
            game.choose(0)
            wl, wt, wr, wb, _ = work_area(game)
            user.GetWindowRect(game.window, ct.byref(rect))
            ow, oh = rect.right - rect.left, rect.bottom - rect.top
            user.SetWindowPos(game.window, None, max(wl, wr - ow - 4), max(wt, wb - oh - 4), ow, oh, 0x15)
            game.paint()
            game.choose(2, tap=121)
            self.assertEqual(saved(), (2, 0, *levels[2][:2], 0))
            user.GetWindowRect(game.window, ct.byref(rect))
            self.assertGreaterEqual(rect.left, wl)
            self.assertGreaterEqual(rect.top, wt)
            self.assertLessEqual(rect.right, wr)
            self.assertLessEqual(rect.bottom, wb)
            wh, hh = game.size()
            side_h = expected_tile_size(0, levels[2][0], levels[2][1], wh - 28, hh - 174, False)
            _, _, fxh, fyh, lxh, lyh = corner_coords(wh, hh, levels[2][0], levels[2][1], side_h)
            if expect_size == (1280, 720):
                self.assertLess(side_h, 36)
            open_matrix(game, levels[2][0], levels[2][1], fxh, fyh, lxh, lyh)

    # Display-mode testing boundary:
    # test_display_corners sets 1280x720 live on hosted CI via Set-DisplayResolution (never on shared local
    # desktops) and runs Custom 40x24 and Hard 24x16 with zero post-selection resize; live 144-DPI (150%)
    # hosted-runner verification is tracked in D01 T01 §43 because Set-DisplayResolution leaves DPI at 96
    # and Windows win32k blocks cross-process WM_DPICHANGED.
    def offset_hard(self, launch, target, user, work_area, expected_tile_size, board_size_dip, levels, saved, marks, opened):
        """Offset Easy window placed bottom-right chooses Hard and stays inside rcWork with reachable corners and zoom."""
        import ctypes as ct
        from ctypes import wintypes as w

        def ctrl_key(game, vk):
            mine = ct.WinDLL("kernel32").GetCurrentThreadId()
            its = user.GetWindowThreadProcessId(game.window, None)
            old = (ct.c_ubyte*256)()
            state = (ct.c_ubyte*256)()
            state[0x11] = 0x80
            self.assertTrue(user.AttachThreadInput(mine, its, True))
            try:
                user.GetKeyboardState(old)
                self.assertTrue(user.SetKeyboardState(state))
                user.SendMessageW(game.window, 0x100, vk, 1)
                user.SendMessageW(game.window, 0x101, vk, ct.c_ssize_t(0xC0000001))
            finally:
                user.SetKeyboardState(old)
                user.AttachThreadInput(mine, its, False)
            game.paint()

        with launch() as game:
            game.choose(0)
            wl, wt, wr, wb, _ = work_area(game)
            rect = w.RECT()
            user.GetWindowRect(game.window, ct.byref(rect))
            ow, oh = rect.right - rect.left, rect.bottom - rect.top
            user.SetWindowPos(game.window, None, max(wl, wr - ow - 4), max(wt, wb - oh - 4), ow, oh, 0x15)
            game.paint()
            game.choose(2, tap=121)
            self.assertEqual(saved(), (2, 0, *levels[2][:2], 0))
            user.GetWindowRect(game.window, ct.byref(rect))
            self.assertGreaterEqual(rect.left, wl)
            self.assertGreaterEqual(rect.top, wt)
            self.assertLessEqual(rect.right, wr)
            self.assertLessEqual(rect.bottom, wb)
            columns, rows, _ = levels[2]
            width, height = game.size()
            side = expected_tile_size(0, columns, rows, width - 28, height - 174, False)
            bw, bh = board_size_dip(0, columns, rows, side)
            left = (width - bw)/2 + 6
            top = 134 + 6
            step = side + 3
            # First square marked & cleared by key and pointer.
            game.key(36)  # Home
            game.key(33)  # Page Up
            game.key(ord("F"))
            self.assertEqual(marks(), [0])
            game.key(ord("F"))
            game.key(ord("F"))
            self.assertEqual(marks(), [])
            game.click(width - 110, 52)  # flag mode
            game.click(left + side/2, top + side/2)
            self.assertEqual(marks(), [0])
            game.click(left + side/2, top + side/2)
            game.click(left + side/2, top + side/2)
            self.assertEqual(marks(), [])
            # Last square reached & marked by key and by pointer (scrolling if needed).
            game.key(35)  # End
            game.key(34)  # Page Down
            game.key(ord("F"))
            self.assertEqual(marks(), [rows*columns - 1])
            game.key(ord("F"))
            game.key(ord("F"))
            self.assertEqual(marks(), [])
            _, _, _, _, fxh, fyh, lx, ly = board_corner_coords(width, height, columns, rows, side)
            game.click(lx, ly)
            self.assertEqual(marks(), [rows*columns - 1])
            game.click(lx, ly)
            game.click(lx, ly)
            self.assertEqual(marks(), [])
            # Forward and reverse zoom changes tile positions while keeping window size intact.
            before = game.size()
            game.key(36)  # Home
            game.key(33)  # Page Up
            tx, ty = left + 5*step + side/2, top + side/2
            game.click(tx, ty)
            self.assertEqual(marks(), [5])
            game.click(tx, ty)
            game.click(tx, ty)
            self.assertEqual(marks(), [])
            ctrl_key(game, 0xBB)
            ctrl_key(game, 0xBB)
            game.click(tx, ty)
            self.assertNotEqual(marks(), [5])
            ctrl_key(game, 0xBD)
            ctrl_key(game, ord("0"))
            self.assertEqual(game.size(), before)
            game.key(113)  # F2 clears any mark left while zoomed
            self.assertEqual(marks(), [])
            game.click(tx, ty)
            self.assertEqual(marks(), [5])
            game.click(tx, ty)
            game.click(tx, ty)
            self.assertEqual(marks(), [])
            game.click(width - 110, 52)
            # Live 8-combination opening matrix: Hard and Custom 40x24, first & last squares, key & pointer.
            def open_matrix(cols, rows, fx, fy, clx, cly):
                last = cols*rows - 1
                game.key(113)
                game.key(36)
                game.key(33)
                game.click(fx, fy)
                self.assertEqual(saved()[4], 1)
                self.assertIn(0, opened())
                game.key(113)
                game.key(36)
                game.key(33)
                game.key(32)
                self.assertEqual(saved()[4], 1)
                self.assertIn(0, opened())
                game.key(113)
                game.key(35)
                game.key(34)
                game.key(32)
                self.assertEqual(saved()[4], 1)
                self.assertIn(last, opened())
                game.key(113)
                game.key(35)
                game.key(34)
                game.click(clx, cly)
                self.assertEqual(saved()[4], 1)
                self.assertIn(last, opened())
                game.key(113)

            open_matrix(columns, rows, fxh, fyh, lx, ly)
            # Custom 40x24 with 180 mines chosen live with zero post-selection resize.
            game.choose(3)
            for text, tab in (("40", True), ("24", True), ("180", True)):
                for ch in text:
                    user.SendMessageW(game.window, 0x102, ord(ch), 1)
                if tab:
                    game.key(9)
            game.key(13)
            game.paint()
            self.assertEqual(saved()[:4], (3, 0, 40, 24))
            wl, wt, wr, wb, _ = work_area(game)
            user.GetWindowRect(game.window, ct.byref(rect))
            self.assertGreaterEqual(rect.left, wl)
            self.assertGreaterEqual(rect.top, wt)
            self.assertLessEqual(rect.right, wr)
            self.assertLessEqual(rect.bottom, wb)
            w2, h2 = game.size()
            side2 = expected_tile_size(0, 40, 24, w2 - 28, h2 - 174, False)
            _, _, _, _, fx2, fy2, lx2, ly2 = board_corner_coords(w2, h2, 40, 24, side2)
            open_matrix(40, 24, fx2, fy2, lx2, ly2)

    def custom(self, launch, target, user):
        """Custom board menu-to-edit-to-Start-to-preset-to-restart walk."""
        import struct

        def type_chars(game, text):
            for ch in text:
                user.SendMessageW(game.window, 0x102, ord(ch), 1)

        def board_info():
            data = read_saved(target)
            return data[5], data[6], data[8], data[9], struct.unpack_from("<H", data, 10)[0], data[12]

        with launch() as game:
            was_playing = board_info()[5] == 1
            game.choose(3)
            type_chars(game, "20")
            game.key(9)
            type_chars(game, "14")
            game.key(9)
            type_chars(game, "42")
            game.key(9)
            game.key(13)
            if was_playing:
                game.key(13)
            game.paint()
            self.assertEqual(board_info()[:5], (3, 0, 20, 14, 42))
            game.choose(0)
            if board_info()[5] == 1:
                game.key(13)
            self.assertEqual(board_info()[:5], (0, 0, 10, 10, 14))
        with launch() as game:
            self.assertEqual(board_info()[:5], (0, 0, 10, 10, 14))
            game.choose(3)
            game.key(9)
            game.key(9)
            game.key(9)
            game.key(13)
            game.paint()
            self.assertEqual(board_info()[:5], (3, 0, 20, 14, 42))

    def practise(self, launch, measure, target, user):
        """Practice on the narrowest board: its width, its message and what a relaunch keeps."""
        import struct
        import time
        import zlib

        def practice():
            data = read_saved(target)
            return data[7], data[12], struct.unpack_from("<H", data, 250)[0]

        # A Ready custom board of 8 by 8 with 14 mines in the file of an Easy one.
        with launch() as game:
            game.choose(4)
            game.choose(0)
        data = bytearray(read_saved(target))
        self.assertEqual(data[4:13], bytes((5, 0, 0, 0, 10, 10, 14, 0, 0)))
        self.assertEqual(data[250:452], bytes(202))
        data[5], data[8:12] = 3, bytes((8, 8, 14, 0))
        del data[252:324]
        struct.pack_into("<I", data, len(data) - 4, zlib.crc32(data[:-4]))
        target.write_bytes(data)
        tall = 134 + 39*8 - 3 + 12 + 40
        with launch() as game:
            game.choose(0, more=True)
            self.assertEqual(practice(), (1, 0, 0))
            measure(game, (400, tall))
            # Windows holds the least width, which follows the mode.
            user.SetWindowPos(game.window, None, 0, 0, 100, 900, 0x16)
            game.paint()
            self.assertAlmostEqual(game.size()[0], 400, delta=1.01)
            game.choose(0, more=True)
            self.assertEqual(practice(), (0, 0, 0))
            measure(game, (360, tall))
            game.choose(0, more=True)
            measure(game, (400, tall))
        with launch(crash=True) as game:
            measure(game, (400, tall))
            self.assertEqual(practice(), (1, 0, 0))
            game.key(39)
            game.key(13)
            self.assertEqual(practice(), (1, 1, 1))
            playing = read_saved(target)
            game.key(ord("H"))
            game.paint()
            height = game.size()[1] - tall
            self.assertIn(round(height), (94, 114, 134))
            self.assertEqual(read_saved(target), playing)
        # It ended with a hint open: the same game, at the height of before.
        with launch() as game:
            self.assertEqual(practice(), (1, 1, 1))
            measure(game, (400, tall))
            game.key(13)  # Resume has the focus
            game.key(ord("H"))
            game.key(13)
            game.key(13)
            self.assertGreater(practice()[2], 1)
            game.click(game.size()[0] - 197, 52)  # Undo
            self.assertEqual(practice(), (1, 1, 1))
            # Maximised, a hint changes no size, and the window comes back at that of before.
            game.command(0xf030)
            full = game.size()
            game.key(ord("H"))
            game.paint()
            self.assertTrue(game.zoomed())
            self.assertEqual(game.size(), full)
            game.key(27)
            game.command(0xf120)
            measure(game, (400, tall))
            # Asked before it was maximised and closed in between, it gives its height back too.
            game.key(ord("H"))
            game.paint()
            self.assertGreater(game.size()[1], tall + 90)
            game.command(0xf030)
            game.key(27)
            game.command(0xf120)
            time.sleep(.2)
            game.paint()
            measure(game, (400, tall))
        with launch() as game:
            game.paint()
            measure(game, (400, tall))

    def read(self, launch, target):
        """Statistics and How to play by keys, and what a reset leaves in the file."""
        import struct
        import zlib

        with launch() as game:
            game.choose(0)
            if read_saved(target)[12]:
                game.key(13)  # Start, where a game was in play
        score = struct.pack("<5IQ", 5, 3, 2, 2, 71, 300)
        shape = (score + bytes(56) + score)
        data = bytearray(read_saved(target))
        self.assertEqual(data[5:7], bytes((0, 0)))
        data[26:250] = shape*2
        struct.pack_into("<I", data, len(data) - 4, zlib.crc32(data[:-4]))
        target.write_bytes(data)

        def scores():
            return read_saved(target)[26:250]

        with launch(crash=True) as game:
            self.assertEqual(scores(), shape*2)
            game.key(39)
            game.key(13)
            self.assertEqual(read_saved(target)[12], 1)
            playing = read_saved(target)
            for entry in (2, 1):
                game.choose(entry, more=True)
                game.key(33)
                game.key(34)
                game.key(13)  # Close has the focus
                game.key(27)  # and the first row had it before
                self.assertEqual(read_saved(target), playing)
            game.choose(1, more=True)
            game.key(9)
            game.key(13)  # Reset…
            game.paint()
            game.key(13)  # Cancel has the focus
            self.assertEqual(read_saved(target), playing)
            game.key(9)
            game.key(13)
            game.key(9)
            game.key(13)  # Reset
            game.paint()
            self.assertEqual(scores(), bytes(112) + shape)
            self.assertEqual(read_saved(target)[252:-4], playing[252:-4])
        with launch() as game:
            self.assertEqual(scores(), bytes(112) + shape)
            game.choose(1, more=True)
            game.key(9)  # Reset… is off, so the focus stays on Close
            game.key(13)
            game.key(27)
        self.assertEqual(scores(), bytes(112) + shape)

    def turn(self, launch, target, user):
        """All five settings by keys, in the file and on the window of the next program."""
        import ctypes as ct
        from ctypes import wintypes as w

        gdi = ct.WinDLL("gdi32")
        gdi.GetPixel.restype = w.DWORD
        user.GetDC.restype = w.HDC

        def settings():
            return tuple(read_saved(target)[13:18])

        def kept():
            """The file without the settings, the clock and the checksum."""
            data = read_saved(target)
            return data[:13] + data[26:-4]

        def light(game, x, y, width=1, height=1):
            """How light each pixel of this part is, from 0 to 255."""
            scale = user.GetDpiForWindow(game.window)/96
            dc = w.HDC(user.GetDC(game.window))
            try:
                found = [gdi.GetPixel(dc, round(i*scale), round(j*scale)) for i in range(x, x+width) for j in range(y, y+height)]
            finally:
                user.ReleaseDC(game.window, dc)
            self.assertNotIn(0xffffffff, found)
            return [(value >> 8) & 255 for value in found]

        def look(game):
            """Whether title bar and page are light, and whether a clock is there."""
            game.paint()
            wide = round(game.size()[0])
            bar, page = light(game, 170, 6)[0], light(game, 6, 140)[0]
            clock = light(game, wide - 110, 86, 92, 26)
            self.assertEqual(bar > 128, page > 128, (bar, page))
            return page > 128, max(clock) - min(clock) > 90

        def theme(game, choice):
            game.key(13)
            game.key(36)
            for _ in range(choice):
                game.key(40)
            game.key(13)

        with launch(crash=True) as game:
            if read_saved(target)[7] == 0:
                game.choose(0, more=True)
                game.key(13)  # Start, where a game was in play
            game.key(39)
            game.key(13)
            game.key(36)
            game.key(13)
            playing = kept()
            self.assertEqual((playing[7], playing[12]), (1, 1))
            self.assertEqual(settings(), (0, 1, 1, 0, 1))
            self.assertTrue(look(game)[1])
            game.choose(3, more=True)
            game.key(9)
            theme(game, 1)
            self.assertEqual(settings(), (1, 1, 1, 0, 1))
            wanted = [1, 1, 1, 0, 1]
            for i in range(1, 5):
                game.key(9)
                game.key(32 if i % 2 else 13)
                wanted[i] ^= 1
                self.assertEqual(settings(), tuple(wanted))
            self.assertEqual(kept(), playing)
        # It ended with the dialog open. The first frame of the next one has the theme and no clock.
        with launch() as game:
            self.assertEqual(look(game), (True, False))
            self.assertEqual((settings(), kept()), ((1, 0, 0, 1, 0), playing))
            game.choose(3, more=True)
            game.key(9)
            theme(game, 2)
            wanted = [2, 0, 0, 1, 0]
            for i in range(1, 5):
                game.key(9)
                game.key(13)
                wanted[i] ^= 1
                self.assertEqual(settings(), tuple(wanted))
            game.key(27)
            self.assertEqual(look(game), (False, True))
            self.assertEqual(kept(), playing)
        with launch() as game:
            self.assertEqual(look(game), (False, True))
            self.assertEqual((settings(), kept()), ((2, 1, 1, 0, 1), playing))

    def move(self, launch, target, user):
        """The same move with Animations on and off: the same game, and the same board at rest."""
        import ctypes as ct
        from ctypes import wintypes as w
        import struct
        import time
        import zlib

        gdi = ct.WinDLL("gdi32")
        gdi.GetPixel.restype = w.DWORD
        user.GetDC.restype = w.HDC

        def board(game):
            game.paint()
            scale = user.GetDpiForWindow(game.window)/96
            wide, high = game.size()
            dc = w.HDC(user.GetDC(game.window))
            try:
                found = [gdi.GetPixel(dc, round(x*scale), round(y*scale))
                         for y in range(134, min(134 + 396, int(high)), 6) for x in range(8, int(wide) - 8, 6)]
            finally:
                user.ReleaseDC(game.window, dc)
            self.assertNotIn(0xffffffff, found)
            return found

        def game_of(data):
            """The board, the number of moves and the squares: all that has no time in it."""
            count, moves = data[8]*data[9], struct.unpack_from("<H", data, 250)[0]
            cells = 252 + count + 10*moves
            return bytes(data[4:13] + data[250:252] + data[cells:cells + count])

        start = bytearray(read_saved(target))
        self.assertEqual((start[12], start[17]), (1, 1))
        # The board is dealt anew in every run. A square that is still covered and has no mine shows the move on each.
        columns, cells = start[8], game_of(start)[-start[8]*start[9]:]
        row, column = divmod(cells.index(0), columns)
        seen = []
        for on in (1, 0):
            start[17] = on
            struct.pack_into("<I", start, len(start) - 4, zlib.crc32(start[:-4]))
            target.write_bytes(start)
            with launch() as game:
                game.key(13)  # Resume has the focus
                before = board(game)
                for key in (36, 33, *[40]*row, *[39]*column, 13):  # Home, Page Up, Down, Right
                    game.key(key)
                time.sleep(1)
                after = board(game)
                self.assertNotEqual(game_of(read_saved(target)), game_of(start))
                self.assertNotEqual(before, after)
                seen.append((after, game_of(read_saved(target))))
        self.assertEqual(seen[0][1], seen[1][1])
        self.assertEqual(seen[0][0], seen[1][0])

    def exercise(self, build, folder):
        import ctypes as ct
        from ctypes import wintypes as w
        import json
        import struct
        import time
        import zlib

        exe = build / "Minesweeper.exe"
        capture = build / "Minesweeper-capture.exe"
        user = ct.WinDLL("user32")
        windows = []

        @ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        def visit(handle, pid):
            owner = w.DWORD()
            user.GetWindowThreadProcessId(w.HWND(handle), ct.byref(owner))
            if owner.value == pid and user.IsWindowVisible(w.HWND(handle)):
                windows.append(handle)
            return True

        from contextlib import contextmanager

        def first_paint(handle):
            # A queued close can beat WM_PAINT even after input idle. The
            # SDK requires a painted frame in both GUI and console clients.
            self.assertTrue(user.InvalidateRect(handle, None, False))
            self.assertTrue(user.SendMessageTimeoutW(handle, 0x000F, 0, 0, 2, 5000, None))

        @contextmanager
        def launch(crash=False, abandon=False):
            windows.clear()
            with subprocess.Popen([exe], cwd=folder, env=env) as app:
                try:
                    for _ in range(100):
                        user.EnumWindows(visit, app.pid)
                        if windows or app.poll() is not None:
                            break
                        time.sleep(.05)
                    self.assertTrue(windows)
                    self.assertEqual(user.WaitForInputIdle(w.HANDLE(app._handle), 5000), 0)
                    handle = w.HWND(windows[0])
                    first_paint(handle)
                    # Extending the frame changes client geometry. The SDK
                    # discards the superseded paint and presents the next one.
                    first_paint(handle)

                    def post(message, key=0):
                        self.assertTrue(user.PostMessageW(handle, message, key, 0))
                    yield post
                    if crash:
                        self.assertIsNone(app.poll())
                        return
                    if not abandon:
                        post(0x10)
                    self.assertEqual(app.wait(timeout=10), 0)
                finally:
                    if app.poll() is None:
                        app.kill()

        def done(message, key):
            """Returns when the program has acted on it. A posted one can wait behind a slow paint, together with the next."""
            self.assertTrue(user.SendMessageTimeoutW(w.HWND(windows[0]), message, key, 0, 2, 5000, None))

        def wait_save(previous=None):
            for _ in range(120):
                if target.exists():
                    data = read_saved(target)
                    if data != previous:
                        return data
                time.sleep(.05)
            self.fail("game did not save the move")

        with tempfile.TemporaryDirectory() as profile:
            env = dict(os.environ, LOCALAPPDATA=profile, USERPROFILE=profile)
            target = Path(profile) / "Minesweeper" / "game.bin"
            other = Path(profile) / "game.bin"
            other.write_bytes(b"unrelated")

            def bounds():
                r = w.RECT()
                self.assertTrue(user.GetWindowRect(w.HWND(windows[0]), ct.byref(r)))
                return r.left, r.top, r.right-r.left, r.bottom-r.top

            def caption():
                hwnd = w.HWND(windows[0])
                scale = user.GetDpiForWindow(hwnd)/96
                origin = w.POINT()
                client = w.RECT()
                self.assertTrue(user.ClientToScreen(hwnd, ct.byref(origin)))
                self.assertTrue(user.GetClientRect(hwnd, ct.byref(client)))
                title = ct.create_unicode_buffer(64)
                self.assertTrue(user.GetWindowTextW(hwnd, title, len(title)))
                self.assertEqual(title.value, "Minesweeper")
                self.assertTrue(user.GetSystemMenu(hwnd, False))
                self.assertTrue(user.SendMessageW(hwnd, 0x7f, 0, 0))  # WM_GETICON

                def hit(x, y=16):
                    sx = origin.x + (client.right if x < 0 else 0) + round(x*scale)
                    sy = origin.y + round(y*scale)
                    return user.SendMessageW(hwnd, 0x84, 0, (sx & 65535) | ((sy & 65535) << 16))

                self.assertEqual(hit(24), 3)  # HTSYSMENU
                self.assertEqual([hit(x) for x in range(125, 174)], [2]*49)
                self.assertEqual(hit(24, 52), 1)  # HTCLIENT
                self.assertEqual([hit(x) for x in (-115, -69, -23)], [8, 9, 20])

            def native_walk(shape):
                hwnd = w.HWND(windows[0])
                caption()
                thread = user.GetWindowThreadProcessId(hwnd, None)
                class Gui(ct.Structure):
                    _fields_ = [("size", w.DWORD), ("flags", w.DWORD), ("handles", w.HWND*6), ("rect", w.RECT)]
                gui = Gui(ct.sizeof(Gui))

                def menu(opened):
                    for _ in range(100):
                        self.assertTrue(user.GetGUIThreadInfo(thread, ct.byref(gui)))
                        if bool(gui.flags & 4 and gui.handles[3] == hwnd.value) == opened:
                            return
                        time.sleep(.02)
                    self.fail(f"system menu after {message:#x} did not reach open={opened}")

                point = w.POINT()
                self.assertTrue(user.ClientToScreen(hwnd, ct.byref(point)))
                scale = user.GetDpiForWindow(hwnd)/96
                def screen(x):
                    return ((point.x+round(x*scale)) & 65535) | (((point.y+round(16*scale)) & 65535) << 16)

                # The icon opens its menu with the release. A menu that opens with the press is closed by the release again.
                # Keep the caption context click and Alt+Space independent.
                icon = screen(24)
                self.assertEqual(user.SendMessageW(hwnd, 0x84, 0, icon), 3)
                for message, key, data in ((0xa2, 3, icon), (0xa5, 2, screen(150)), (0x106, 32, 0x20000001)):
                    if message == 0xa2:
                        user.SendMessageW(hwnd, 0xa1, key, data)
                        menu(False)
                    self.assertTrue(user.PostMessageW(hwnd, message, key, data))
                    menu(True)
                    for _ in range(2):
                        self.assertTrue(user.GetGUIThreadInfo(thread, ct.byref(gui)))
                        if gui.flags & 4:
                            self.assertTrue(user.PostMessageW(hwnd, 0x100, 27, 1))
                            time.sleep(.1)
                    menu(False)
                def client_mark(shape):
                    dpi = user.GetDpiForWindow(hwnd)
                    rect = w.RECT()
                    self.assertTrue(user.GetClientRect(hwnd, ct.byref(rect)))
                    width = rect.right*96/dpi
                    height = rect.bottom*96/dpi

                    def click(x, y):
                        pt = round(x*dpi/96) | (round(y*dpi/96) << 16)
                        user.SendMessageW(hwnd, 0x201, 1, pt)
                        user.SendMessageW(hwnd, 0x202, 0, pt)

                    # Start each pass with flag mode off and an untouched Ready board.
                    # The first hex centre is 26 DIPs into a centred 415 DIP board.
                    click(width-110, 52)
                    if user.IsZoomed(hwnd):
                        room_w, room_h = width - 28, height - 174
                        side = expected_tile_size(shape, 10, 10, room_w, room_h, True)
                        bw, bh = board_size_dip(shape, 10, 10, side)
                        wrap_x = (width - bw)/2
                        wrap_y = 134 + max(0.0, (room_h - bh)/2)
                        x, y = (wrap_x + 8 + (side + 2)/2, wrap_y + 8 + side*0.577) if shape else (wrap_x + 6 + side/2, wrap_y + 6 + side/2)
                    else:
                        x, y = (width/2-181.5, 163) if shape else (width/2-175.5, 158)
                    click(x, y)
                    data = read_saved(target)
                    self.assertEqual((data[4], data[6], data[12], data[352] & 12), (5, shape, 0, 4),
                                     (width, dpi, user.IsZoomed(hwnd)))
                    for mark in (8, 0):
                        click(x, y)
                        self.assertEqual(read_saved(target)[352] & 12, mark)
                    click(width-110, 52)

                # Operate the actual system menu by keyboard. Select by its
                # localized accelerator instead of assuming English menu text.
                user.GetSystemMenu.restype = w.HMENU
                system_menu = w.HMENU(user.GetSystemMenu(hwnd, False))
                for command, zoom in ((0xf030, True), (0xf120, False)):
                    label = ct.create_unicode_buffer(128)
                    self.assertTrue(user.GetMenuStringW(system_menu, command, label, len(label), 0))
                    accelerator = label.value.split("&", 1)[1][0]
                    self.assertTrue(user.PostMessageW(hwnd, 0x106, 32, 0x20000001))
                    menu(True)
                    self.assertTrue(user.PostMessageW(hwnd, 0x102, ord(accelerator), 1))
                    menu(False)
                    self.assertEqual(bool(user.IsZoomed(hwnd)), zoom)
                    first_paint(hwnd)
                    caption()
                    client_mark(shape)
                for zoom in (True, False):
                    user.SendMessageW(hwnd, 0xa3, 2, screen(150))
                    self.assertEqual(bool(user.IsZoomed(hwnd)), zoom)
                    first_paint(hwnd)
                    caption()
                    client_mark(shape)

            def visible():
                hwnd = w.HWND(windows[0])
                first_paint(hwnd)
                scale = user.GetDpiForWindow(hwnd)/96
                user.GetDC.restype = w.HDC
                dc = w.HDC(user.GetDC(hwnd))
                self.assertTrue(dc)
                gdi = ct.WinDLL("gdi32")
                gdi.GetPixel.restype = w.DWORD
                def sample(x, y, width, height, step):
                    return tuple(gdi.GetPixel(dc, round(i*scale), round(j*scale))
                                 for i in range(x, x+width, step) for j in range(y+32, y+32+height, step))
                try:
                    left = sample(46, 54, 47, 24, 2)
                    time = sample(361, 54, 48, 24, 2)
                    grid = sample(24, 111, 210, 65, 6)
                    self.assertNotIn(0xffffffff, left+time+grid)
                    self.assertGreater(len(set(left)), 3)
                    self.assertGreater(len(set(time)), 3)
                    return left, time, grid
                finally:
                    user.ReleaseDC(hwnd, dc)

            user.SetThreadDpiAwarenessContext.restype = w.HANDLE
            original_dpi = user.SetThreadDpiAwarenessContext(w.HANDLE(-4))
            self.assertTrue(original_dpi)

            with launch(crash=True) as post:
                caption()
                post(0x100, ord("F"))
                post(0x101, ord("F"))
                ready = wait_save()
                self.assertEqual((ready[4], ready[12], ready[352]), (5, 0, 4))
                for key in (39, 39, 39, 13):
                    post(0x100, key)
                    post(0x101, key)
                active = wait_save(ready)
                flags, clock, tiles = visible()
                self.assertGreater(len(set(tiles)), 2)
                self.assertEqual((active[12], active[250] & 12), (1, 4))
            with launch(crash=True) as post:
                self.assertEqual(read_saved(target), active)
                restored_flags, restored_clock, cover = visible()
                self.assertEqual(len(set(cover)), 1)
                self.assertEqual(restored_flags, flags)
                self.assertEqual(restored_clock, clock)
                done(0x100, 13)
                done(0x101, 13)
                time.sleep(.12)
                post(0x100, ord("P"))
                post(0x101, ord("P"))
                frozen = wait_save(active)
                self.assertGreater(int.from_bytes(frozen[18:26], "little"), 0)
            with launch() as post:
                time.sleep(.12)
            self.assertEqual(read_saved(target), frozen)
            # Use the private HWND only. SC_MINIMIZE and SC_RESTORE exercise
            # actual window transitions. Simulate lock delivery without locking Windows.
            for message, away, back in ((0x112, 0xF020, 0xF120), (0x02B1, 7, 8)):
                with launch() as post:
                    done(0x100, 13)
                    done(0x101, 13)
                    time.sleep(.15)
                    original = bounds()
                    post(message, away)
                    paused = wait_save(frozen)
                    self.assertGreater(int.from_bytes(paused[18:26], "little"),
                                       int.from_bytes(frozen[18:26], "little"))
                    post(message, back)
                    time.sleep(.12)
                    restored = bounds()
                frozen = read_saved(target)
                self.assertEqual(frozen[:-26], paused[:-26])
                self.assertEqual(struct.unpack_from("<iiHH", paused, len(paused)-19), original)
                self.assertEqual(struct.unpack_from("<iiHH", frozen, len(frozen)-19), restored)
                if message == 0x02B1:
                    self.assertEqual(frozen, paused)
            with launch() as post:
                done(0x100, 13)
                done(0x101, 13)
                time.sleep(.15)
                post(0x100, ord("F"))
                post(0x101, ord("F"))
                wait_save(frozen)
            latest = read_saved(target)
            self.assertEqual(latest[251:-4], frozen[251:-4])
            self.assertEqual(latest[250] & 12, 8)
            self.assertGreater(int.from_bytes(latest[18:26], "little"), int.from_bytes(frozen[18:26], "little"))
            target.write_bytes(b"MSWP\xff")
            with launch() as post:
                post(0x100, 113)
                post(0x101, 113)
            self.assertEqual(read_saved(target), b"MSWP\xff")
            with launch() as post:
                target.write_bytes(frozen)
                handle = w.HWND(windows[0])
                for code in (13, ord("P"), ord("F")):
                    user.SendMessageW(handle, 0x100, code, 1)
                    user.SendMessageW(handle, 0x101, code, 1)
                    first_paint(handle)
                self.assertEqual(wait_save(frozen)[250] & 12, 8)
            with launch(abandon=True) as post:
                # Another instance installs a newer format while we are playing.
                target.write_bytes(b"MSWP\xff")
                for key in (113, 113, 9, 13, 13, 9, 13, 9, 13):
                    post(0x100, key)
                    post(0x101, key)
            self.assertEqual(read_saved(target), b"MSWP\xff")
            target.write_bytes(b"broken")
            with launch() as post:
                post(0x100, 13)
                post(0x101, 13)
            self.assertEqual(target.with_suffix(".bin.damaged").read_bytes(), b"broken")
            clean = read_saved(target)
            self.assertEqual(clean[4:18], bytes([5,0,0,0,10,10,14,0,0,0,1,1,0,1]))
            for shape in (1, 0):
                board = bytearray(clean)
                board[6] = shape
                struct.pack_into("<I", board, len(board)-4, zlib.crc32(board[:-4]))
                target.write_bytes(board)
                with launch():
                    native_walk(shape)
                self.assertEqual(read_saved(target)[:-26], board[:-26])
            for discard in (False, True):
                with launch(abandon=True) as post:
                    hwnd = w.HWND(windows[0])
                    if not discard:
                        # Use the restored, caption-inclusive client. Toggle
                        # Flag, mark the first tile and verify the actual save.
                        dpi = user.GetDpiForWindow(hwnd)
                        rect = w.RECT()
                        self.assertTrue(user.GetClientRect(hwnd, ct.byref(rect)))
                        width = rect.right*96/dpi
                        for x, y in ((width-110, 52), (width/2-175.5, 158)):
                            pt = round(x*dpi/96) | (round(y*dpi/96) << 16)
                            self.assertTrue(user.PostMessageW(hwnd, 0x201, 1, pt))
                            self.assertTrue(user.PostMessageW(hwnd, 0x202, 0, pt))
                        for _ in range(100):
                            data = read_saved(target)
                            if data[352] & 12 or data[12]:
                                break
                            time.sleep(.02)
                        self.assertEqual((data[12], data[352] & 12), (0, 4), (width, dpi))
                    before = read_saved(target)
                    kernel = ct.WinDLL("kernel32")
                    kernel.CreateFileW.restype = w.HANDLE
                    lock = kernel.CreateFileW(str(target), 0x80000000, 0, None, 3, 0, None)
                    self.assertNotEqual(lock, w.HANDLE(-1).value)
                    def key(code):
                        user.SendMessageW(hwnd, 0x100, code, 1)
                        user.SendMessageW(hwnd, 0x101, code, 1)
                    try:
                        for _ in range(2):
                            user.SendMessageW(hwnd, 0x112, 0xf060, 0)
                            first_paint(hwnd)
                            self.assertTrue(user.IsWindow(hwnd))
                        key(27)
                        key(70)
                        user.SendMessageW(hwnd, 0x112, 0xf060, 0)
                        if discard:
                            for code in (9, 13, 9, 13):
                                key(code)
                    finally:
                        kernel.CloseHandle(w.HANDLE(lock))
                    if not discard:
                        key(13)
                        self.assertEqual(read_saved(target)[352] & 12, 8)
                        post(0x112, 0xf060)
                if discard:
                    self.assertEqual(read_saved(target), before)
            # The retried question mark survived the discard. Clear it
            # through the game before the untouched Ready placement walk.
            with launch() as post:
                self.assertEqual(read_saved(target)[352] & 12, 8)
                post(0x100, ord("F"))
                post(0x101, ord("F"))
            restored = read_saved(target)
            self.assertEqual(restored[:-26], clean[:-26])
            clean = restored
            # Move with no game action or normal close before the kill.
            with launch(crash=True):
                hwnd = w.HWND(windows[0])
                work = w.RECT()
                self.assertTrue(user.SystemParametersInfoW(48, 0, ct.byref(work), 0))
                x, y, width, height = bounds()
                x2 = work.left+12 if x != work.left+12 else work.left+22
                self.assertTrue(user.SetWindowPos(hwnd, None, x2, work.top+12, 0, 0, 0x15))
                moved = wait_save(clean)
                expected = bounds()
                self.assertNotEqual(expected[:2], (x, y))
                self.assertEqual(moved[:-26], clean[:-26])
            with launch(crash=True) as post:
                self.assertEqual(bounds(), expected)
                post(0x112, 0xF030)
                maximized = wait_save(moved)
                self.assertEqual(maximized[-5], 1)
            with launch():
                self.assertTrue(user.IsZoomed(w.HWND(windows[0])))
                caption()
            # Model a removed display and a different source DPI using
            # the actual saved format. The SDK must clamp and rescale.
            synthetic = bytearray(moved)
            dpi = struct.unpack_from("<H", synthetic, len(synthetic)-7)[0]
            source = 144 if dpi != 144 else 96
            struct.pack_into("<iiHHH", synthetic, len(synthetic)-19,
                             -1000000, -1000000, 6*source, 4*source, source)
            struct.pack_into("<I", synthetic, len(synthetic)-4, zlib.crc32(synthetic[:-4]))
            target.write_bytes(synthetic)
            with launch():
                x, y, width, height = bounds()
                class Monitor(ct.Structure):
                    _fields_ = [("size", w.DWORD), ("screen", w.RECT), ("work", w.RECT), ("flags", w.DWORD)]

                user.MonitorFromWindow.restype = w.HANDLE
                current = w.HWND(windows[0])
                monitor = user.MonitorFromWindow(current, 0)
                self.assertTrue(monitor)
                info = Monitor(ct.sizeof(Monitor))
                self.assertTrue(user.GetMonitorInfoW(w.HANDLE(monitor), ct.byref(info)))
                work = info.work
                dpi = user.GetDpiForWindow(current)
                self.assertGreaterEqual(x, work.left)
                self.assertGreaterEqual(y, work.top)
                self.assertLessEqual(x+width, work.right)
                self.assertLessEqual(y+height, work.bottom)
                self.assertEqual(width, min(6*dpi, work.right-work.left))
                self.assertEqual(height, min(4*dpi, work.bottom-work.top))
            self.assertTrue(user.SetThreadDpiAwarenessContext(w.HANDLE(original_dpi)))
            self.assertFalse(any(clean[18:452]))
            self.assertEqual(clean[452:459], bytes([80, 19, 0])+b"WND1")
            self.assertEqual(other.read_bytes(), b"unrelated")

        # Exercise each SDK mouse route on a real private window. Client
        # coordinates are physical pixels at the destination window's DPI.
        with subprocess.Popen([build / "play-tests.exe", "mouse"], cwd=folder) as game:
            try:
                windows.clear()
                for _ in range(100):
                    user.EnumWindows(visit, game.pid)
                    if windows or game.poll() is not None:
                        break
                    time.sleep(.05)
                self.assertTrue(windows)
                hwnd = w.HWND(windows[0])
                first_paint(hwnd)
                # GCL_STYLE must include CS_DBLCLKS for Windows to generate the double-click message.
                self.assertTrue(user.GetClassLongW(hwnd, -26) & 0x0008)
                dpi = user.GetDpiForWindow(hwnd)
                self.assertGreater(dpi, 0)

                def send(message, buttons, column=1):
                    x = round((38 + 39*column)*dpi/96)
                    y = round(126*dpi/96)
                    self.assertTrue(user.PostMessageW(hwnd, message, buttons, x | (y << 16)))

                left, right, middle = 0x201, 0x204, 0x207
                routes = [[(left, 1), (left+1, 0), (left+2, 1), (left+1, 0)],
                          [(middle, 16), (middle+1, 0)]]
                for first, second in ((left, right), (right, left)):
                    for up, last in ((first, second), (second, first)):
                        routes.append([(first, 1 if first == left else 2), (second, 3),
                                       (up+1, 1 if last == left else 2), (last+1, 0)])
                for sequence in routes:
                    send(right, 2, 0)
                    send(right+1, 0, 0)
                    for message, buttons in sequence:
                        send(message, buttons)
                    for message in (0x100, 0x101):  # Enter on the focused result button
                        self.assertTrue(user.PostMessageW(hwnd, message, 13, 1))
                self.assertTrue(user.PostMessageW(hwnd, 0x10, 0, 0))
                self.assertEqual(game.wait(timeout=15), 0)
            finally:
                if game.poll() is None:
                    game.kill()

        def run(program, *arguments):
            with tempfile.TemporaryDirectory() as profile:
                isolated = dict(os.environ, LOCALAPPDATA=profile, USERPROFILE=profile)
                return subprocess.run([program, *arguments], cwd=folder, env=isolated, timeout=10).returncode

        saved = folder / "game.bin"
        saved.write_bytes(b"untouched")
        options = ["--design-state", "ready", "--theme", "dark", "--out"]
        self.assertEqual(run(exe, *options, folder), 2)
        self.assertEqual(run(build / "capture-fault.exe", *options, folder), 1)
        for invalid in [[], options, [*options, ""], [*options, folder, "extra"],
                        ["--design-state", "bad", *options[2:], folder],
                        [*options[:3], "bad", "--out", folder]]:
            self.assertEqual(run(capture, *invalid), 2)
        self.assertEqual(run(capture, *options, folder / "missing"), 1)
        self.assertEqual(list(folder.iterdir()), [saved])
        layout = folder / "layout.json"
        with layout.open("wb") as stream:
            stream.write(b"reserved")
            self.assertEqual(run(capture, *options, folder), 1)
        self.assertEqual(layout.read_bytes(), b"reserved")
        self.assertFalse((folder / "ready-dark.png").exists())
        # A process interrupted between publications can leave just the PNG.
        partial = folder / "interrupted"
        partial.mkdir()
        stale = partial / "ready-dark.png"
        stale.write_bytes(b"interrupted")
        self.assertEqual(run(capture, *options, partial), 1)
        self.assertEqual(stale.read_bytes(), b"interrupted")
        self.assertFalse((partial / "layout.json").exists())
        pairs = []
        for index in range(2):
            dest = folder / str(index)
            dest.mkdir()
            self.assertEqual(run(capture, *options, dest), 0)
            self.assertEqual(run(capture, *options, dest), 1)
            pairs.append(tuple((dest / name).read_bytes() for name in ("layout.json", "ready-dark.png")))
        self.assertEqual(pairs[0], pairs[1])
        self.assertEqual(json.loads(pairs[0][0])["ready"]["size"], [427, 573])
        self.assertEqual(saved.read_bytes(), b"untouched")

        # A timed-out capture must take both the program and its child with it.
        kernel = ct.WinDLL("kernel32", use_last_error=True)
        kernel.OpenProcess.restype = w.HANDLE
        fixture = """import os, pathlib, subprocess, sys, time
child = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(15)'])
pathlib.Path('pids').write_text(f'{os.getpid()} {child.pid}')
time.sleep(15)
"""
        import windows_capture
        with self.assertRaises(subprocess.TimeoutExpired):
            windows_capture.run_tree([sys.executable, "-c", fixture], cwd=folder, timeout=2)
        for code in (124, 256):
            result = windows_capture.run_tree([sys.executable, "-c", f"raise SystemExit({code})"],
                                              cwd=folder, timeout=5, check=False)
            self.assertEqual(result.returncode, code)
        pids = (folder / "pids").read_text().split()
        self.assertEqual(len(pids), 2)
        for pid in pids:
            handle = kernel.OpenProcess(0x100000, False, int(pid))  # SYNCHRONIZE
            if not handle:
                self.assertEqual(ct.get_last_error(), 87)  # No such process
                continue
            try:
                self.assertEqual(kernel.WaitForSingleObject(w.HANDLE(handle), 1000), 0)
            finally:
                kernel.CloseHandle(w.HANDLE(handle))

    def test_header(self):
        import json
        import numpy as np
        from tools.check_native import capture, design, join

        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "Minesweeper-capture.exe"
        layouts = json.loads(design.LAYOUT.read_text(encoding="utf8"))
        for state in ("ready", "playing", "medium", "hexagon-tiles", "lost", "cleared", "practice-hint"):
            with self.subTest(state=state), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                pair = []
                for theme in design.THEMES:
                    folder = root / theme
                    folder.mkdir()
                    pair.append(capture(exe, state, theme, folder))
                actual = join(*pair)
                reference = layouts[state]
                self.assertEqual(actual["size"], reference["size"])

                def header(directory, layout, theme):
                    # The full client width from the system title to the board.
                    with design.Image.open(directory / f"{state}-{theme}.png") as image:
                        frame = np.asarray(image.convert("RGB"))
                    self.assertEqual(list(frame.shape[1::-1]), layout["size"])
                    region = {**layout, "size": [layout["size"][0], 134]}
                    return design.part(frame, region, True, None, state, reference)

                for theme in design.THEMES:
                    want, expected = header(design.FRAMES, reference, theme)
                    got, drawn = header(root, actual, theme)
                    self.assertIsNone(design.compare_layout(expected, drawn))
                    self.assertIsNone(design.compare_frame(want, got, expected, (0, 0)))
                    # Compare each tabular slot so one missing digit cannot be
                    # hidden by its two neighbours in the aggregate ink score.
                    slots = []
                    for item in expected["items"]:
                        if item.get("text", "").isdigit():
                            x, y, width, height = item["box"]
                            step = width / len(item["text"])
                            for index, digit in enumerate(item["text"]):
                                slots.append({**item, "name": digit, "text": digit,
                                              "box": [x + index*step, y, step, height]})
                    self.assertEqual(len(slots), 6)
                    digits = {"items": slots}
                    self.assertLessEqual(design.undrawn(want, got, digits)[1], design.LIMITS["drawn"])
                    if state == "ready":
                        # Grey smoothing applies one coverage to all three channels.
                        # Interpolate the gradient between the edges of the clock.
                        bg = np.linspace(got[51:81, 367], got[51:81, 409], 43, axis=1)[:, 1:-1]
                        ink = 255 if theme == "dark" else 0
                        erased = got.copy()
                        erased[51:81, 382:395] = bg[:, 14:27]
                        self.assertGreater(design.undrawn(want, erased, digits)[1], design.LIMITS["drawn"])
                        alpha = (got[51:81, 368:409] - bg) / (ink - bg)
                        self.assertTrue(((alpha > .1) & (alpha < .8)).any())
                        self.assertLess(np.ptp(alpha, axis=2).max(), .01)

    def test_native_regions(self):
        exe = Path(os.environ["IMPOSSIBLE_BUILD"]).resolve() / "Minesweeper-capture.exe"
        for name, states in [("Difficulty", ["ready", "medium", "hexagon-tiles"]),
                             ("Pause (P)", ["ready", "playing"]),
                             ("Flag with a tap (F)", ["ready", "playing"]),
                             ("No guessing needed", ["ready", "playing", "medium", "hexagon-tiles",
                                                     "lost", "cleared", "paused"]),
                             ("Practice: hints and undo, not counted", ["practice-hint"])]:
            subprocess.run([sys.executable, ROOT / "tools/check_native.py", "--program", exe,
                            "--within", name, *states], check=True)


if __name__ == "__main__":
    sys.path.insert(0, sys.argv[2])
    if "--expect-private" in sys.argv or os.environ.get("IMPOSSIBLE_PRIVATE_DESKTOP_ACTIVE") == "1":
        import private_desktop
        desktop = private_desktop.current_desktop_name()
        active = private_desktop.input_desktop_name()
        if not desktop or not active or desktop.casefold() == active.casefold():
            raise SystemExit("Window proof did not reach a private desktop")
    with tempfile.TemporaryDirectory() as directory:
        if "--display-corners" in sys.argv:
            expect_size = None
            if "--expect-size" in sys.argv:
                raw = sys.argv[sys.argv.index("--expect-size") + 1]
                w_s, h_s = raw.split("x", 1)
                expect_size = (int(w_s), int(h_s))
            Window().display_corners(Path(sys.argv[1]).resolve(), Path(directory), expect_size)
        elif "--choices" in sys.argv:
            Window().choices(Path(sys.argv[1]).resolve(), Path(directory))
        else:
            Window().exercise(Path(sys.argv[1]).resolve(), Path(directory))
