#include <PalmOS.h>

#include "sys.h"
#include "pumpkin.h"
#include "language.h"
#include "debug.h"

// Korean text in CP949 (EUC-KR and its extension to all 11172 syllables).
// It is chosen when the host's language is Korean, or in Preferences,
// "Formats", "Korea". ASCII keeps the Palm fonts.
//
// The fonts are Neo Dunggeunmo and, for galmuri12Font, MGalmuri12, converted
// by gen_hangul.py. For the 2350 syllables of KS X 1001, largeFont uses
// Pumpkin Hangul 24, made from Neo Dunggeunmo (gen_hangul24.py), and
// largeBoldFont uses Pumpkin Hangul 20, made from MGalmuri15
// (gen_hangul20.py). Everything else in them is Neo Dunggeunmo. The licences
// are licenses/NeoDunggeunmo-OFL.txt, licenses/MGalmuri-OFL.txt,
// licenses/PumpkinHangul20-OFL.txt and licenses/PumpkinHangul24-OFL.txt.

// This is part of libpumpkin and not a language module in a PRC, so that
// nothing has to be installed or loaded for it. The tables, see gen_hangul.py:
__asm__(
  ".pushsection .rodata\n"
  ".balign 16\n"
  ".globl korean_hangul16\n"
  ".hidden korean_hangul16\n"
  "korean_hangul16: .incbin \"" KOREAN_DIR "/hangul16.dat\"\n"
  ".balign 16\n"
  ".globl korean_hangul12\n"
  ".hidden korean_hangul12\n"
  "korean_hangul12: .incbin \"" KOREAN_DIR "/hangul12.dat\"\n"
  ".globl korean_hangul20\n"
  ".hidden korean_hangul20\n"
  "korean_hangul20: .incbin \"" KOREAN_DIR "/hangul20.dat\"\n"
  ".globl korean_hangul24\n"
  ".hidden korean_hangul24\n"
  "korean_hangul24: .incbin \"" KOREAN_DIR "/hangul24.dat\"\n"
  ".globl korean_unicode\n"
  ".hidden korean_unicode\n"
  "korean_unicode: .incbin \"" KOREAN_DIR "/unicode.dat\"\n"
  ".globl korean_unicode_end\n"
  ".hidden korean_unicode_end\n"
  "korean_unicode_end: .byte 0\n"
  ".popsection\n"
);
extern const UInt8 korean_hangul16[];
extern const UInt8 korean_hangul12[];
extern const UInt8 korean_hangul20[];
extern const UInt8 korean_hangul24[];
extern const UInt8 korean_unicode[];
extern const UInt8 korean_unicode_end[];

#define FIRST_LEAD   0x81
#define LAST_LEAD    0xFE
#define FIRST_TRAIL  0x41
#define LAST_TRAIL   0xFE
#define NUM_LEADS    (LAST_LEAD - FIRST_LEAD + 1)
#define NUM_TRAILS   (LAST_TRAIL - FIRST_TRAIL + 1)

#define GLYPH_SIZE   16
#define NOT_IN_FONT  0xFFFF

// Pumpkin Hangul 20 and 24: the side of a syllable in double density pixels,
// three bytes a row
#define LARGE_FIRST_LEAD   0xB0
#define LARGE_LAST_LEAD    0xC8
#define LARGE_FIRST_TRAIL  0xA1

#define NUM_STYLES   9
#define FIRST_MONO   4  // the monospaced fonts of Options, Font
#define STYLE_SMALL  4  // 6x10: too low for a syllable, which is made smaller
#define STYLE_12     8  // MGalmuri12, characters of 12 x 14 pixels

typedef struct {
  const UInt8 *unicode;
  UInt32 numUnicode;
  struct {
    const UInt8 *index;
    const UInt8 *glyphs;
  } set[2]; // 16 and 12 pixels
  // one font for each text style and lead byte, made when first drawn
  FontTypeV2 *f[NUM_STYLES][NUM_LEADS];
} korean_t;

static int fontStyle(FontID font) {
  switch ((int)font) {
    case stdFont:       return 0;
    case boldFont:      return 1;
    case largeFont:     return 2;
    case largeBoldFont: return 3;
    case mono6x10Font:  return STYLE_SMALL;
    case mono8x14Font:  return 5;
    case mono16x16Font: return 6;
    case mono8x16Font:  return 7;
    case galmuri12Font: return STYLE_12;
  }
  return -1;
}

static UInt16 glyphIndex(korean_t *korean, int set, UInt8 lead, UInt8 trail) {
  const UInt8 *p;

  if (lead < FIRST_LEAD || lead > LAST_LEAD || trail < FIRST_TRAIL || trail > LAST_TRAIL) return 0;
  p = &korean->set[set].index[((lead - FIRST_LEAD) * NUM_TRAILS + trail - FIRST_TRAIL) * 2];
  return (p[0] << 8) | p[1];
}

static UInt16 glyphRow(korean_t *korean, int set, UInt16 glyph, int row) {
  const UInt8 *p;

  if (glyph == 0) return 0;
  // a character the font does not have (most Hanja): an empty box
  if (glyph == NOT_IN_FONT && set) return row == 1 || row == 11 ? 0x7FE0 : (row > 1 && row < 11 ? 0x4020 : 0);
  if (glyph == NOT_IN_FONT) return row == 1 || row == 13 ? 0x3FFC : (row > 1 && row < 13 ? 0x2004 : 0);
  p = &korean->set[set].glyphs[((glyph - 1) * GLYPH_SIZE + row) * 2];
  return (p[0] << 8) | p[1];
}

// The 20 or 24 pixel syllable, or NULL if that font does not have the character
static const UInt8 *largeGlyph(int size, UInt8 lead, UInt8 trail) {
  const UInt8 *glyphs = size == 24 ? korean_hangul24 : korean_hangul20;

  if (lead < LARGE_FIRST_LEAD || lead > LARGE_LAST_LEAD || trail < LARGE_FIRST_TRAIL || trail > LAST_TRAIL) return NULL;
  return &glyphs[((lead - LARGE_FIRST_LEAD) * (LAST_TRAIL - LARGE_FIRST_TRAIL + 1) + trail - LARGE_FIRST_TRAIL) * size * 3];
}

// A syllable uses the rows 0 to 13. For the 6x10 font: 14 rows to 10 and 16
// columns to 12, the width of two letters
static UInt16 smallRow(korean_t *korean, int set, UInt16 glyph, int row) {
  UInt16 bits = 0, out = 0;
  int i;

  if (row >= 10) return 0;
  for (i = (row * 14 + 9) / 10; i < ((row + 1) * 14 + 9) / 10; i++) bits |= glyphRow(korean, set, glyph, i);
  for (i = 0; i < GLYPH_SIZE; i++) {
    if (bits & (0x8000 >> i)) out |= 0x8000 >> (i * 12 / GLYPH_SIZE);
  }
  return out;
}

static void destroyFont(FontTypeV2 *f) {
  int i;

  for (i = 0; i < 2; i++) {
    if (f->bmp && f->bmp[i]) BmpDelete(f->bmp[i]);
  }
  if (f->bmp) sys_free(f->bmp);
  if (f->densities) sys_free(f->densities);
  if (f->pitch) sys_free(f->pitch);
  if (f->column) sys_free(f->column);
  if (f->width) sys_free(f->width);
  sys_free(f);
}

// The characters with one lead byte as a Palm font whose codes are the trail
// bytes: a low density bitmap (8x8 characters) and a double density one
// (16x16), as high as the Palm font of the same style and on its baseline. In
// largeBoldFont the characters are 10x10 and 20x20, in largeFont 12x12 and
// 24x24.
static FontTypeV2 *createFont(korean_t *korean, int style, UInt8 lead) {
  FontTypeV2 *f;
  UInt8 *low, *dbl;
  UInt16 glyph, bits, next, (*getRow)(korean_t *, int, UInt16, int);
  int set = style == STYLE_12;
  Int16 ascent, height, top, lowTop, width, cell, pitch[2];
  int i, row, col, x, y;
  const UInt8 *large;
  UInt32 wide;
  Boolean isLarge = style == 2 || style == 3; // largeFont, largeBoldFont
  Boolean bold = style == 1 || style == 3;
  int size = style == 2 ? 24 : 20; // of a syllable in a large font
  FontPtr current = FntGetFontPtr();
  Err err;

  if (current->v == 1) {
    ascent = current->ascent;
    height = current->fRectHeight;
  } else {
    ascent = ((FontTypeV2 *)current)->ascent;
    height = ((FontTypeV2 *)current)->fRectHeight;
  }

  // syllables end one row below the baseline. The monospaced fonts have no
  // descent, so there they are in the middle of the line
  top = style < FIRST_MONO ? ascent * 2 - 13 : height - 7;
  lowTop = style < FIRST_MONO ? ascent - 7 : (height - 7) / 2;
  width = GLYPH_SIZE / 2;
  cell = 8; // room of one character in the low density bitmap
  getRow = glyphRow;
  if (style == STYLE_SMALL) {
    top = height - 5;
    lowTop = (height - 5) / 2;
    width = 6;
    getRow = smallRow;
  } else if (style == STYLE_12) {
    top = ascent * 2 - 12; // the rows are those of the Latin letters
    lowTop = ascent - 6;
    width = 6;
  } else if (isLarge) {
    width = cell = size / 2;
  }

  if ((f = sys_calloc(1, sizeof(FontTypeV2))) == NULL) return NULL;
  f->v = 2;
  f->fontType = 0x9200;
  f->firstChar = FIRST_TRAIL;
  f->lastChar = LAST_TRAIL;
  f->maxWidth = f->fRectWidth = width;
  f->fRectHeight = height;
  f->ascent = ascent;
  f->descent = height - ascent;
  f->version = 1;
  f->densityCount = 2;
  f->densities = sys_calloc(2, sizeof(FontDensityType));
  f->pitch = sys_calloc(2, sizeof(uint16_t));
  f->column = sys_calloc(NUM_TRAILS, sizeof(uint16_t));
  f->width = sys_calloc(NUM_TRAILS, sizeof(uint8_t));
  f->bmp = sys_calloc(2, sizeof(BitmapType *));
  if (!f->densities || !f->pitch || !f->column || !f->width || !f->bmp) {
    destroyFont(f);
    return NULL;
  }

  f->densities[0].density = kDensityLow;
  f->densities[1].density = kDensityDouble;
  // whole words in each row
  pitch[0] = (NUM_TRAILS * cell + 15) / 16 * 2;
  pitch[1] = pitch[0] * 2;
  f->pitch[0] = pitch[0];
  f->pitch[1] = pitch[1];
  f->rowWords = pitch[0] / 2;
  f->bmp[0] = BmpCreate3(pitch[0] * 8, height, 0, kDensityLow, 1, true, 0, NULL, &err);
  f->bmp[1] = BmpCreate3(pitch[1] * 8, height * 2, 0, kDensityDouble, 1, true, 0, NULL, &err);
  if (!f->bmp[0] || !f->bmp[1]) {
    destroyFont(f);
    return NULL;
  }
  low = BmpGetBits(f->bmp[0]);
  dbl = BmpGetBits(f->bmp[1]);
  sys_memset(low, 0, f->pitch[0] * height);
  sys_memset(dbl, 0, f->pitch[1] * height * 2);

  for (i = 0; i < NUM_TRAILS; i++) {
    f->column[i] = i * cell;
    f->width[i] = width;
    f->totalWidth += width;
    glyph = glyphIndex(korean, set, lead, FIRST_TRAIL + i);
    if (glyph == 0) continue;

    if (isLarge && (large = largeGlyph(size, lead, FIRST_TRAIL + i)) != NULL) {
      // the ink ends one row below the baseline. The strokes are already two
      // pixels wide, so there is no other bold
      for (row = 0; row < size; row++) {
        y = ascent * 2 - (size == 24 ? 21 : 18) + row;
        if (y < 0 || y >= height * 2) continue;
        wide = ((UInt32)large[row * 3] << 16) | (large[row * 3 + 1] << 8) | large[row * 3 + 2];
        for (col = 0; col < size; col++) {
          x = i * size + col;
          if (wide & (0x800000 >> col)) dbl[y * pitch[1] + x / 8] |= 0x80 >> (x & 7);
        }
      }
    } else {
      for (row = 0; row < GLYPH_SIZE; row++) {
        y = top + row;
        if (y < 0 || y >= height * 2) continue;
        bits = getRow(korean, set, glyph, row);
        if (bold) bits |= bits >> 1;
        for (col = 0; col < GLYPH_SIZE; col++) { // in the middle of the cell
          x = i * cell * 2 + cell - GLYPH_SIZE / 2 + col;
          if (bits & (0x8000 >> col)) dbl[y * pitch[1] + x / 8] |= 0x80 >> (x & 7);
        }
      }
    }

    for (row = 0; row < GLYPH_SIZE; row += 2) {
      y = lowTop + row / 2;
      if (y < 0 || y >= height) continue;
      bits = getRow(korean, set, glyph, row);
      next = getRow(korean, set, glyph, row + 1);
      for (col = 0; col < 8; col++) {
        x = i * cell + (cell - 8) / 2 + col;
        if (((bits | next) >> (14 - col * 2)) & 3) low[y * pitch[0] + x / 8] |= 0x80 >> (x & 7);
      }
    }
  }

  return f;
}

static UInt32 nextChar(UInt8 *s, UInt32 i, UInt32 len, UInt32 *w, void *data) {
  korean_t *korean = (korean_t *)data;

  // symbol fonts and an application's own fonts have single byte codes
  if (s[i] >= FIRST_LEAD && i + 1 < len && fontStyle(FntGetFont()) >= 0 && glyphIndex(korean, 0, s[i], s[i+1])) {
    *w = (s[i] << 8) | s[i+1];
    return 2;
  }

  *w = s[i];
  return 1;
}

static UInt8 mapChar(UInt32 w, FontType **f, void *data) {
  korean_t *korean = (korean_t *)data;
  int style, lead;

  *f = FntGetFontPtr();

  if (w > 0xFF && (style = fontStyle(FntGetFont())) >= 0) {
    lead = ((w >> 8) & 0xFF) - FIRST_LEAD;
    if (lead < 0 || lead >= NUM_LEADS) return ' ';
    if (korean->f[style][lead] == NULL) {
      korean->f[style][lead] = createFont(korean, style, lead + FIRST_LEAD);
    }
    if (korean->f[style][lead] == NULL) return ' ';
    *f = (FontType *)korean->f[style][lead];
  }

  return w & 0xFF;
}

// ASCII is handled by the caller. Accented Latin letters are not in CP949:
// their Palm codes would be taken for the first byte of a syllable.
static UInt32 fromUnicode(UInt32 cp, void *data) {
  korean_t *korean = (korean_t *)data;
  UInt32 lo = 0, hi = korean->numUnicode, mid, u;
  const UInt8 *p;

  while (lo < hi) {
    mid = (lo + hi) / 2;
    p = &korean->unicode[mid * 4];
    u = (p[0] << 8) | p[1];
    if (u == cp) return (p[2] << 8) | p[3];
    if (u < cp) lo = mid + 1; else hi = mid;
  }

  return 0;
}

static void finish(void *data) {
  korean_t *korean = (korean_t *)data;
  int i, j;

  if (korean) {
    for (i = 0; i < NUM_STYLES; i++) {
      for (j = 0; j < NUM_LEADS; j++) {
        if (korean->f[i][j]) destroyFont(korean->f[i][j]);
      }
    }
    sys_free(korean);
  }
}

Err KoreanLanguageSet(language_t *lang) {
  korean_t *korean;

  if ((korean = sys_calloc(1, sizeof(korean_t))) == NULL) return sysErrNoFreeResource;

  korean->set[0].index = korean_hangul16;
  korean->set[0].glyphs = korean_hangul16 + NUM_LEADS * NUM_TRAILS * 2;
  korean->set[1].index = korean_hangul12;
  korean->set[1].glyphs = korean_hangul12 + NUM_LEADS * NUM_TRAILS * 2;
  korean->unicode = korean_unicode;
  korean->numUnicode = (korean_unicode_end - korean_unicode) / 4;
  lang->fromUnicode = fromUnicode;
  lang->nextChar = nextChar;
  lang->mapChar = mapChar;
  lang->finish = finish;
  lang->data = korean;

  return errNone;
}
