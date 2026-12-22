"""Turns on SBC Tester's demo mode in xemu and screenshots it.

Run from the workspace root with xemu showing SBC Tester and the virtual pad up:
  pwsh -File tools/rxdk-run.ps1 -Project ports/xbox-sbctester-rxdk -Until "SBCT SCREEN main" -Keep
  python tools/xemu-control.py pad up
  python ports/xbox-sbctester-rxdk/tools/xemu-demo-shot.py [out.png]
xemu only reads the pad while its window has focus, so this focuses xemu while it presses.
"""
import ctypes, subprocess, sys, time, glob, os
u = ctypes.windll.user32
X = [sys.executable, "tools/xemu-control.py"]
out = sys.argv[1] if len(sys.argv) > 1 else "logs/sbct-demo.png"
log = max(glob.glob("logs/xbox-sbctester-rxdk-*-serial.log"), key=os.path.getmtime)
def count(): return open(log, errors="ignore").read().count("SBCT demo on")
found = []
@ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
def cb(h, _):
    n = ctypes.create_unicode_buffer(256); u.GetWindowTextW(h, n, 256)
    if n.value.startswith("xemu") and u.IsWindowVisible(h): found.append(h)
    return True
u.EnumWindows(cb, 0)
prev = u.GetForegroundWindow()
u.keybd_event(0x12, 0, 0, 0); u.SetForegroundWindow(found[0]); u.keybd_event(0x12, 0, 2, 0); time.sleep(0.5)
n0 = count()
subprocess.run(X + ["press", "A"], stdout=subprocess.DEVNULL)
t = time.time()
while count() == n0 and time.time() - t < 10: time.sleep(0.2)
ok = count() > n0
time.sleep(3)
subprocess.run(X + ["shot", out])
u.SetForegroundWindow(prev)
print("demo on" if ok else "FAIL demo did not start")
sys.exit(0 if ok else 1)
