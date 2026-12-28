#!/usr/bin/env python3
"""Makes hangul20.dat from hangul20.bdf (Pumpkin Hangul 20, for the large fonts).

    gen_hangul20.py hangul20.bdf hangul20.dat

Only needed to change the font; the result is in the repository.
Format: the 2350 syllables of KS X 1001 in CP949 order (lead bytes 0xB0-0xC8,
trail bytes 0xA1-0xFE), 20 rows each, 3 bytes per row, the leftmost pixel in
the highest bit. The licence is licenses/PumpkinHangul20-OFL.txt.
"""
import sys

glyphs, code, rows = {}, None, None
for line in open(sys.argv[1]):
    line = line.strip()
    if line.startswith("ENCODING "): code = int(line.split()[1])
    elif line == "BITMAP": rows = []
    elif line == "ENDCHAR":
        if len(rows) != 20: sys.exit(f"U+{code:04X} does not have 20 rows")
        glyphs[chr(code)] = b"".join(bytes.fromhex(r) for r in rows)
        rows = None
    elif rows is not None: rows.append(line)
chars = [bytes([lead, trail]).decode("cp949") for lead in range(0xB0, 0xC9) for trail in range(0xA1, 0xFF)]
with open(sys.argv[2], "wb") as f:
    for c in chars:
        f.write(glyphs[c])
print(len(chars), "syllables")
