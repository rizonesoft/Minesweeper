"""A key of tools/measure_input.py arrives with the keys beside it that the tool says are down. GitHub runs this on Windows alone."""
import os
import shutil
import subprocess
import sys
import unittest
from pathlib import Path

# A window of another thread that nobody sees. It says of each key whether Shift is down for it.
KEYS = """
import ctypes as ct, sys, threading
from ctypes import wintypes as w
sys.path.insert(0, sys.argv[1])
from measure_input import press_key
user, kernel = ct.WinDLL("user32"), ct.WinDLL("kernel32")
user.CreateWindowExW.restype = kernel.GetModuleHandleW.restype = w.HANDLE
user.DefWindowProcW.argtypes, user.DefWindowProcW.restype = [w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t], ct.c_ssize_t
user.GetKeyState.restype = ct.c_short
Answer = ct.WINFUNCTYPE(ct.c_ssize_t, w.HWND, w.UINT, ct.c_size_t, ct.c_ssize_t)

class Class(ct.Structure):
    _fields_ = [("style", w.UINT), ("answer", Answer), ("more", ct.c_int*2), ("program", w.HANDLE), ("looks", w.HANDLE*3),
                ("menu", w.LPCWSTR), ("name", w.LPCWSTR)]

seen, there, made = [], threading.Event(), []

@Answer
def answer(window, message, wide, long):
    if message == 0x100:
        seen.append((wide, user.GetKeyState(0x10) < 0))
        return 0
    return user.DefWindowProcW(window, message, wide, long)

def other():
    kind = Class(answer=answer, program=kernel.GetModuleHandleW(None), name="keys")
    user.RegisterClassW(ct.byref(kind))
    made.append(w.HWND(user.CreateWindowExW(0, "keys", None, 0, 0, 0, 0, 0, w.HWND(-3), None, w.HANDLE(kind.program), None)))
    there.set()
    message = w.MSG()
    while user.GetMessageW(ct.byref(message), None, 0, 0) > 0:
        user.DispatchMessageW(ct.byref(message))

threading.Thread(target=other, daemon=True).start()
there.wait(20)
for held in ((), (0x10,), (), (0x10,), (0x10,), ()):
    press_key(made[0], 0x50, held)
print(seen == [(0x50, down) for down in (False, True, False, True, True, False)], seen)
"""


class Keyboard(unittest.TestCase):
    def test_a_key_arrives_with_the_keys_that_are_said_to_be_down(self):
        """With the keyboard given back before the key is sent, the window has the one of the person at the machine."""
        python = [sys.executable] if os.name == "nt" else [shutil.which("py.exe") or "/mnt/c/Windows/py.exe", "-3"]
        if not Path(python[0]).is_file():
            self.skipTest("only Windows has this keyboard")
        tools = str(Path(__file__).resolve().parents[1] / "tools")
        if os.name != "nt":
            tools = subprocess.check_output(["wslpath", "-w", tools], text=True).strip()
        done = subprocess.run([*python, "-B", "-c", KEYS, tools], capture_output=True, text=True, timeout=60, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.assertEqual(done.stdout[:4], "True", done.stdout + done.stderr)


if __name__ == "__main__":
    unittest.main()
