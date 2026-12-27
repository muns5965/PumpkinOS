#!/usr/bin/env python3
"""Checks the emulator's screenshots: the launcher is in colour, and the 68K
test app looks the same as in the desktop run (320x450 app area)."""
import sys
import numpy as np
from PIL import Image, ImageFilter

shots, pc, apps = sys.argv[1], sys.argv[2], sys.argv[3:]
ok = True

def report(good, text):
    global ok
    ok &= bool(good)
    print(("PASS: " if good else "FAIL: ") + text)

a = np.asarray(Image.open(f"{shots}/launcher.png").convert("RGB")).astype(int)
sat = (a.max(2) - a.min(2)) > 60
report(sat.mean() > 0.003, f"launcher in colour, {sat.mean():.2%} of {a.shape[1]}x{a.shape[0]} is coloured")

# The strips above and below the Palm screen (320x532) stay black in every frame.
bad = 0
for n in range(1, 7):
    f = np.asarray(Image.open(f"{shots}/strip{n}.png").convert("L"))
    pad = (f.shape[0] - f.shape[1] * 532 // 320) // 2 - 4
    bad += int(f[8:pad].max() > 8 or f[-pad:-60].max() > 8)
report(bad == 0, f"strips around the screen are black, {bad} of 6 frames are not")

# Both sides are blurred by a pixel: the phone's 3.375x scale does not line up
# with the desktop's pixels. The score is the correlation of the two pictures.
def soft(img):
    v = 255 - np.asarray(img.filter(ImageFilter.GaussianBlur(1.2))).astype(float)
    return v - v.mean()

for app in apps:
    ref = soft(Image.open(f"{pc}/{app}.png").convert("L").crop((0, 0, 320, 450)))
    img = Image.open(f"{shots}/{app}.png").convert("L")
    w, h = img.size
    s = w / 320
    best = (-1.0, 0)
    for y in range(0, max(1, h - int(450 * s))):
        v = soft(img.resize((320, 450), Image.BOX, (0, y, w, y + 450 * s)))
        n = np.sqrt((v * v).sum() * (ref * ref).sum())
        best = max(best, (float((v * ref).sum() / n) if n else 0.0, y))
    report(best[0] > 0.9, f"{app} drawn as on the desktop: match {best[0]:.1%} at y={best[1]}, scale {s:.3f}")
if not ok:  # a rough picture for the log: 0 dark .. 9 light
    for n in ["launcher"] + apps:
        g = np.asarray(Image.open(f"{shots}/{n}.png").convert("L").resize((40, 44), Image.BOX))
        print(n); print("\n".join("|" + "".join(str(int(v) * 10 // 256) for v in r) for r in g))
        print("average colour", np.asarray(Image.open(f"{shots}/{n}.png").convert("RGB")).reshape(-1, 3).mean(0).round())
sys.exit(0 if ok else 1)
