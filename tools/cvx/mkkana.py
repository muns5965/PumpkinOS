#!/usr/bin/env python3
"""Writes kana.h: the hiragana and katakana of CP949 (0xAAA1.., 0xABA1..), which
the Korean fonts have no shapes for, from PumpkinOS's Japanese font (GPL, in
src/Japanese). Run from this directory: python3 mkkana.py > kana.h"""
import re

def glyphs(number, codes):
    text = open('../../src/Japanese/fontv1_%d.txt' % number).read()
    found = {int(n): rows.split() for n, rows in
             re.findall(r'GLYPH (\d+)\n((?:[-#]+\n)+)', text)}
    out = []
    for code in codes:
        rows = found[code]
        assert len(rows) == 11 and all('#' not in r[8:] for r in rows)
        out.append([sum(0x80 >> i for i, c in enumerate(r[:8]) if c == '#') for r in rows])
    return out

# second bytes of Shift-JIS: both sets are in the order CP949 has them
hiragana = glyphs(10005, range(0x9f, 0xf2))
katakana = glyphs(10006, [c for c in range(0x40, 0x97) if c != 0x7f])
assert len(hiragana) == 83 and len(katakana) == 86
print('/* made by mkkana.py: do not edit */')
print('#define HIRAGANA %d\n#define KATAKANA %d' % (len(hiragana), len(katakana)))
print('static const unsigned char kana[HIRAGANA + KATAKANA][11] = {')
for rows in hiragana + katakana:
    print('  {' + ','.join('0x%02x' % r for r in rows) + '},')
print('};')
