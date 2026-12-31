#!/usr/bin/env python3
"""The pictures inside the ImgLib test application, written to out/."""
import os
from PIL import Image

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
os.makedirs(out, exist_ok=True)
# taller than one strip of a draw: magenta, the last 36 rows cyan
tall = Image.new("RGB", (40, 100), (255, 0, 255))
tall.paste((0, 255, 255), (0, 64, 40, 100))
tall.save(f"{out}/img_tall.bmp")
# wider than asked for: made 40 x 10
Image.new("RGB", (80, 20), (255, 255, 0)).save(f"{out}/img_wide.bmp")
# only the decoders of Android read this one
Image.new("RGB", (32, 32), (0, 255, 0)).save(f"{out}/img_png.png")
