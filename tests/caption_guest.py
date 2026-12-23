"""Run inside the SDK's disposable Windows 11 VM only."""
import ctypes as c
from ctypes import wintypes as w
import os
from pathlib import Path
import subprocess
import sys
import time

if sys.platform != 'win32' or Path.cwd() != Path(r'C:\job\in') or os.environ['USERNAME'].lower() != 'tester':
    raise SystemExit('Requires the SDK test guest')
import winreg
with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'HARDWARE\DESCRIPTION\System\BIOS') as bios:
    if winreg.QueryValueEx(bios, 'SystemProductName')[0] != 'Virtual Machine' or sys.getwindowsversion().build < 22000:
        raise SystemExit('Requires Windows 11 on Hyper-V')
sys.path.insert(0, os.getcwd())
from caption_window import ThreadInfo, wait_for, capture_frame, snap_layouts

user = c.windll.user32
user.SetProcessDpiAwarenessContext(c.c_void_p(-4))
print(sys.getwindowsversion())


class Pointer(c.Structure):
    _fields_ = [(name, w.DWORD) for name in ('kind', 'id', 'frame', 'flags')] + [
        ('source', w.HANDLE), ('target', w.HWND), ('pixel', w.POINT), ('metric', w.POINT),
        ('raw', w.POINT), ('metric_raw', w.POINT), ('time', w.DWORD), ('history', w.DWORD),
        ('data', w.INT), ('keys', w.DWORD), ('counter', c.c_uint64), ('change', w.DWORD)]


class Touch(c.Structure):
    _fields_ = [('pointer', Pointer), ('flags', w.DWORD), ('mask', w.DWORD),
                ('area', w.RECT), ('raw', w.RECT), ('orientation', w.DWORD), ('pressure', w.DWORD)]


def check(ok):
    if not ok:
        raise c.WinError()


def contact(x, y, flags):
    sample = Touch(Pointer(2, 0, 0, flags))
    sample.pointer.pixel = w.POINT(x, y)
    check(user.InjectTouchInput(1, c.byref(sample)))
    time.sleep(.04)


def gesture(point, dx=0, steps=2):
    x, y = point
    contact(x, y, 0x10006)  # DOWN, INRANGE, INCONTACT
    for i in range(1, steps+1):
        contact(x+dx*i//steps, y, 0x20006)  # UPDATE
    contact(x+dx, y, 0x40000)  # UP
    time.sleep(.5)


def walk(child, keyboard):
    def find():
        found = []

        @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        def visit(handle, _):
            pid = w.DWORD()
            thread = user.GetWindowThreadProcessId(w.HWND(handle), c.byref(pid))
            if pid.value == child.pid and user.IsWindowVisible(w.HWND(handle)):
                found.append((w.HWND(handle), thread))
            return True

        user.EnumWindows(visit, 0)
        return found and found[0]

    hwnd, thread = wait_for(child, find, 'window', 20)
    user.GetForegroundWindow.restype = w.HWND
    user.SetForegroundWindow(hwnd)
    wait_for(child, lambda: user.GetForegroundWindow() == hwnd.value, 'focus')
    check(user.SetWindowPos(hwnd, None, 100, 100, 0, 0, 1))
    time.sleep(1)

    def point(x):
        origin, rect = w.POINT(), w.RECT()
        check(user.ClientToScreen(hwnd, c.byref(origin)))
        check(user.GetClientRect(hwnd, c.byref(rect)))
        scale = user.GetDpiForWindow(hwnd)/96
        return origin.x + (rect.right if x < 0 else 0) + round(x*scale), origin.y + round(16*scale)

    def menu():
        info = ThreadInfo(c.sizeof(ThreadInfo))
        check(user.GetGUIThreadInfo(thread, c.byref(info)))
        return info.menu == hwnd.value and info.flags & 4

    def key(k, up=False):
        user.keybd_event(k, user.MapVirtualKeyW(k, 0), (2 if up else 0) | (k == 91), 0)
        time.sleep(.1)

    def press(k):
        key(k)
        key(k, True)

    def command(code):
        user.GetSystemMenu.restype = w.HMENU
        system = w.HMENU(user.GetSystemMenu(hwnd, False))
        key(18)
        try:
            press(32)
        finally:
            key(18, True)
        wait_for(child, menu, 'Alt+Space')
        label = c.create_unicode_buffer(128)
        check(user.GetMenuStringW(system, code, label, len(label), 0))
        press(ord(label.value.split('&', 1)[1][0].upper()))

    if keyboard:
        start = point(150)
        command(0xf010)  # Move. real pointer: guest
        press(39)
        press(39)
        press(13)
        wait_for(child, lambda: point(150)[0] > start[0], 'keyboard move')
        print('keyboard move', start, point(150))
        for code, zoom in ((0xf030, True), (0xf120, False)):
            command(code)
            wait_for(child, lambda: bool(user.IsZoomed(hwnd)) == zoom, 'keyboard zoom')
            time.sleep(.6)
        print('keyboard maximize and restore passed')
        command(0xf020)  # Minimize
        wait_for(child, lambda: user.IsIconic(hwnd), 'keyboard minimize')
        user.ShowWindow(hwnd, 9)
        user.SetForegroundWindow(hwnd)
        wait_for(child, lambda: not user.IsIconic(hwnd) and user.GetForegroundWindow() == hwnd.value, 'restore')
        time.sleep(.6)
        command(0xf060)  # Close
        if child.wait(10) != 0:
            raise AssertionError('keyboard close failed')
        print('keyboard minimize and close passed')
        return

    check(user.InitializeTouchInjection(1, 3))
    start = point(150)
    if (user.GetSystemMetrics(0), user.GetSystemMetrics(1), user.GetDpiForWindow(hwnd)) != (1920, 1080, 96):
        raise AssertionError('Snap Layouts walk requires the 1920x1080 SDK desktop at 96 DPI')
    gesture(start, 80, 12)
    print('touch drag', start, point(150))
    wait_for(child, lambda: point(150)[0] > start[0]+40, 'touch drag')
    gesture(point(150), steps=32)
    wait_for(child, menu, 'touch system menu')
    gesture(point(150))
    wait_for(child, lambda: not menu(), 'dismiss menu')
    print('touch menu passed')
    for zoom in (True, False):
        gesture(point(-69))
        wait_for(child, lambda: bool(user.IsZoomed(hwnd)) == zoom, 'touch zoom')
    print('touch maximize and restore passed')
    gesture(point(-115))
    wait_for(child, lambda: user.IsIconic(hwnd), 'touch minimize')
    user.ShowWindow(hwnd, 9)
    wait_for(child, lambda: not user.IsIconic(hwnd), 'restore')
    time.sleep(.5)
    print('touch minimize passed')

    # POINTER_TYPE_INFO stores the smaller pen payload in a touch-sized
    # union. The pen mask is zero, so only its common POINTER_INFO is set.
    class Pen(c.Structure):
        _fields_ = [('kind', w.DWORD), ('payload', Touch)]

    user.CreateSyntheticPointerDevice.restype = w.HANDLE
    device = w.HANDLE(user.CreateSyntheticPointerDevice(3, 1, 3))
    check(device)

    def pen(x, y, flags):
        sample = Pen(3, Touch(Pointer(3, 0, 0, flags)))
        sample.payload.pointer.pixel = w.POINT(x, y)
        check(user.InjectSyntheticPointerInput(device, c.byref(sample), 1))
        time.sleep(.05)

    try:
        for zoom in (True, False):
            x, y = point(-69)
            pen(x, y, 0x20002)  # hover
            pen(x, y, 0x10006)
            pen(x, y, 0x20006)
            pen(x, y, 0x40002)
            pen(x, y, 0x20000)
            wait_for(child, lambda: bool(user.IsZoomed(hwnd)) == zoom, 'pen zoom')
            time.sleep(.6)
        print('pen maximize and restore passed')
    finally:
        user.DestroySyntheticPointerDevice(device)

    def bounds():
        return point(0)[0], point(-1)[0]+1

    def snapped(left, right):
        a, b = bounds()
        return abs(a-left) <= 2 and abs(b-right) <= 2 and not user.IsZoomed(hwnd)

    # Drag up to reveal the shell's six layouts and return into the second
    # diagram's narrow right zone. A simple edge snap cannot give this size.
    x, y = point(150)
    contact(x, y, 0x10006)
    for i in range(1, 31):
        contact(x+(960-x)*i//30, y-(y-2)*i//30, 0x20006)
    for _ in range(20):
        contact(960, 2, 0x20006)
    for i in range(1, 16):
        contact(960-190*i//15, 2+98*i//15, 0x20006)
    for _ in range(8):
        contact(770, 100, 0x20006)
    contact(770, 100, 0x40000)
    wait_for(child, lambda: snapped(1280, 1920), 'touch Snap Layouts')
    print('touch snap right third', bounds())
    time.sleep(1)
    press(27)
    time.sleep(.7)

    key(91)  # Windows+Z
    try:
        press(90)
    finally:
        key(91, True)
    time.sleep(2)
    press(ord('1'))
    time.sleep(.5)
    press(ord('1'))
    time.sleep(1)
    print('keyboard snap', bounds())
    wait_for(child, lambda: snapped(0, 960), 'keyboard Snap Layouts')
    press(27)
    time.sleep(.7)

    # Use absolute mouse coordinates over the guest desktop.
    def move(x, y):
        user.mouse_event(0x8001, round(x*65535/1919), round(y*65535/1079), 0, 0)

    # Choose the wide left zone with the mouse.
    check(user.SetWindowPos(hwnd, None, 200, 300, 0, 0, 1))
    time.sleep(.6)
    x, y = point(150)
    move(x, y)
    time.sleep(.2)
    user.mouse_event(2, 0, 0, 0, 0)
    try:
        for i in range(1, 31):
            move(x+(960-x)*i//30, y-y*i//30)
            time.sleep(.04)
        time.sleep(1)
        for i in range(1, 16):
            move(960-180*i//15, 70*i//15)
            time.sleep(.04)
        time.sleep(.6)
    finally:
        user.mouse_event(4, 0, 0, 0, 0)
    time.sleep(1)
    print('mouse snap', bounds())
    wait_for(child, lambda: snapped(0, 1280), 'mouse Snap Layouts')
    press(27)
    time.sleep(.7)

    # Leave the snapped state and approach Maximize across the caption.
    check(user.SetWindowPos(hwnd, None, 300, 200, 850, 640, 0))
    time.sleep(.8)
    x, y = point(-69)
    region = w.RECT(x-240, y, x+240, y+224)

    def choices():
        return snap_layouts(capture_frame(hwnd, 480, 224, region, shell=True), 480)

    if user.SendMessageW(hwnd, 0x84, 0, x | (y << 16)) != 9:
        raise AssertionError('expected HTMAXBUTTON')
    move(*point(150))
    wait_for(child, lambda: not choices(), 'flyout already present')
    for i in range(11):
        move(x-100+10*i, y)
        time.sleep(.06)
    wait_for(child, choices, 'Maximize hover did not show Snap Layouts')
    # Enter the panel below the button and choose the first layout's right half.
    move(x, y+48)
    time.sleep(.2)
    move(x-84, y+60)
    time.sleep(.3)
    user.mouse_event(2, 0, 0, 0, 0)
    user.mouse_event(4, 0, 0, 0, 0)
    wait_for(child, lambda: snapped(960, 1920), 'Maximize hover layout selection')
    time.sleep(1)
    press(27)
    wait_for(child, lambda: not choices(), 'flyout dismissal')
    print('Maximize hover snap', bounds())
    gesture(point(-23))
    if child.wait(10) != 0:
        raise AssertionError('touch close failed')
    print('touch close passed')


for keyboard_walk in (True, False):
    app = subprocess.Popen([str(Path('Minesweeper.exe').resolve())])
    try:
        walk(app, keyboard_walk)
    finally:
        if app.poll() is None:
            subprocess.run(['taskkill', '/F', '/T', '/PID', str(app.pid)], check=True)
