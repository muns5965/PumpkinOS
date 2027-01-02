#!/usr/bin/env python3
"""Writes lunar.h from the korean_lunar_calendar package (pip install)."""
import datetime
from korean_lunar_calendar import KoreanLunarCalendar

FIRST, LAST = 1900, 2049
months = {}                    # lunar year -> [(start date, month, leap)]
cal = KoreanLunarCalendar()
day = datetime.date(FIRST, 1, 1)
while day <= datetime.date(LAST + 1, 3, 31):
    cal.setSolarDate(day.year, day.month, day.day)
    iso = cal.LunarIsoFormat().split()
    y, m, d = map(int, iso[0].split('-'))
    if d == 1:
        months.setdefault(y, []).append((day, m, len(iso) > 1))
    day += datetime.timedelta(1)

rows = []
for y in range(FIRST, LAST + 1):
    own = months[y]
    ends = [x[0] for x in own[1:]] + [months[y + 1][0][0]]
    bits = sum(1 << i for i, (x, e) in enumerate(zip(own, ends)) if (e - x[0]).days == 30)
    leap = next((m for _, m, is_leap in own if is_leap), 0)
    start = (own[0][0] - datetime.date(y, 1, 1)).days
    rows.append('  { %d, 0x%04x, %d },' % (start, bits, leap))
open('lunar.h', 'w').write(
    '/* Korean lunar years %d..%d: made by mklunar.py, do not edit. */\n'
    '#define LUNAR_FIRST %d\n#define LUNAR_LAST %d\n'
    '/* day of the solar year of lunar 1/1, 30 day months, leap month */\n'
    '/* after the other constants (runtime.ld): it would push them out of reach */\n'
    '__attribute__((section(".tail.lunar")))\n'
    'static const struct { unsigned short start, bits, leap; } lunar[] = {\n%s\n};\n'
    % (FIRST, LAST, FIRST, LAST, '\n'.join(rows)))
