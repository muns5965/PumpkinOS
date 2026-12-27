#!/usr/bin/env python3
"""Checks the emulator's screenshots: the launcher is in colour, and the 68K
test app looks the same as in the desktop run (320x450 app area)."""
import sys
import numpy as np
from PIL import Image

shots, pc = sys.argv[1], sys.argv[2]
ok = True

def report(good, text):
    global ok
    ok &= bool(good)
    print(("PASS: " if good else "FAIL: ") + text)

a = np.asarray(Image.open(f"{shots}/launcher.png").convert("RGB")).astype(int)
sat = (a.max(2) - a.min(2)) > 60
report(sat.mean() > 0.003, f"launcher in colour, {sat.mean():.2%} of {a.shape[1]}x{a.shape[0]} is coloured")

ref = np.asarray(Image.open(pc).convert("L")).astype(int)[:450]
img = Image.open(f"{shots}/test68k.png").convert("L")
w, h = img.size
best = (999, 0, 0)
for width in {w, w * 3 // 4, int(h * 320 / 532)}:
    if width > w:
        continue
    s, x0 = width / 320, (w - width) // 2
    for y in range(0, max(1, h - int(450 * s)), 2):
        part = img.resize((320, 450), Image.BOX, (x0, y, x0 + width, y + 450 * s))
        d = np.abs(np.asarray(part).astype(int) - ref)
        best = min(best, (float(d.mean()), y, width))
ink = (ref < 128).sum()
print(f"best match: difference {best[0]:.2f}/255 at y={best[1]}, width {best[2]}, scale {best[2]/320:.3f}")
blank = float((255 - ref).mean())
report(ink > 200 and best[0] < blank * 0.4, f"68K app drawn as on the desktop (a blank screen would differ by {blank:.2f})")
if not ok:  # a rough picture for the log: 0 dark .. 9 light
    for n in ("launcher", "test68k"):
        g = np.asarray(Image.open(f"{shots}/{n}.png").convert("L").resize((40, 44), Image.BOX))
        print(n); print("\n".join("|" + "".join(str(int(v) * 10 // 256) for v in r) for r in g))
        print("average colour", np.asarray(Image.open(f"{shots}/{n}.png").convert("RGB")).reshape(-1, 3).mean(0).round())
sys.exit(0 if ok else 1)
