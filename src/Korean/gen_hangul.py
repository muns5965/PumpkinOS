#!/usr/bin/env python3
"""Makes hangul16.dat from a 16 pixel font (TrueType, such as Neo Dunggeunmo).

    gen_hangul.py NeoDunggeunmo.ttf hangul16.dat
    gen_hangul.py MGalmuri12.ttf hangul12.dat 12 ../BOOT/galmuri12

The second form: characters of 12 pixels and also the Latin letters, as a Palm
font source with the widths made even (a Palm coordinate is two pixels):
galmuri12_144.txt, and galmuri12_72.txt at half the size, because the two
densities of a Palm font share one table of positions and widths.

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

ttf, out = sys.argv[1:3]
size = int(sys.argv[3]) if sys.argv[3:] else 16
cmap = TTFont(ttf).getBestCmap()
font = ImageFont.truetype(ttf, size)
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
        d.text(((size - round(font.getlength(c))) // 2, 0), c, font=font, fill=1)
        glyphs.append(im.tobytes())
        index.append(len(glyphs))
        hangul += "\uac00" <= c <= "\ud7a3"
with open(out, "wb") as f:
    f.write(struct.pack(f">{len(index)}H", *index))
    f.write(b"".join(glyphs))
with open(os.path.join(os.path.dirname(out), "unicode.dat"), "wb") as f:
    for pair in sorted(unicode):
        f.write(struct.pack(">2H", *pair))
if sys.argv[4:]:
    ascent, descent = font.getmetrics()
    with open(sys.argv[4] + "_144.txt", "w") as f, open(sys.argv[4] + "_72.txt", "w") as low:
        f.write(f"fontType 37376\nascent {ascent}\ndescent {descent}\n\n")
        low.write(f"fontType 36864\nascent {ascent // 2}\ndescent {descent // 2}\n\n")
        for code in range(32, 256):
            c = bytes([code]).decode("cp1252", "ignore")
            if not c or ord(c) not in cmap: continue
            w = max(2, (round(font.getlength(c)) + 1) // 2 * 2)
            im = Image.new("1", (w, ascent + descent), 0)
            d = ImageDraw.Draw(im)
            d.fontmode = "1"
            d.text((0, 0), c, font=font, fill=1)
            f.write(f"GLYPH {code}\n")
            for y in range(im.height): f.write("".join("#" if im.getpixel((x, y)) else "-" for x in range(w)) + "\n")
            f.write("\n")
            low.write(f"GLYPH {code}\n")
            for y in range(0, im.height, 2):
                low.write("".join("#" if any(im.getpixel((x + i, y + j)) for i in (0, 1) for j in (0, 1)) else "-" for x in range(0, w, 2)) + "\n")
            low.write("\n")
print(len(glyphs), "glyphs,", hangul, "of them Hangul syllables")
