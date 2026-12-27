#!/usr/bin/env python3
"""Makes hangul16.dat from a 16 pixel font (TrueType, such as Neo Dunggeunmo).

    gen_hangul.py font.ttf hangul16.dat

Only needed to change the font; the result is in the repository.
Format, big endian: 126 x 190 words indexed by the CP949 lead byte (0x81-0xFE)
and trail byte (0x41-0xFE): 0 = no such character, 0xFFFF = in CP949 but not
in the font, n = glyph n, from 1. Then the glyphs: 16 words each, one per row.
Also makes unicode.dat: Unicode and CP949 code of each character, two words,
sorted by the first.
"""
import os, struct, sys
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ttf, out = sys.argv[1:]
cmap = TTFont(ttf).getBestCmap()
font = ImageFont.truetype(ttf, 16)
index, glyphs, hangul, unicode = [], [], 0, []
for lead in range(0x81, 0xFF):
    for trail in range(0x41, 0xFF):
        try:
            c = bytes([lead, trail]).decode("cp949")
        except UnicodeDecodeError:
            index.append(0)
            continue
        unicode.append((ord(c), lead << 8 | trail))
        if ord(c) not in cmap:
            index.append(0xFFFF)
            continue
        im = Image.new("1", (16, 16), 0)
        d = ImageDraw.Draw(im)
        d.fontmode = "1"
        d.text(((16 - round(font.getlength(c))) // 2, 0), c, font=font, fill=1)
        glyphs.append(im.tobytes())
        index.append(len(glyphs))
        hangul += "\uac00" <= c <= "\ud7a3"
with open(out, "wb") as f:
    f.write(struct.pack(f">{len(index)}H", *index))
    f.write(b"".join(glyphs))
with open(os.path.join(os.path.dirname(out), "unicode.dat"), "wb") as f:
    for pair in sorted(unicode):
        f.write(struct.pack(">2H", *pair))
print(len(glyphs), "glyphs,", hangul, "of them Hangul syllables")
