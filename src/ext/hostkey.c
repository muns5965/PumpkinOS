// Part of the additions to PumpkinOS that are kept apart from the original
// sources, so that changes of the original merge with little work.
// Text typed on a host keyboard.
#include <PalmOS.h>

#include "sys.h"
#include "pwindow.h"
#include "pumpkin.h"
#include "language.h"
#include "debug.h"
#include "hostkey.h"

#define PALMOS_MODULE "Event"

void hostTypedReset(host_typing_t *t) {
  t->typedMissing = 0;
  t->typedCount = 0;
}

// Notes a key from the host. Returns false if the application must not get it.
Boolean hostTypedKey(host_typing_t *t, int key) {
  Boolean missing;

  if (key & WINDOW_KEY_CHAR) {
    missing = pumpkin_from_unicode(key & WINDOW_KEY_CHAR_MASK) == 0;
    t->typedMissing = (t->typedMissing << 1) | (missing ? 1 : 0);
    if (t->typedCount < 32) t->typedCount++;
    if (missing) {
      language_t *lang = LanguageGet();
      UInt32 cp = key & WINDOW_KEY_CHAR_MASK;
      char buf[128];
      debug(DEBUG_INFO, PALMOS_MODULE, "no character for U+%04X", cp);
      if (cp >= 0x3131 && cp <= 0xD7A3 && !t->typedNotice) {
        // this should not happen: say why instead of dropping it silently
        t->typedNotice = true;
        sys_snprintf(buf, sizeof(buf)-1, "U+%04X: no Korean text here (language %d, module %s)",
          cp, (int)PrefGetPreference(prefLanguage), lang ? (lang->fromUnicode ? "without this character" : "old") : "missing");
        pumpkin_notice(buf);
      }
    }
    return !missing;
  }
  if (key == '\b' && t->typedCount > 0) {
    missing = t->typedMissing & 1;
    t->typedMissing >>= 1;
    t->typedCount--;
    return !missing;
  }
  if (key != '\b') hostTypedReset(t);

  return true;
}

// Unicode to the standard Palm OS character set (Windows-1252 compatible); 0 if the
// character has no Palm equivalent.
uint8_t hostUnicodeToLatin(uint32_t cp) {
  static const struct { uint16_t u; uint8_t c; } cp1252[] = {
    { 0x20AC, 0x80 }, { 0x201A, 0x82 }, { 0x0192, 0x83 }, { 0x201E, 0x84 }, { 0x2026, 0x85 },
    { 0x2020, 0x86 }, { 0x2021, 0x87 }, { 0x02C6, 0x88 }, { 0x2030, 0x89 }, { 0x0160, 0x8A },
    { 0x2039, 0x8B }, { 0x0152, 0x8C }, { 0x017D, 0x8E }, { 0x2018, 0x91 }, { 0x2019, 0x92 },
    { 0x201C, 0x93 }, { 0x201D, 0x94 }, { 0x2022, 0x95 }, { 0x2013, 0x96 }, { 0x2014, 0x97 },
    { 0x02DC, 0x98 }, { 0x2122, 0x99 }, { 0x0161, 0x9A }, { 0x203A, 0x9B }, { 0x0153, 0x9C },
    { 0x017E, 0x9E }, { 0x0178, 0x9F }, { 0, 0 }
  };
  int i;

  if (cp >= 0xA0 && cp <= 0xFF) return (uint8_t)cp;
  for (i = 0; cp1252[i].u; i++) {
    if (cp1252[i].u == cp) return cp1252[i].c;
  }
  return 0;
}
