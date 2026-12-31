#!/usr/bin/env python3
"""Checks a screenshot of the ImgLib test application: each picture covers the
area it should.  check_image.py shot.png [android]"""
import sys
import numpy as np
from PIL import Image

a = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(int)
scale = (a.shape[1] / 320) ** 2  # picture pixels are dots of a 320 wide screen
android = sys.argv[2:] == ["android"]
ok = True
for name, colour, area in (("tall, upper strip", (255, 0, 255), 40 * 64), ("tall, lower strip", (0, 255, 255), 40 * 36),
                           ("wide, made smaller", (255, 255, 0), 40 * 10), ("png", (0, 255, 0), 32 * 32 if android else 0)):
    got = (np.abs(a - colour).max(2) < 40).sum() / scale
    good = abs(got - area) <= area * 0.1
    ok &= bool(good)
    print(("PASS" if good else "FAIL") + f": {name}, {got:.0f} of {area} pixels")
sys.exit(0 if ok else 1)
