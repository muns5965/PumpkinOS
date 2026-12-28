// Part of the additions to PumpkinOS that are kept apart from the original
// sources, so that changes of the original merge with little work.
// Characters of one or two bytes, for the Text Manager.
#include <PalmOS.h>

#include "pumpkin.h"
#include "mbcs.h"

// Reads the character at an offset in the language's encoding and returns its
// size, 1 or 2 bytes. The text functions do not depend on the current font,
// but pumpkin_next_char() does: symbol fonts have single byte codes.
UInt16 mbTxtDecode(const Char *text, UInt32 offset, WChar *ch) {
  FontID old;
  UInt32 w, n;

  w = (UInt8)text[offset];
  n = 1;
  if (w >= 0x80 && text[offset + 1]) {
    old = FntSetFont(stdFont);
    n = pumpkin_next_char((UInt8 *)text, offset, offset + 2, &w);
    FntSetFont(old);
    if (n != 2 || w > 0xFFFF) {
      w = (UInt8)text[offset];
      n = 1;
    }
  }
  if (ch) *ch = w;

  return n;
}

// The start of the character that has the byte at offset. A byte below 0x80
// is always the end of a character, so the search starts after the last one.
UInt32 mbTxtCharStart(const Char *text, UInt32 offset) {
  UInt32 i, n;

  for (i = offset; i > 0 && (text[i - 1] & 0x80); i--);
  for (;;) {
    n = mbTxtDecode(text, i, NULL);
    if (i + n > offset) return i;
    i += n;
  }
}

Boolean mbTxtIsDouble(WChar ch) {
  Char s[3];

  if (ch <= 0xFF) return false;
  s[0] = ch >> 8;
  s[1] = ch & 0xFF;
  s[2] = 0;
  return mbTxtDecode(s, 0, NULL) == 2;
}
