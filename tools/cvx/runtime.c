/* Runs a CellVic application inside a Palm OS application.
 *
 * Both are 68000 code. The program is copied to the heap and relocated, and
 * each of its system call stubs (moveq #n,d0; trap #k; rts; nop) is replaced
 * by a call into cv_call() below, which does the job with Palm OS calls.
 * Only what is needed by the first program tried (a sudoku) is done.
 * Built with -mshort and without globals. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef long s32;

void *MemPtrNew(u32 size);
u16 MemPtrFree(void *p);
u32 MemPtrSize(void *p);
u16 MemSet(void *p, s32 n, u16 value_high);
u16 MemMove(void *d, const void *s, s32 n);
void *MemHandleLock(void *h);
u16 MemHandleUnlock(void *h);
void *DmGet1Resource(u32 type, u16 id);
u8 SysHandleEvent(void *event);
void EvtGetEvent(void *event, s32 timeout);
void WinDrawChars(const char *s, s16 len, s16 x, s16 y);
s16 FntCharHeight(void);
#include "cvdate.h"
#include "cvdb.h"
#include "kana.h"

typedef struct { s16 x, y, w, h; } Rect;
void WinEraseRectangle(const Rect *r, u16 corner);
void WinInvertRectangle(const Rect *r, u16 corner);
void WinDrawLine(s16 x1, s16 y1, s16 x2, s16 y2);
s16 FntCharsWidth(const char *s, s16 len);
u16 FntWordWrap(const char *s, u16 width);
u16 StrLen(const char *s);
void *FrmNewForm(u16 id, const char *title, s16 x, s16 y, s16 w, s16 h, u16 modal, u16 def, u16 help, u16 menu);
void FrmSetActiveForm(void *form);
void *WinSaveBits(const Rect *source, u16 *error);
void WinRestoreBits(void *saved, s16 x, s16 y);
void FrmDrawForm(void *form);
void FrmDeleteForm(void *form);
u16 SysAppStartup(s16 **info, void **prev, void **globals);
u16 SysAppExit(s16 *info, void *prev, void *globals);
void WinDrawBitmap(void *bitmap, s16 x, s16 y);
void WinDrawRectangle(const Rect *r, u16 corner);
u32 TimGetSeconds(void);
typedef struct { s16 second, minute, hour, day, month, year, weekday; } DateTimeType;
void TimSecondsToDateTime(u32 seconds, DateTimeType *dt);
void WinEraseLine(s16 x1, s16 y1, s16 x2, s16 y2);
void WinInvertLine(s16 x1, s16 y1, s16 x2, s16 y2);
u32 TimGetTicks(void);
u16 FtrGet(u32 creator, u16 num, u32 *value);
u8 WinGetPixel(s16 x, s16 y);
typedef struct { u8 index, r, g, b; } RGBColor;
u8 WinRGBToIndex(const RGBColor *rgb);
u8 WinSetForeColor(u16 index_high);
u16 WinSetCoordinateSystem(u16 system);
u16 SysTaskDelay(s32 ticks);
s16 PrefGetAppPreferences(u32 creator, u16 id, void *prefs, u16 *size, u16 saved_high);
void PrefSetAppPreferences(u32 creator, u16 id, s16 version, const void *prefs, u16 size, u16 saved_high);
void *DmOpenDatabaseByTypeCreator(u32 type, u32 creator, u16 mode);
u16 DmCloseDatabase(void *db);
u16 DmNumRecords(void *db);
void *DmQueryRecord(void *db, u16 index);
void *DmNewRecord(void *db, u16 *at, u32 size);
u16 DmReleaseRecord(void *db, u16 index, u16 dirty_high);
u16 DmWrite(void *record, u32 offset, const void *src, u32 size);
u16 MemHandleUnlock(void *h);
u16 DmCreateDatabase(u16 card, const char *name, u32 creator, u32 type, u16 resource_high);
extern void cvdisp(void);

#define penDownEvent 1
#define penUpEvent 2
#define keyDownEvent 4
#define commandKeyMask 0x0008
#define appStopEvent 22
#define COLORS 23
#define ENTRY 52
typedef struct { s16 type; u8 penDown, tapCount; s16 x, y; u8 data[16]; } PalmEvent;

/* CellVic event numbers (Guiall.h) */
#define PENDOWNEVENT 3
#define PENUPEVENT 4
#define FORMLOADEVENT 9
#define COMPONENTSELECTEVENT 16
#define COMPONENTPENDOWNEVENT 19
#define COMPONENTPENUPEVENT 20
#define POPUPCLOSEEVENT 29
#define APPSTOPEVENT 42
#define KEYBOARDEVENT 8
#define TIMEOUTEVENT 34
typedef struct { u32 type; u16 object; u16 data; u8 rest[8]; } CvEvent;

#define BUTTONC 1
#define POPUPTRIGGERC 2
#define PUSHBUTTONC 5
#define DBOXTRIGGERC 3
#define RADIOBUTTONC 4
#define CHECKBOXC 7
#define KEY_COPY 0x19
#define KEY_PASTE 0x16
#define CLIPMAX 1024          /* MAXCLIPBOARDSIZE of the SDK */
#define CLIPOWNER 0x4376436cUL /* CvCl */
#define FIELDEDITC 8
#define REPEATBUTTONC 9
#define SCROLLBARC 10
#define LABELC 11
#define CANVASC 12
#define TABLEC 14
#define LISTC 15
#define TEXTFIELDC 16
#define LISTSELECTEVENT 59
#define DBOXCLOSEEVENT 27
#define SCROLLBAREVENT 35
#define TABLESELECTEVENT 38
#define MENUSELECTEVENT 25
#define TABLEPENUPEVENT 93
#define GREYS 12
#define LEVELS 4                /* a form and the dialogs over it */

#define MAXCOMP 112
#define KEPT 4                  /* saved screen parts kept sharp */
#define AREAS 32                /* touch areas of the application */
#define AREATOUCHDOWNEVENT 52
#define AREATOUCHUPEVENT 53
#define AREATOUCHOUTEVENT 54
#define QUEUE 8
#define LINE 12
#define TIMERS 8
#define MISSING 64              /* different calls remembered in one run */
#define MEMO 384                /* size of the diagnostics memo */

/* CellVic APPSTATUSINFO: two blocks of the application which it wants back */
typedef struct { u32 app_id; s16 len1; u8 *blob1; s16 len2; u8 *blob2; } Status;

typedef struct {
  u16 id, popup;
  u8 type, visible, border, left, top, right, bottom;
  const char *label;
} Comp;

/* White text of a dialog's callback: it goes on a dark picture which is a
 * component, so it is drawn again whenever the components are */
typedef struct { char text[24]; s16 x, y; u8 small; } Late;

/* what is put aside while a dialog is over a form */
typedef struct {
  u16 count, selected;
  u32 handler, drawer;
  u8 *mem;
  u8 loaded, dialog;
  void *under;                  /* the screen as it was under the dialog */
  Comp comp[MAXCOMP];
  u16 picture[MAXCOMP];
  u8 *obj[MAXCOMP];
  char *copy[MAXCOMP];          /* ours, of a label given from the stack */
  Late late;
  u16 said[MAXCOMP];            /* what the labels said, see pop_level */
} Level;

typedef struct {
  u8 trampoline[12];
  u8 *image;
  const u8 *form;
  u32 handler;
  u16 count, selected, head, tail;
  u16 down;                     /* component index + 1 under the pen */
  u16 canvas;                   /* number of the picture under the pen */
  u16 laying;                   /* a whole form is being drawn */
  u16 ngrey;                    /* highlights waiting for that to finish */
  s16 grey[GREYS][4];
  u8 *window;                   /* 4 bit drawing buffer, 0 for the screen */
  u16 fill;                     /* SetPatternFill: rectangles are filled */
  u16 back, border, space;      /* and what SetPatternFill4 says with it */
  u16 window_w, window_h;
  /* Colours (CVXp: count, areas; for each picture a checksum, 0 for any, a
   * width, a height and 16 r, g, b; for each area x1 y1 x2 y2, which pixels
   * (0 white, 1 black) and r, g, b): a palette index for every picture and
   * grey, and for the one buffer they are drawn to, which of them each pixel
   * came from. seen: where the pictures were, to know parts of them. */
  const u8 *colors;
  u8 ramp[COLORS + 1][16];
  const u8 *seen[COLORS];
  u8 *cmap;
  const u8 *cmap_of;
  u16 cmap_w, cmap_h;
  u8 cls;
  u8 stopped, loaded;
  CvDb cvdb;
  struct { const u8 *buffer; void *bits; u16 sum, w, h; } kept[KEPT];
  u16 kept_next;
  struct { u32 id; s16 x1, y1, x2, y2; u8 on, suspended, depth; } area[AREAS];
  u16 area_down, areas_made;    /* area index + 1 under the pen */
  struct { u16 type, object, data, more; } queue[QUEUE];
  u16 popup;                    /* component index + 1 set by PopupSetList */
  const char *const *items;
  u16 nitems, preset;
  Comp comp[MAXCOMP];
  u16 picture[MAXCOMP];         /* picture resource of a component, or 0 */
  /* The form as the program sees it: the resource, copied, with its pointers
   * made good. Programs read and write the fields of its components. */
  u8 *mem;
  u8 *obj[MAXCOMP];
  char *copy[MAXCOMP];          /* ours, of a label given from the stack */
  u8 dialog, depth, rejected;
  u32 drawer;                   /* DBoxSetDrawCallback */
  Level *level[LEVELS];
  struct { u32 due, period; u8 active, periodic; } timer[TIMERS];
  u32 app_id;
  u8 small;                      /* FMSetFont(0): the small font */
  u8 reverse;                    /* FMSetTextAttribute: white on black */
  u8 lead;                       /* first byte of a key a program posted */
  Late late;
  const char *name;
  u16 nmissing, missing[MISSING];
  u8 lcd;                       /* the core has the registers and the clock */
  u32 lcd_tick;                 /* when the program's buffer was last shown */
  u32 tools_off;                /* SystemToolDisable: bits taken away */
} Ctx;

/* Big-endian like the 68000 and always at even addresses. (Assembling these
 * from bytes is miscompiled by gcc with -mshort: a 16 bit load comes out.) */
static u16 be16(const u8 *p) { return *(const u16 *)p; }
static u32 be32(const u8 *p) { return *(const u32 *)p; }

__attribute__((section(".mid.post"))) static void post(Ctx *c, u16 type, u16 object, u16 data) {
  u16 next = (c->tail + 1) % QUEUE;
  if (next == c->head) return;
  c->queue[c->tail].more = 0;
  c->queue[c->tail].type = type;
  c->queue[c->tail].object = object;
  c->queue[c->tail].data = data;
  c->tail = next;
}

__attribute__((section(".mid.frame"))) static void frame(s16 l, s16 t, s16 r, s16 b) {
  WinDrawLine(l, t, r, t);
  WinDrawLine(l, b, r, b);
  WinDrawLine(l, t, l, b);
  WinDrawLine(r, t, r, b);
}

static void erase(s16 l, s16 t, s16 w, s16 h) {
  Rect r = { l, t, w, h };
  WinEraseRectangle(&r, 0);
}

/* → ☜ ☞ are in CP949 but not in our fonts: their places are drawn here, as
 * wide as the text is measured, so wrapping and centring stay as they are */
static void symbol(u16 code, s16 x, s16 y, u16 w, s16 h) {
  static const u8 arrow[7] = { 0x10, 0x08, 0x04, 0xfe, 0x04, 0x08, 0x10 };
  /* 16x17 points of the doubled screen, pointing right */
  static const u16 hand[17] = {
    0x0300, 0x0280, 0x0480, 0x0480, 0x0880, 0x1100,
    0x23fe, 0xc001, 0x80fe, 0x8008, 0x8008, 0x80f0,
    0x8010, 0x8010, 0x40f0, 0x3020, 0x0fc0 };
  u16 i, k, coords;
  erase(x, y, w, h);
  if (code == 0xa1e6) {
    u16 columns = w > 8 ? 8 : w;
    s16 top = y + (h > 7 ? (h - 7) / 2 : 0), left = x + (w - columns) / 2;
    for (i = 0; i < 7; i++)
      for (k = 0; k < columns; k++)
        if (arrow[i] & (0x80 >> k)) WinDrawLine(left + k, top + i, left + k, top + i);
    return;
  }
  coords = WinSetCoordinateSystem(144);     /* double */
  x = (x << 1) + (s16)w - 8;
  y = (y << 1) + h - 9;
  for (i = 0; i < 17; i++)
    for (k = 0; k < 16; k++)
      if (hand[i] & (0x8000 >> (code == 0xa2d0 ? 15 - k : k)))  /* the other way round */
        WinDrawLine(x + k, y + i, x + k, y + i);
  WinSetCoordinateSystem(coords);
}

/* Kana of CP949, drawn the same way: place in the table, or -1 */
static int kana_at(u16 code) {
  if (code >= 0xaaa1 && code < 0xaaa1 + HIRAGANA) return code - 0xaaa1;
  if (code >= 0xaba1 && code < 0xaba1 + KATAKANA) return code - 0xaba1 + HIRAGANA;
  return -1;
}

static void kana_char(int at, s16 x, s16 y, u16 w, s16 h) {
  u16 i, k;
  erase(x, y, w, h);
  for (i = 0; i < 11 && (s16)i < h; i++)
    for (k = 0; k < 8; k++)
      if (kana[at][i] & (0x80 >> k)) WinDrawLine(x + k, y + i, x + k, y + i);
}

/* WinDrawChars for all the text of a program */
__attribute__((section(".mid.chars"))) static void chars(const char *s, s16 len, s16 x, s16 y) {
  s16 i;
  if (!s || len <= 0) return;
  WinDrawChars(s, len, x, y);
  for (i = 0; i + 1 < len; i++) {
    u8 first = (u8)s[i];
    if (first < 0x81) continue;
    {
      u16 code = (u16)first << 8 | (u8)s[i + 1];
      int at = kana_at(code);
      if (at >= 0)
        kana_char(at, x + (i ? FntCharsWidth(s, i) : 0), y, FntCharsWidth(s + i, 2), FntCharHeight());
      else if (code == 0xa1e6 || code == 0xa2d0 || code == 0xa2d1)
        symbol(code, x + (i ? FntCharsWidth(s, i) : 0), y, FntCharsWidth(s + i, 2), FntCharHeight());
    }
    i++;
  }
}

/* Font 0 of the device is a small one for figures and capitals. Ours is 3 by 5
 * dots in a space of 4, drawn here; one row of a glyph is 3 bits. Small letters
 * are shown as capitals; Korean stays in the usual font. */
static const u16 tiny[64] = {   /* from ' ' to '_' */
  000000, 022202, 055000, 057575, 036736, 051245, 025256, 022000,
  012221, 042224, 052725, 002720, 000024, 000700, 000002, 011244,
  075557, 026227, 071747, 071317, 055711, 074717, 074757, 071111,
  075757, 075717, 002020, 002024, 012421, 007070, 042124, 071202,
  075547, 025755, 065656, 034443, 065556, 074647, 074644, 034553,
  055755, 072227, 011152, 055655, 044447, 057755, 065555, 025552,
  065644, 025563, 065655, 034216, 072222, 055557, 055552, 055775,
  055255, 055222, 071247, 064446, 044211, 031113, 025000, 000007 };

static void tiny_char(u8 ch, s16 x, s16 y) {
  u16 bits, i, k;
  if (ch >= 'a' && ch <= 'z') ch -= 32;
  if (ch < ' ' || ch > '_') return;
  bits = tiny[ch - ' '];
  y += 2;                       /* on the line of the usual font */
  for (i = 0; i < 5; i++)
    for (k = 0; k < 3; k++)
      if (bits & (1 << (14 - 3 * i - k)))
        WinDrawLine(x + k, y + i, x + k, y + i);
}

static s16 width_in(const Ctx *c, const char *s, s16 len) {
  s16 i, w = 0;
  if (!c->small) return FntCharsWidth(s, len);
  for (i = 0; i < len; i++) {
    if ((u8)s[i] >= 0x81 && i + 1 < len) { w += FntCharsWidth(s + i, 2); i++; }
    else w += 4;
  }
  return w;
}

/* the program's own drawing of text, in the font it has chosen */
static void chars_plain(const Ctx *c, const char *s, s16 len, s16 x, s16 y) {
  s16 i;
  if (!c->small) { chars(s, len, x, y); return; }
  for (i = 0; i < len; i++) {
    if ((u8)s[i] >= 0x81 && i + 1 < len) {
      chars(s + i, 2, x, y);
      x += FntCharsWidth(s + i, 2);
      i++;
    } else {
      tiny_char((u8)s[i], x, y);
      x += 4;
    }
  }
}

static void chars_in(const Ctx *c, const char *s, s16 len, s16 x, s16 y) {
  Rect r;
  if (!c->reverse) { chars_plain(c, s, len, x, y); return; }
  r.x = x;
  r.y = c->small ? y + 1 : y;
  r.w = width_in(c, s, len);
  r.h = c->small ? 7 : FntCharHeight();
  WinEraseRectangle(&r, 0);
  chars_plain(c, s, len, x, y);
  WinInvertRectangle(&r, 0);
}

/* As much of a string as fits in a width, with ".." after it when asked for;
 * *rest is where it was cut. 1 when it was. */
static int cut(const Ctx *c, const char *s, s16 width, char *out, const char **rest, int dots) {
  s16 len, n = 0, step, room = width;
  if (!s || !out) return 0;
  len = StrLen(s);
  if (width_in(c, s, len) <= width) {
    MemMove(out, s, len + 1);
    if (rest) *rest = s + len;
    return 0;
  }
  if (dots) room -= width_in(c, "..", 2);
  while (n < len) {
    step = (u8)s[n] >= 0x81 && n + 1 < len ? 2 : 1;
    if (width_in(c, s, n + step) > room || s[n] == '\n') break;
    n += step;
  }
  if (n) MemMove(out, s, n);
  if (dots) { out[n] = '.'; out[n + 1] = '.'; out[n + 2] = 0; }
  else out[n] = 0;
  if (rest) *rest = s + n;
  return 1;
}

__attribute__((section(".mid.text"))) static void text(const char *s, s16 left, s16 right, s16 y, int centre) {
  s16 len, w;
  if (!s || !*s) return;
  len = StrLen(s);
  w = FntCharsWidth(s, len);
  chars(s, len, centre && w < right - left ? left + (right - left - w) / 2 : left, y);
}

static void invert_inside(const Comp *p) {
  Rect r = { p->left + 1, p->top + 1, p->right - p->left - 1, p->bottom - p->top - 1 };
  WinInvertRectangle(&r, 0);
}

static int is_cell(const Comp *p) { return p->type == PUSHBUTTONC; }

static void put_rec(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 stride, int invert);
static void put_greys4(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 style);
static u8 mix(u8 old, u8 v, u16 style);
static u8 dot2(const u8 *src, u32 n);

/* A picture resource: width and height at 8 and 10, from byte 24 on one bit a
 * pixel, rows following each other as in PutRec. It is centred on the component. */
static u32 mul(u16 a, u16 b);

static int grey_picture(const u8 *f) {
  const char *m = "CellVic99b";
  u16 i;
  for (i = 0; i < 10; i++)
    if (f[24 + i] != (u8)m[i]) return 0;
  return 1;
}

/* CellVic greys: 0 white ... 15 black */
static u16 grey_index(u8 level) {
  RGBColor rgb;
  rgb.index = 0;
  rgb.r = rgb.g = rgb.b = (u8)(255 - level * 17);
  return (u16)(WinRGBToIndex(&rgb) << 8);
}

static int put_picture(const Comp *p, u16 id) {
  void *handle = id ? DmGet1Resource(0x43565862UL /* CVXb */, id) : 0;
  const u8 *f;
  u16 w, h;
  if (!handle) return 0;
  f = MemHandleLock(handle);
  w = be16(f + 8);
  h = be16(f + 10);
  /* 16 greys: "CellVic99b" at 24, then 4 bits a pixel from byte 38, rows not
   * padded; 15 is black */
  if (w && w <= 160 && h && h <= 160 && MemPtrSize((void *)f) >= 38 &&
      grey_picture(f) &&
      mul(w, h) <= (u32)(MemPtrSize((void *)f) - 38) << 1) {
    s16 x0 = p->left + (s16)(p->right - p->left + 1 - w) / 2;
    s16 y0 = p->top + (s16)(p->bottom - p->top + 1 - h) / 2;
    u16 x, y, n = 0, shade[16];
    u8 old = 0, now = 0, started = 0;
    for (x = 1; x < 16; x++) shade[x] = grey_index((u8)x);
    for (y = 0; y < h; y++) {
      u16 from = 0;
      u8 run = 0;
      for (x = 0; x <= w; x++) {
        u8 v = 0;
        if (x < w) {
          v = f[38 + (n >> 1)];
          v = (n & 1) ? v & 15 : v >> 4;
          n++;
        }
        if (v == run) continue;
        if (run) {              /* a line for each run of one grey */
          if (run != now) {
            u8 prev = WinSetForeColor(shade[run]);
            if (!started) old = prev;
            started = 1;
            now = run;
          }
          WinDrawLine(x0 + from, y0 + y, x0 + x - 1, y0 + y);
        }
        run = v;
        from = x;
      }
    }
    if (started) WinSetForeColor((u16)old << 8);
    MemHandleUnlock(handle);
    return 1;
  }
  if (!w || w > 160 || !h || h > 160 ||
      (u32)w * h > (u32)(MemPtrSize((void *)f) - 24) << 3) {
    MemHandleUnlock(handle);
    return 0;
  }
  put_rec(f + 24, p->left + (s16)(p->right - p->left + 1 - w) / 2,
          p->top + (s16)(p->bottom - p->top + 1 - h) / 2, w, h, w, 0);
  MemHandleUnlock(handle);
  return 1;
}

static void dot_row(s16 l, s16 r, s16 y) {
  s16 x;
  for (x = l; x <= r; x += 2) WinDrawLine(x, y, x, y);
}

/* BorderStyle of a component: 1 dotted, 2 rounded, 3 both */
static void border(u8 style, s16 l, s16 t, s16 r, s16 b) {
  s16 in = style >= 2 ? 2 : 0;
  if (style == 1 || style == 3) {
    s16 y;
    dot_row(l + in, r - in, t);
    dot_row(l + in, r - in, b);
    for (y = t + in; y <= b - in; y += 2) {
      WinDrawLine(l, y, l, y);
      WinDrawLine(r, y, r, y);
    }
  } else if (style == 2) {
    WinDrawLine(l + 2, t, r - 2, t);
    WinDrawLine(l + 2, b, r - 2, b);
    WinDrawLine(l, t + 2, l, b - 2);
    WinDrawLine(r, t + 2, r, b - 2);
  } else {
    frame(l, t, r, b);
    return;
  }
  if (in) {             /* the corners */
    WinDrawLine(l + 1, t + 1, l + 1, t + 1);
    WinDrawLine(r - 1, t + 1, r - 1, t + 1);
    WinDrawLine(l + 1, b - 1, l + 1, b - 1);
    WinDrawLine(r - 1, b - 1, r - 1, b - 1);
  }
}

/* text in a region: 0 left, 1 centre, 2 right; what does not fit is cut off */
static void aligned(const char *t, s16 l, s16 top, s16 r, u16 align) {
  s16 len, w;
  if (!t || !*t) return;
  len = StrLen(t);
  while (len > 0 && (w = FntCharsWidth(t, len)) > r - l + 1) len--;
  if (len <= 0) return;
  if (align == 1) l += (r - l + 1 - w) / 2;
  else if (align == 2) l = r + 1 - w;
  chars(t, len, l, top);
}

static s16 width_of(const u8 *o, u16 col) { return o[26 + col]; }
static u16 table_rows(const u8 *o) { return be16(o + 16); }
static u16 table_cols(const u8 *o) {
  u16 n = be16(o + 22);
  return n > 10 ? 10 : n;
}

static void cell_region(const u8 *o, u16 row, u16 col, u8 *r) {
  s16 x = o[2], y = o[3] + (s16)(row - be16(o + 18)) * o[36];
  u16 k;
  for (k = 0; k < col; k++) x += width_of(o, k);
  r[0] = (u8)x;
  r[1] = (u8)y;
  r[2] = (u8)(x + width_of(o, col) - 1);
  r[3] = (u8)(y + o[36] - 1);
}

typedef void (*TableDrawer)(u8 *table, u32 row, u32 col, u8 *region);

/* the program draws the cells itself */
static void draw_table(u8 *o) {
  u16 i, row, col, rows = table_rows(o), cols = table_cols(o);
  TableDrawer fn = (TableDrawer)be32(o + 40);
  u8 r[4];
  if (!fn || !o[36]) return;
  for (i = 0; i < rows && i < 32; i++) {
    row = be16(o + 18) + i;
    for (col = 0; col < cols; col++) {
      cell_region(o, row, col, r);
      if (r[1] > 159) return;
      fn(o, row, col, r);
    }
  }
}

/* data: Start, End, TotalRows, PageScrollSize from 18 on */
static u32 mul(u16 a, u16 b);

static void draw_scrollbar(const u8 *o) {
  s16 l = o[2], t = o[3], r = o[4], b = o[5], mid = (l + r) / 2, i;
  u16 start = be16(o + 18), total = be16(o + 22), page = be16(o + 24);
  frame(l, t, r, b);
  for (i = 0; i < 3; i++) {
    WinDrawLine(mid - i, t + 2 + i, mid + i, t + 2 + i);
    WinDrawLine(mid - i, b - 2 - i, mid + i, b - 2 - i);
  }
  if (total > page && page && b - t > 20) {
    s16 room = b - t - 13, at = 0, size = 0;
    u32 part = 0, whole = total;
    /* no 32 bit division: counted up */
    for (part = 0; part + whole <= mul(start, room); part += whole) at++;
    for (part = 0; part + whole <= mul(page, room); part += whole) size++;
    if (size < 4) size = 4;
    if (at + size > room) at = room - size;
    for (i = l + 2; i <= r - 2; i++) WinDrawLine(i, t + 7 + at, i, t + 6 + at + size);
  }
}

/* Arrow buttons whose picture is one of the system's (DEFBMP_... in the SDK),
 * which the application does not carry: a triangle, framed for 147 and 148. */
static int system_arrow(const Comp *p, u16 id) {
  s16 w = p->right - p->left + 1, h = p->bottom - p->top + 1;
  s16 cx = p->left + w / 2, cy = p->top + h / 2, i;
  s16 n = (w < h ? w : h) / 2 - 2;
  int dir;
  if (id == 100 || id == 120 || id == 138 || id == 147) dir = 0;        /* left */
  else if (id == 101 || id == 121 || id == 139 || id == 148) dir = 1;   /* right */
  else if (id == 102 || id == 141) dir = 2;                             /* up */
  else if (id == 103 || id == 142) dir = 3;                             /* down */
  else return 0;
  if (n < 2) n = 2;
  for (i = 0; i <= n; i++) {    /* from the tip to the base */
    s16 at = i - n / 2;
    if (dir == 0) WinDrawLine(cx + at, cy - i, cx + at, cy + i);
    else if (dir == 1) WinDrawLine(cx - at, cy - i, cx - at, cy + i);
    else if (dir == 2) WinDrawLine(cx - i, cy + at, cx + i, cy + at);
    else WinDrawLine(cx - i, cy - at, cx + i, cy - at);
  }
  if (id == 147 || id == 148) frame(p->left, p->top, p->right, p->bottom);
  return 1;
}

static void draw(Ctx *c, u16 i);

/* A text field (buffer at 16) shows the whole lines which fit in it. The bar
 * which names it (at 16 of the bar) counts the lines and says which is first. */
__attribute__((section(".mid.textfield"))) static void textfield(Ctx *c, u16 i) {
  const Comp *p = &c->comp[i];
  u8 *o = c->obj[i], *bar = 0;
  const char *text = (const char *)be32(o + 16), *t;
  u16 k, n, len, total = 0, shown = 1, at = 0, width = (u16)(p->right - p->left + 1);
  s16 ly, first = 0;
  for (ly = p->top + 11; ly + 9 <= p->bottom; ly += 11) shown++;
  for (t = text; t && *t && (n = FntWordWrap(t, width)) != 0; t += n) total++;
  o[23] = (u8)shown;                    /* VisibleLines, NumberOfLines */
  *(u16 *)(o + 24) = total;
  for (k = 0; k < c->count; k++)
    if (c->comp[k].type == SCROLLBARC && be16(c->obj[k] + 16) == p->id) break;
  if (k < c->count) {
    bar = c->obj[k];
    first = (s16)be16(bar + 18);
    if (first > (s16)(total - shown)) first = total - shown;
    if (first < 0) first = 0;
    *(u16 *)(bar + 18) = first;
    *(u16 *)(bar + 20) = first + shown - 1;
    *(u16 *)(bar + 22) = total;
    *(u16 *)(bar + 24) = shown;
  }
  for (t = text, ly = p->top; t && *t && at < first + shown &&
       (n = FntWordWrap(t, width)) != 0; t += n, at++) {
    if (at < first) continue;
    len = n;
    while (len && t[len - 1] == '\n') len--;
    chars(t, len, p->left, ly);
    ly += 11;
  }
  if (bar) draw(c, k);
}

static void draw(Ctx *c, u16 i) {
  Comp *p = &c->comp[i];
  u8 *o = c->obj[i];
  s16 y, h;
  int named;
  if (!o || !o[8] || p->type == 0) return;
  y = p->top + (p->bottom - p->top + 1 - 11) / 2;
  h = p->bottom - p->top + 1;
  /* a tick box stands at the top of its region and leaves the rest of it: the
   * line under the title of the five-in-a-row game runs through there */
  if (p->type == CHECKBOXC || p->type == RADIOBUTTONC) {
    y = p->top;
    if (h > 11) h = 11;
  }
  if (!(c->laying && p->type == LABELC))
    erase(p->left, p->top, p->right - p->left + 1, h);
  if (p->type == BUTTONC || p->type == PUSHBUTTONC || p->type == REPEATBUTTONC)
    c->picture[i] = be16(o + 24);       /* programs write a new one there */
  if (put_picture(p, c->picture[i]) ||
      ((p->type == BUTTONC || p->type == REPEATBUTTONC) &&
       system_arrow(p, c->picture[i]))) {
    if (i + 1 == c->selected || (p->type == PUSHBUTTONC && o[10])) invert_inside(p);
    return;
  }
  if (p->type == LABELC) {      /* at 20: left, centred or right */
    u16 align = be16(o + 20);
    if (p->label && *p->label && align && align <= 2 &&
        FntCharsWidth(p->label, StrLen(p->label)) <= p->right - p->left + 1)
      aligned(p->label, p->left, p->top + 1, p->right, align);
    else
      text(p->label, p->left, p->right, p->top + 1, 0);
    return;
  }
  if (p->type == TABLEC) {
    draw_table(o);
    return;
  }
  if (p->type == SCROLLBARC) {
    draw_scrollbar(o);
    return;
  }
  if (p->type == LISTC) {       /* rows at 16, count, top, chosen, strings at 20 */
    const char *const *list = (const char *const *)be32(o + 20);
    u16 k, rows = o[16], count = o[17], top = o[18];
    s16 ly = p->top + 1;
    frame(p->left, p->top, p->right, p->bottom);
    for (k = top; list && k < count && (!rows || k < top + rows) && ly + 11 <= p->bottom; k++, ly += LINE) {
      aligned(list[k], p->left + 3, ly, p->right - 3, 0);
      if (k == o[19]) {
        Rect r = { p->left + 1, ly, p->right - p->left - 1, 11 };
        WinInvertRectangle(&r, 0);
      }
    }
    return;
  }
  if (p->type == TEXTFIELDC) {
    textfield(c, i);
    return;
  }
  if (p->type == FIELDEDITC) {  /* Buffer at 22 */
    const char *t = (const char *)be32(o + 22);
    {                           /* a dotted line under each line of text */
      u16 k, lines = be16(o + 16);
      if (!lines || lines > 16) lines = 1;
      for (k = 1; k <= lines; k++)
        dot_row(p->left, p->right,
                p->top + (s16)((u16)mul((u16)(p->bottom - p->top), k) / lines));
    }
    if (be16(o + 16) > 1 && be16(o + 16) <= 16) {  /* text on the lines, wrapped */
      u16 lines = be16(o + 16), total = 0, skip, k, n;
      u16 room = (u16)(p->right - p->left - 4);
      const char *m = t;
      s16 w = 0, ly = p->top;
      while (m && *m && total < 60 && (n = FntWordWrap(m, room)) != 0) { m += n; total++; }
      skip = total > lines ? total - lines : 0;   /* the last lines stay in sight */
      for (k = 0; k < skip; k++) t += FntWordWrap(t, room);
      for (k = 0; k < total - skip; k++) {
        u16 len;
        n = FntWordWrap(t, room);
        len = n;
        while (len && t[len - 1] == '\n') len--;
        ly = p->top + (s16)((u16)mul((u16)(p->bottom - p->top), k + 1) / lines) - 11;
        chars(t, len, p->left + 2, ly);
        w = FntCharsWidth(t, len);
        t += n;
      }
      if (total == 0) ly = p->top + (s16)((u16)(p->bottom - p->top) / lines) - 11;
      if (o[9]) WinDrawLine(p->left + 2 + w, ly, p->left + 2 + w, ly + 10);
      return;
    }
    {                           /* the end of a long text stays in sight */
      s16 room = p->right - p->left - 4, w;
      while (t && *t && (w = FntCharsWidth(t, StrLen(t))) > room) t += (u8)*t >= 0x81 && t[1] ? 2 : 1;
      aligned(t, p->left + 2, y, p->right - 2, 0);
      if (o[9]) {               /* the cursor */
        w = t && *t ? FntCharsWidth(t, StrLen(t)) : 0;
        WinDrawLine(p->left + 2 + w, y, p->left + 2 + w, y + 10);
      }
    }
    return;
  }
  if (p->type == CHECKBOXC || p->type == RADIOBUTTONC) {
    s16 l = p->left, t = y + 1;
    frame(l, t, l + 8, t + 8);
    if (o[10]) {                /* a tick, two points thick */
      WinDrawLine(l + 2, t + 4, l + 4, t + 6);
      WinDrawLine(l + 4, t + 6, l + 7, t + 1);
      WinDrawLine(l + 2, t + 3, l + 4, t + 5);
      WinDrawLine(l + 4, t + 5, l + 7, t);
    }
    aligned(p->label, l + 10, y, p->right, 0);
    return;
  }
  if (is_cell(p)) frame(p->left, p->top, p->right, p->bottom);
  else if (p->border) border(p->border, p->left, p->top, p->right, p->bottom);
  /* a trigger as narrow as its triangle keeps no room for a name */
  named = p->label && *p->label &&
          !(p->type == POPUPTRIGGERC && FntCharsWidth(p->label, StrLen(p->label)) > p->right - p->left);
  /* a popup's name stands against its triangle unless the form centres it */
  if (named && p->type == POPUPTRIGGERC && o[19] != 1 &&
      FntCharsWidth(p->label, StrLen(p->label)) <= p->right - p->left - 9)
    aligned(p->label, p->left, y, p->right - 10, 2);
  else if (named || p->type != POPUPTRIGGERC) text(p->label, p->left + 1, p->right, y, 1);
  if (p->type == POPUPTRIGGERC) { /* a small triangle under a bar */
    s16 k, x = named ? p->right - 5 : (p->left + p->right) / 2;
    s16 my = (p->top + p->bottom) / 2 - 2;
    WinDrawLine(x - 3, my, x + 3, my);
    for (k = 0; k < 3; k++) WinDrawLine(x - 2 + k, my + 2 + k, x + 2 - k, my + 2 + k);
  }
  if (i + 1 == c->selected || (p->type == PUSHBUTTONC && o[10])) invert_inside(p);
}

static void shade(s16 x1, s16 y1, s16 x2, s16 y2);

/* The system heads a form with the program's icon (number at 20 in the form)
 * and a line under the title. */
static void title_icon(Ctx *c) {
  Comp at;
  if (!c->mem || !be16(c->mem + 20)) return;
  MemSet(&at, sizeof(at), 0);
  at.right = 15;
  at.bottom = 16;
  if (put_picture(&at, be16(c->mem + 20))) WinDrawLine(17, 15, 159, 15);
}

static void color_areas(Ctx *c);
static void color_text(Ctx *c, s16 x, s16 y);
static void select_one(Ctx *c, u16 i);

static void draw_late(Ctx *c) {
  u8 reverse = c->reverse, small = c->small;
  if (!c->late.text[0]) return;
  c->reverse = 1;
  c->small = c->late.small;
  chars_in(c, c->late.text, StrLen(c->late.text), c->late.x, c->late.y);
  c->reverse = reverse;
  c->small = small;
}

static void draw_all(Ctx *c) {
  u16 i;
  if (!c->mem) return;
  if (c->dialog) {              /* the region at 4, the title at 16 */
    const u8 *m = c->mem;
    const char *title = (const char *)be32(m + 16);
    erase(m[4], m[5], m[6] - m[4] + 1, m[7] - m[5] + 1);
    frame(m[4], m[5], m[6], m[7]);
    if (title) {                /* white on black */
      Rect bar = { m[4], m[5], m[6] - m[4] + 1, 15 };
      aligned(title, m[4] + 3, m[5] + 2, m[6] - 3, 1);
      WinInvertRectangle(&bar, 0);
    }
  } else {
    erase(0, 0, 160, 160);
  }
  /* the dialog's own callback paints the background: the components go on it */
  c->laying = 1;                /* the background first; names then add to it */
  c->late.text[0] = 0;
  if (c->dialog && c->drawer) ((void (*)(void))c->drawer)();
  for (i = 0; i < c->count; i++) draw(c, i);
  c->laying = 0;
  draw_late(c);
  if (!c->dialog) title_icon(c);
  color_areas(c);
  for (i = 0; i < c->ngrey; i++) shade(c->grey[i][0], c->grey[i][1], c->grey[i][2], c->grey[i][3]);
  c->ngrey = 0;
}

/* Windows over a form give back what was under them: the application draws
 * frames and captions of its own there, which we could not draw again. */
static void *save_screen(void) {
  Rect all = { 0, 0, 160, 160 };
  u16 error = 0;
  return WinSaveBits(&all, &error);
}

static void restore_screen(Ctx *c, void *saved) {
  if (saved) WinRestoreBits(saved, 0, 0);
  else if (c->loaded) draw_all(c);
}

/* A program may build a label in a local buffer: on CellVic it was on the
 * screen before the buffer went, here a dialog draws it again later. */
__attribute__((section(".mid.keep_label"))) static const char *keep_label(char **kept, const char *text) {
  char here;
  u32 at = (u32)text, sp = (u32)&here;
  char *copy = 0;
  if (text && at > sp && at - sp < 0x4000) {
    u16 n = StrLen(text);
    copy = MemPtrNew((u32)n + 1);
    if (copy) MemMove(copy, text, (u32)n + 1);
  }
  if (*kept) MemPtrFree(*kept);
  *kept = copy;
  return copy ? copy : text;
}

static void *resource(u32 type, u16 id) {
  void *h = DmGet1Resource(type, id);
  return h ? MemHandleLock(h) : 0;
}

static u16 comp_size(u8 type) {
  switch (type) {
    case LABELC: case CANVASC: return 24;
    case FIELDEDITC: case TABLEC: return 52;
    case LISTC: return 24;
    case TEXTFIELDC: return 28;
  }
  return 32;
}

static void load_form(Ctx *c) {
  const u8 *f = c->form;
  u16 i, n = be16(f + 34), at = 48, size = (u16)MemPtrSize((void *)f);
  u8 *m, *last = 0;
  if (n > MAXCOMP) n = MAXCOMP;
  if (c->mem) MemPtrFree(c->mem);
  c->mem = m = MemPtrNew(size);
  c->count = 0;
  c->selected = 0;
  c->drawer = 0;
  if (!m) return;
  MemMove(m, f, size);
  {                             /* the title: offset and length in the file */
    u16 off = be16(m + 16);
    *(u32 *)(m + 16) = off && off < size ? (u32)m + off : 0;
  }
  for (i = 0; i < n; i++) {
    Comp *p = &c->comp[i];
    u8 *r = m + at;
    u32 label = 0;
    u16 length = comp_size(r[6]);
    if (at + length > size) break;
    c->obj[i] = r;
    p->id = be16(r);
    p->left = r[2]; p->top = r[3]; p->right = r[4]; p->bottom = r[5];
    p->type = r[6];
    p->popup = 0;
    p->border = 0;
    c->copy[i] = 0;
    c->picture[i] = p->type == CANVASC ? be16(r + 16) : 0;
    if (p->type == LABELC) {
      label = be32(r + 16);
      if (label >= size) label = 0;
      if (label) *(u32 *)(r + 16) = (u32)m + label;
    } else if (p->type == BUTTONC || p->type == POPUPTRIGGERC || p->type == PUSHBUTTONC ||
               p->type == DBOXTRIGGERC || p->type == REPEATBUTTONC || p->type == CHECKBOXC ||
               p->type == RADIOBUTTONC) {
      p->border = r[16];
      label = be32(r + 20);
      if (label >= size) label = 0;
      if (label) *(u32 *)(r + 20) = (u32)m + label;
      if (p->type == BUTTONC || p->type == PUSHBUTTONC || p->type == REPEATBUTTONC)
        c->picture[i] = be16(r + 24);
      p->popup = be16(r + 26);
    } else if (p->type == FIELDEDITC) {
      p->border = 1;
      *(u32 *)(r + 22) = 0;     /* the program gives the buffer */
      *(u16 *)(r + 20) = 0;
    } else if (p->type == TABLEC) {
      *(u32 *)(r + 40) = 0;
      *(u32 *)(r + 44) = 0;
      *(u32 *)(r + 48) = 0;
    } else if (p->type == LISTC) {
      r[17] = 0;
      *(u32 *)(r + 20) = 0;     /* the program gives the strings */
    } else if (p->type == TEXTFIELDC) {
      *(u32 *)(r + 16) = 0;
    }
    p->label = label ? (const char *)m + label : 0;
    *(u32 *)(r + 12) = 0;
    if (last) *(u32 *)(last + 12) = (u32)r;
    last = r;
    at += length;
    c->count = i + 1;
  }
  c->loaded = 1;
}

/* a dialog goes over what is shown; FormFree brings that back */
static u16 checksum(const u8 *p, u16 n);

static u16 said(const Comp *p) {
  return p->label ? checksum((const u8 *)p->label, StrLen(p->label)) : 0;
}

static void push_level(Ctx *c) {
  Level *l = MemPtrNew(sizeof(Level));
  if (!l) return;
  l->count = c->count; l->selected = c->selected;
  l->handler = c->handler; l->drawer = c->drawer;
  l->mem = c->mem; l->loaded = c->loaded; l->dialog = c->dialog;
  MemMove(l->comp, c->comp, sizeof(l->comp));
  MemMove(l->picture, c->picture, sizeof(l->picture));
  MemMove(l->obj, c->obj, sizeof(l->obj));
  MemMove(l->copy, c->copy, sizeof(l->copy));
  l->under = save_screen();
  {
    u16 i;
    for (i = 0; i < c->count; i++) l->said[i] = said(&c->comp[i]);
  }
  MemMove(&l->late, &c->late, sizeof(Late));
  c->level[c->depth++] = l;
  c->mem = 0;
  c->handler = 0;
}

static void pop_level(Ctx *c) {
  Level *l = c->level[--c->depth];
  {
    u16 i;
    for (i = 0; i < AREAS; i++)
      if (c->area[i].depth > c->depth) c->area[i].on = 0;
    c->area_down = 0;
  }
  if (c->mem) MemPtrFree(c->mem);
  {
    u16 i;
    for (i = 0; i < c->count; i++)
      if (c->copy[i]) MemPtrFree(c->copy[i]);
  }
  c->count = l->count; c->selected = l->selected;
  c->handler = l->handler; c->drawer = l->drawer;
  c->mem = l->mem; c->loaded = l->loaded; c->dialog = l->dialog;
  MemMove(c->comp, l->comp, sizeof(l->comp));
  MemMove(c->picture, l->picture, sizeof(l->picture));
  MemMove(c->obj, l->obj, sizeof(l->obj));
  MemMove(c->copy, l->copy, sizeof(l->copy));
  MemMove(&c->late, &l->late, sizeof(Late));
  if (l->under) {               /* the components may have new contents */
    u16 i;
    WinRestoreBits(l->under, 0, 0);
    /* a canvas would wipe what the application drew on it, which is back, and
     * so would a label or a push button with the grey of a heading on it */
    for (i = 0; i < c->count; i++)
      if (c->comp[i].type != CANVASC &&
          ((c->comp[i].type != LABELC && c->comp[i].type != PUSHBUTTONC) ||
           said(&c->comp[i]) != l->said[i]))
        draw(c, i);
    draw_late(c);
    color_areas(c);             /* the buttons were drawn again in black */
  } else {
    draw_all(c);
  }
  MemPtrFree(l);
  c->popup = 0;
  c->down = 0;
}

/* Palm has 100 ticks a second. Without libgcc the division is done by hand. */
static u32 ms_to_ticks(u32 ms) {
  u32 q = 0, r = 0;
  s16 i;
  for (i = 31; i >= 0; i--) {
    r = (r << 1) | ((ms >> i) & 1);
    if (r >= 10) { r -= 10; q |= 1UL << i; }
  }
  return q ? q : 1;
}

/* Ids are 1..TIMERS; returns a CellVic STATUS, 0 when it worked. */
static u16 timer_start(Ctx *c, u32 *id, u32 ms, int periodic) {
  u16 i;
  if (!id) return 1;
  for (i = 0; i < TIMERS; i++) {
    if (c->timer[i].active) continue;
    c->timer[i].period = ms_to_ticks(ms);
    c->timer[i].due = TimGetTicks() + c->timer[i].period;
    c->timer[i].periodic = periodic != 0;
    c->timer[i].active = 1;
    *id = i + 1;
    return 0;
  }
  return 1;
}

/* Returns the id of a timer which has run out, or 0 and in *wait the ticks
 * until the next one does (-1 when none is running). */
static u16 timer_due(Ctx *c, s32 *wait) {
  u32 now = TimGetTicks();
  u16 i;
  *wait = -1;
  for (i = 0; i < TIMERS; i++) {
    s32 left;
    if (!c->timer[i].active) continue;
    left = (s32)(c->timer[i].due - now);
    if (left <= 0) {
      if (c->timer[i].periodic) c->timer[i].due = now + c->timer[i].period;
      else c->timer[i].active = 0;
      return i + 1;
    }
    if (*wait < 0 || left < *wait) *wait = left;
  }
  return 0;
}

/* Waits for the pen; returns 0 when the application has to stop. */
__attribute__((section(".mid.tap"))) static int tap(Ctx *c, s16 *x, s16 *y) {
  PalmEvent e;
  u8 down = 0;        /* the pen which opened a box may still be on the screen */
  for (;;) {
    EvtGetEvent(&e, -1);
    if (e.type == appStopEvent) { c->stopped = 1; return 0; }
    if (e.type == penUpEvent && down) { *x = e.x; *y = e.y; return 1; }
    if (e.type == penDownEvent) down = 1;
    else SysHandleEvent(&e);
  }
}

/* A list in a box; the first and last rows turn the pages. */
static void popup(Ctx *c) {
  u16 top = 0, i, rows, paged = c->nitems > 12;
  s16 x, y, height, first;
  void *under;
  if (!c->popup || !c->nitems) return;
  rows = paged ? 10 : c->nitems;
  height = (rows + (paged ? 2 : 0)) * LINE + 2;
  first = (160 - height) / 2;
  if (paged && c->preset < c->nitems) top = c->preset / rows * rows;
  under = save_screen();
  for (;;) {
    s16 row = first + 1;
    erase(22, first, 116, height);
    frame(22, first, 137, first + height - 1);
    if (paged) { text("▲ 이전", 24, 136, row, 1); row += LINE; }
    for (i = 0; i < rows && top + i < c->nitems; i++, row += LINE) {
      text(c->items[top + i], 26, 136, row, 1);
      if (top + i == c->preset) {
        Rect r = { 23, row, 114, LINE };
        WinInvertRectangle(&r, 0);
      }
    }
    if (paged) text("▼ 다음", 24, 136, first + 1 + (rows + 1) * LINE, 1);
    if (!tap(c, &x, &y)) break;
    if (x < 22 || x > 137 || y < first || y >= first + height) break;
    i = (y - first - 1) / LINE;
    if (paged) {
      if (i == 0) { top = top >= rows ? top - rows : 0; continue; }
      if (i == rows + 1) { if (top + rows < c->nitems) top += rows; continue; }
      i--;
    }
    if (top + i < c->nitems) {
      post(c, POPUPCLOSEEVENT, c->comp[c->popup - 1].popup, top + i);
      break;
    }
  }
  restore_screen(c, under);
  if (c->popup) draw(c, c->popup - 1);
}

/* Returns the id of the button: OK 241, cancel 242, yes 243, no 244. */
/* GRDrawSimpleMsgBox(region, text) and the "Variable" one, whose region gives
 * the place and width: a box of text which is only drawn, the program goes on.
 * The variable box is as tall as the text. */
static void note_box(const u8 *r, const char *msg, int fit) {
  s16 left = r[0], top = r[1], right = r[2], bottom = r[3], row;
  s16 width = right - left - 7;
  const char *m = msg;
  u16 lines = 0;
  if (!msg || width < 16) return;
  while (*m && lines < 12) {
    u16 n = FntWordWrap(m, width);
    if (!n) break;
    m += n;
    lines++;
  }
  if (fit || bottom < top + (s16)(lines * LINE) + 5) bottom = top + (s16)(lines * LINE) + 5;
  if (bottom > 159) {
    top -= bottom - 159;
    bottom = 159;
    if (top < 0) top = 0;
  }
  erase(left, top, right - left + 1, bottom - top + 1);
  frame(left, top, right, bottom);
  for (row = top + 3; lines; lines--, row += LINE) {
    u16 n = FntWordWrap(msg, width), len = n;
    while (len && (msg[len - 1] == '\n' || msg[len - 1] == ' ')) len--;
    chars(msg, len, left + 4, row);
    msg += n;
  }
}

static u16 message(Ctx *c, const char *caption, const char *msg, u16 flags) {
  s16 x, y, row, top, height, by;
  u16 two = flags & 12 ? 1 : flags & 2 ? 1 : 0, yes = flags & 12, lines = 0, k, id;
  const char *m = msg;
  void *under;
  while (m && *m && lines < 10) {       /* the box is as tall as the text */
    u16 n = FntWordWrap(m, 132);
    if (!n) break;
    m += n;
    lines++;
  }
  height = (s16)(lines * LINE) + 38;
  if (height < 104) height = 104;
  top = (160 - height) / 2;
  row = top + 18;
  by = top + height - 17;
  under = save_screen();
  erase(10, top, 140, height);
  frame(10, top, 149, top + height - 1);
  text(caption, 14, 146, top + 3, 1);
  WinDrawLine(10, top + 15, 149, top + 15);
  for (k = 0; k < lines; k++) {
    u16 n = FntWordWrap(msg, 132), len = n;
    while (len && (msg[len - 1] == '\n' || msg[len - 1] == ' ')) len--;
    chars(msg, len, 14, row);
    msg += n;
    row += LINE;
  }
  if (!two) {
    frame(62, by, 98, by + 13);
    text("확인", 63, 98, by + 1, 1);
    tap(c, &x, &y);
    id = 241;
  } else {
    frame(32, by, 68, by + 13);
    text(yes ? "예" : "확인", 33, 68, by + 1, 1);
    frame(92, by, 128, by + 13);
    text(yes ? "아니오" : "취소", 93, 128, by + 1, 1);
    for (;;) {          /* one of the two has to be chosen */
      tap(c, &x, &y);
      if (c->stopped) { id = yes ? 244 : 242; break; }
      if (y < by || y > by + 13) continue;
      if (x >= 32 && x <= 68) { id = yes ? 243 : 241; break; }
      if (x >= 92 && x <= 128) { id = yes ? 244 : 242; break; }
    }
  }
  restore_screen(c, under);
  return id;
}

/* The day picker of the CellVic (OpenSelectDate): a month with arrows for the
 * month and the year. Returns 1 and the day, 0 when it was given up. */
__attribute__((section(".mid.put_number"))) static char *put_number(char *at, u16 n) {
  u16 d, on = 0;
  for (d = 1000; d; d /= 10) {
    u16 digit = (u16)(n / d % 10);
    if (digit || on || d == 1) { *at++ = (char)('0' + digit); on = 1; }
  }
  *at = 0;
  return at;
}

static u16 days_in_month(u16 y, u16 m);
static u16 day_in_week(u16 y, u16 m, u16 d);

static int select_date(Ctx *c, const char *title, u16 year, u16 month, u16 day, u32 *out) {
  static const char names[7][3] = { "일", "월", "화", "수", "목", "금", "토" };
  void *under = save_screen();
  int chosen = 0;
  s16 x, y;
  if (year < 1900 || year > 2100) year = 2000;
  if (month < 1 || month > 12) month = 1;
  for (;;) {
    u16 first = day_in_week(year, month, 1), days = days_in_month(year, month), i;
    char line[16], *at;
    erase(6, 8, 148, 144);
    frame(6, 8, 153, 151);
    text(title && *title ? title : "날짜 선택", 10, 149, 11, 1);
    WinDrawLine(6, 23, 153, 23);
    at = put_number(line, year);
    MemMove(at, "년 ", 3);
    at = put_number(at + 3, month);
    MemMove(at, "월", 3);
    text("<<", 10, 24, 26, 1);
    text("<", 26, 40, 26, 1);
    text(line, 42, 117, 26, 1);
    text(">", 119, 133, 26, 1);
    text(">>", 135, 149, 26, 1);
    for (i = 0; i < 7; i++) text(names[i], (s16)(10 + i * 20), (s16)(29 + i * 20), 40, 1);
    WinDrawLine(6, 52, 153, 52);
    for (i = 0; i < days; i++) {
      u16 cell = (u16)(first + i);
      s16 l = (s16)(10 + cell % 7 * 20), t = (s16)(54 + cell / 7 * 13);
      put_number(line, (u16)(i + 1));
      text(line, l, l + 19, t, 1);
      if (i + 1 == day) {
        Rect r = { l, t, 20, 12 };
        WinInvertRectangle(&r, 0);
      }
    }
    frame(58, 134, 101, 148);
    text("취소", 59, 100, 136, 1);
    if (!tap(c, &x, &y)) break;
    if (x >= 58 && x <= 101 && y >= 134 && y <= 148) break;
    if (y >= 24 && y <= 38) {
      if (x >= 10 && x <= 24 && year > 1900) year--;
      else if (x >= 135 && x <= 149 && year < 2100) year++;
      else if (x >= 26 && x <= 40) {
        if (month > 1) month--;
        else if (year > 1900) { month = 12; year--; }
      } else if (x >= 119 && x <= 133) {
        if (month < 12) month++;
        else if (year < 2100) { month = 1; year++; }
      }
      if (day > days_in_month(year, month)) day = days_in_month(year, month);
      continue;
    }
    if (x >= 10 && x < 150 && y >= 54 && y < 132) {
      s16 n = (s16)((y - 54) / 13 * 7 + (x - 10) / 20) - (s16)first + 1;
      if (n >= 1 && n <= (s16)days) {
        if (out) *out = cv_day_number(year, month, (u16)n);
        chosen = 1;
        break;
      }
    }
  }
  restore_screen(c, under);
  return chosen;
}

/* One line of text typed into a box; 1 when it was accepted and is not empty.
 * The buffer holds max bytes and the end. */
static int ask_name(Ctx *c, const char *caption, char *out, u16 max) {
  void *under = save_screen();
  u16 rejected = 0;
  int done = 0;
  PalmEvent e;
  for (;;) {
    erase(12, 40, 137, 72);
    frame(12, 40, 148, 111);
    text(caption, 16, 145, 43, 1);
    WinDrawLine(12, 56, 148, 56);
    text(out, 18, 142, 66, 0);
    dot_row(18, 142, 79);       /* dotted, as the fields of the forms are */
    frame(32, 90, 68, 103);
    text("확인", 33, 68, 91, 1);
    frame(92, 90, 128, 103);
    text("취소", 93, 128, 91, 1);
    for (;;) {
      u16 len = StrLen(out), chr, at, last, n;
      EvtGetEvent(&e, -1);
      if (e.type == appStopEvent) { c->stopped = 1; goto out; }
      if (e.type == penUpEvent && e.y >= 90 && e.y <= 103) {
        if (e.x >= 32 && e.x <= 68 && len) { done = 1; goto out; }
        if (e.x >= 92 && e.x <= 128) goto out;
        continue;
      }
      if (e.type == keyDownEvent && !(*(u16 *)(e.data + 4) & commandKeyMask)) {
        chr = *(u16 *)e.data;
        if (chr == 10) { if (len) { done = 1; goto out; } continue; }
        if (chr == 8) {
          if (rejected) rejected--;
          else if (len) {
            for (at = 0, last = 0; at < len; at += (u8)out[at] >= 0x81 && at + 1 < len ? 2 : 1) last = at;
            out[last] = 0;
          }
          break;
        }
        if (chr < 32) continue;
        n = chr > 255 ? 2 : 1;
        if (len + n > max) { rejected++; continue; }
        if (n == 2) out[len] = (char)(chr >> 8);
        out[len + n - 1] = (char)chr;
        out[len + n] = 0;
        break;
      }
      if (e.type != penDownEvent) SysHandleEvent(&e);
    }
  }
out:
  restore_screen(c, under);
  return done;
}

#define GROUP_BYTES 26          /* id, name, number of records */
#define GROUP_NAME 20
#define GROUP_MAX 30
#define GROUP_ROWS 6

static int same_text(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return *a == *b;
}

/* The window of the CellVic for the names of groups (OpenEditGroupName). The
 * list has the group of the unfiled first, then the user's; the number is that
 * of the user's groups. Both are brought up to date. */
static int edit_groups(Ctx *c, u16 table, u32 *count, char **list, const char *title) {
  u8 *cats = (u8 *)MemPtrNew(32 * GROUP_BYTES), *row[32];
  void *under;
  u32 n = 0, a[4], result;
  u16 rows = 0, sel = 0, top = 0, i, id;
  char name[GROUP_NAME + 1];
  s16 x, y;
  if (!cats || !list) { if (cats) MemPtrFree(cats); return 0; }
  under = save_screen();
  for (;;) {
    a[0] = table; a[1] = (u32)cats; a[2] = (u32)&n;
    if (!cvdb_call(&c->cvdb, 0x064c, a, &result) || result) break;
    for (i = 0, rows = 0; i < (u16)n && i < 32; i++) {
      u8 *g = cats + i * GROUP_BYTES;
      if (!same_text((const char *)g + 1, list[0])) row[rows++] = g;
    }
    if (rows && sel >= rows) sel = rows - 1;
    if (sel < top) top = sel;
    if (sel >= top + GROUP_ROWS) top = sel - GROUP_ROWS + 1;
    erase(8, 12, 145, 137);
    frame(8, 12, 152, 148);
    text(title && *title ? title : "그룹명 편집", 10, 150, 15, 1);
    WinDrawLine(8, 28, 152, 28);
    for (i = 0; i < GROUP_ROWS && top + i < rows; i++) {
      s16 t = (s16)(32 + i * 15);
      text((const char *)row[top + i] + 1, 16, 130, t, 0);
      if (top + i == sel) {
        Rect r = { 12, t, 122, 13 };
        WinInvertRectangle(&r, 0);
      }
    }
    if (top) text("▲", 138, 150, 32, 1);
    if (top + GROUP_ROWS < rows) text("▼", 138, 150, 107, 1);
    WinDrawLine(8, 125, 152, 125);
    for (i = 0; i < 4; i++) {
      static const char words[4][5] = { "추가", "수정", "삭제", "확인" };
      s16 l = (s16)(12 + i * 35);
      frame(l, 130, l + 31, 143);
      text(words[i], l + 1, l + 31, 131, 1);
    }
    if (!tap(c, &x, &y)) break;
    if (y >= 32 && y < 122) {
      if (x >= 136) {
        if (y < 62 && top) { top--; if (sel >= top + GROUP_ROWS) sel = top + GROUP_ROWS - 1; }
        else if (y > 92 && top + GROUP_ROWS < rows) { top++; if (sel < top) sel = top; }
      } else if (top + (y - 32) / 15 < rows) {
        sel = top + (y - 32) / 15;
      }
      continue;
    }
    if (y < 130 || y > 143 || x < 12) continue;
    i = (x - 12) / 35;
    if (i >= 3) break;
    if (i && !rows) continue;
    name[0] = 0;
    a[0] = table;
    a[2] = (u32)name;
    if (i == 0) {
      if (rows >= GROUP_MAX || !ask_name(c, "새 그룹명", name, GROUP_NAME)) continue;
      for (id = 1; id < 250; id++) {      /* the first number not in use */
        u16 k;
        for (k = 0; k < (u16)n; k++)
          if (cats[k * GROUP_BYTES] == id) break;
        if (k == (u16)n) break;
      }
      a[1] = id;
      if (cvdb_call(&c->cvdb, 0x0617, a, &result) && !result) sel = rows;
    } else {
      a[1] = row[sel][0];
      if (same_text((const char *)row[sel] + 1, "비분류")) {  /* programs look it up by name */
        message(c, "알림", "기본 그룹은 바꿀 수 없습니다.", 0);
        continue;
      }
      if (i == 1) {
        MemMove(name, row[sel] + 1, GROUP_NAME);
        name[GROUP_NAME] = 0;
        if (!ask_name(c, "그룹명 수정", name, GROUP_NAME)) continue;
        cvdb_call(&c->cvdb, 0x061c, a, &result);
      } else {
        if (message(c, "삭제", "선택한 그룹을 삭제할까요?\n자료는 지워지지 않습니다.", 2) != 241) continue;
        result = 0;
        cvdb_call(&c->cvdb, 0x0618, a, &result);
      }
    }
    if (result) message(c, "알림", "저장하지 못했습니다.\n같은 이름이 있는지 확인하세요.", 0);
  }
  for (i = 0; i < rows && i < GROUP_MAX; i++) {
    MemMove(list[i + 1], row[i] + 1, GROUP_NAME);
    list[i + 1][GROUP_NAME] = 0;
  }
  if (count) *count = i;
  restore_screen(c, under);
  MemPtrFree(cats);
  return 1;
}

static int pressable(u8 t) {
  return (t >= BUTTONC && t <= PUSHBUTTONC) || t == CHECKBOXC || t == FIELDEDITC ||
         t == REPEATBUTTONC || t == SCROLLBARC || t == TABLEC || t == LISTC;
}

/* The picture under the pen (component index + 1). Applications make buttons of
 * them, and whole key pads which lie over the rest of a form. */
static u16 canvas_at(Ctx *c, s16 x, s16 y) {
  u16 i;
  for (i = c->count; i > 0; i--) {
    const Comp *p = &c->comp[i - 1];
    if (c->obj[i - 1][8] && p->type == CANVASC &&
        x >= p->left && x <= p->right && y >= p->top && y <= p->bottom) return i;
  }
  return 0;
}

static u16 hit(Ctx *c, s16 x, s16 y) {
  u16 i;
  for (i = c->count; i > 0; i--) {
    const Comp *p = &c->comp[i - 1];
    if (c->obj[i - 1][8] && p->type == CANVASC && c->picture[i - 1] &&
        x >= p->left && x <= p->right && y >= p->top && y <= p->bottom) return 0;
    if (c->obj[i - 1][8] && pressable(p->type) &&
        x >= p->left && x <= p->right && y >= p->top && y <= p->bottom) return i;
  }
  return 0;
}

/* Text goes in at the end, so that is where the cursor is. Programs read it
 * (a pointer at 36) to search on from there. */
static void cursor_to_rear(u8 *o) {
  const char *t = (const char *)be32(o + 22);
  *(u32 *)(o + 36) = t ? (u32)t + StrLen(t) : 0;
}

/* one field at a time has the keys: component index + 1, or none */
static void focus(Ctx *c, u16 which) {
  u16 i;
  for (i = 0; i < c->count; i++) {
    u8 on = i + 1 == which && c->comp[i].type == FIELDEDITC;
    if (c->comp[i].type == FIELDEDITC && c->obj[i][9] != on) {
      c->obj[i][9] = on;
      draw(c, i);
    }
  }
}

/* A key for the field which has them. Korean arrives as whole syllables and
 * backspaces which take the one being put together back. */
static int field_key(Ctx *c, u16 chr) {
  u16 i, len, max, last, at;
  u8 *o = 0, *t;
  for (i = 0; i < c->count; i++)
    if (c->comp[i].type == FIELDEDITC && c->obj[i][9] && c->obj[i][8]) { o = c->obj[i]; break; }
  if (!o) return 0;
  max = be16(o + 18);
  t = (u8 *)be32(o + 22);
  if (!t) return 0;
  len = StrLen((const char *)t);
  if (chr == 8) {
    if (c->rejected) {          /* it takes back one which did not fit */
      c->rejected--;
    } else if (len) {
      for (at = 0, last = 0; at < len; at += t[at] >= 0x81 && at + 1 < len ? 2 : 1) last = at;
      t[last] = 0;
    }
  } else if (chr >= 32 || (chr == 10 && be16(o + 16) > 1)) {
    u16 n = chr > 255 ? 2 : 1;
    if (len + n > max) {        /* the buffer is one longer than max */
      c->rejected++;
    } else {
      c->rejected = 0;
      if (n == 2) t[len] = chr >> 8;
      t[len + n - 1] = (u8)chr;
      t[len + n] = 0;
    }
  } else {
    return 0;
  }
  *(u16 *)(o + 20) = StrLen((const char *)t);
  cursor_to_rear(o);
  draw(c, i);
  return 1;
}

/* The copy and paste pictures of a program (the note of the cash book) post
 * these keys. A field has no selection here: copy takes all of the field,
 * paste adds at its end, as much as fits. The text is kept as a preference of
 * the CellVic programs: the clipboard of PumpkinOS does not give Korean back. */
__attribute__((section(".far.clip"))) static void clip_key(Ctx *c, u8 key) {
  u16 i, at, n, len = 0, size = CLIPMAX;
  u8 *o = 0, *t, *clip;
  for (i = 0; i < c->count; i++)
    if (c->comp[i].type == FIELDEDITC && c->obj[i][9] && c->obj[i][8]) { o = c->obj[i]; break; }
  if (!o || !(t = (u8 *)be32(o + 22))) return;
  if (key == KEY_COPY) {
    len = StrLen((const char *)t);
    if (len > CLIPMAX) len = CLIPMAX;
    if (len) PrefSetAppPreferences(CLIPOWNER, 0, 1, t, len, 0);
    return;
  }
  if (!(clip = MemPtrNew(CLIPMAX))) return;
  if (PrefGetAppPreferences(CLIPOWNER, 0, clip, &size, 0) > 0 && size <= CLIPMAX) {
    for (at = 0; at < size; at += n) {
      u16 chr = clip[at];
      n = 1;
      if (chr >= 0x81) {
        if (at + 1 >= size) break;
        chr = (u16)(chr << 8 | clip[at + 1]);
        n = 2;
      }
      if (StrLen((const char *)be32(o + 22)) + n > be16(o + 18)) break;
      field_key(c, chr);
    }
  }
  MemPtrFree(clip);
}

/* A program's own keyboard (the kana one of the memo pad) posts its keys, a
 * byte at a time, and the field which has the keys takes them. */
static int posted_key(Ctx *c, u8 byte) {
  u16 chr = byte;
  if (byte == KEY_COPY || byte == KEY_PASTE) {
    clip_key(c, byte);
    return 1;
  }
  if (c->lead) {
    chr = (u16)c->lead << 8 | byte;
    c->lead = 0;
  } else if (byte >= 0x81) {
    u16 i;
    for (i = 0; i < c->count; i++)
      if (c->comp[i].type == FIELDEDITC && c->obj[i][9] && c->obj[i][8]) { c->lead = byte; return 1; }
    return 0;
  }
  return field_key(c, chr == 13 ? 10 : chr);
}

static int pressed_look(u8 t) { return t == BUTTONC || t == POPUPTRIGGERC || t == DBOXTRIGGERC || t == REPEATBUTTONC; }

/* Our font is taller than the one of the CellVic: a word which a program writes
 * into a low box (the icon of the reading log) is moved up so that it does not
 * cover the lower edge. */
static s16 inside_box(const Ctx *c, s16 x, s16 y) {
  u16 i;
  for (i = 0; i < c->count; i++) {
    const Comp *p = &c->comp[i];
    if (p->type == DBOXTRIGGERC && x >= p->left && x <= p->right &&
        y > p->top && y <= p->bottom && y + 11 > p->bottom && p->bottom - p->top >= 11)
      return (s16)(p->bottom - 11);
  }
  return y;
}

/* A program gets the pen on a button too, before the selection: Pharaoh
 * ignores its buttons while the last place the pen was lifted is on the board. */
static int pen_too(u8 t) {
  return t == BUTTONC || t == DBOXTRIGGERC || t == RADIOBUTTONC || t == REPEATBUTTONC;
}

/* the row and column under the pen: event data and the offsets in it */
static void table_tap(Ctx *c, const u8 *o, u16 id, s16 x, s16 y) {
  u16 i, row, col, cols = table_cols(o);
  u8 r[4];
  if (!o[36]) return;
  for (i = 0; i < table_rows(o) && i < 32; i++) {
    row = be16(o + 18) + i;
    for (col = 0; col < cols; col++) {
      cell_region(o, row, col, r);
      if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) {
        u16 tail = c->tail;
        post(c, TABLESELECTEVENT, id, (u16)(row << 8 | col));
        if (tail != c->tail) c->queue[tail].more = (u16)((x - r[0]) << 8 | (y - r[1]));
        post(c, TABLEPENUPEVENT, id, (u16)(row << 8 | col)); /* the pen lifted */
        return;
      }
    }
  }
}

/* a page up or down; the program moves its table when it hears of it */
static u16 index_of(Ctx *c, u32 id);
static void draw(Ctx *c, u16 i);
static void scroll_tap(Ctx *c, u8 *o, u16 id, s16 y) {
  s16 start = (s16)be16(o + 18), total = (s16)be16(o + 22), page = (s16)be16(o + 24);
  u16 tail = c->tail, k;
  s16 shown, step;
  if (page <= 0) return;
  /* a bar names the table it moves (at 16): the system turns its rows */
  k = index_of(c, be16(o + 16));
  if (k && c->comp[k - 1].type == TEXTFIELDC) {    /* it reads the bar itself */
    step = y < o[3] + 7 || y > o[5] - 7 ? 1 : page;
    *(u16 *)(o + 18) = y < (o[3] + o[5]) / 2 ? (start > step ? start - step : 0)
                                              : start + step;
    draw(c, k - 1);
    return;
  }
  if (k && c->comp[k - 1].type != TABLEC) k = 0;
  shown = k ? (s16)table_rows(c->obj[k - 1]) : page;
  step = y < o[3] + 7 || y > o[5] - 7 ? 1 : page;       /* an arrow: one line */
  start += y < (o[3] + o[5]) / 2 ? -step : step;
  if (start > total - shown) start = total - shown;
  if (start < 0) start = 0;
  if (start == (s16)be16(o + 18)) return;
  *(u16 *)(o + 18) = start;
  *(u16 *)(o + 20) = start + shown - 1;
  draw(c, index_of(c, id) - 1);
  if (k) {
    *(u16 *)(c->obj[k - 1] + 18) = start;
    *(u16 *)(c->obj[k - 1] + 20) = start + shown - 1;
    draw(c, k - 1);
  }
  post(c, SCROLLBAREVENT, id, (u16)start);
  if (tail != c->tail) c->queue[tail].more = (u16)(start + shown - 1);
}

/* The application's menu (resource type 51): an id and a count of bars, the
 * offsets of up to 5 bars from byte 12; a bar is 20 bytes (id, region, title,
 * item count) and then 16 for each item (id, region, key, title). Titles are
 * offsets in the resource. Shown as one list for the bar chosen at the top. */
static void menu_run(Ctx *c) {
  u16 id = be16(c->form + 24), bar = 0, size, bars, n, i;
  const u8 *m, *b;
  PalmEvent e;
  void *under;
  if (c->dialog || !id) return;
  m = resource(0x4356586eUL /* CVXn */, id);
  if (!m) return;
  size = (u16)MemPtrSize((void *)m);
  bars = m[6] > 5 ? 5 : m[6];
  if (!bars) return;
  under = save_screen();
  for (;;) {
    b = m + be16(m + 14 + bar * 4);
    n = b[10];
    if (n > 11) n = 11;
    erase(0, 0, 160, 15 + n * 12 + 2);
    for (i = 0; i < bars; i++) {
      const u8 *h = m + be16(m + 14 + i * 4);
      u16 t = be16(h + 8), w = (u16)(bars > 3 ? 160 / 5 : 53), x = (u16)mul(i, w);
      if (t < size) aligned((const char *)m + t, x + 1, 1, x + w - 2, 1);
      if (i == bar) frame(x, 0, x + w - 1, 13);
    }
    for (i = 0; i < n; i++) {
      u16 t = be16(b + 20 + i * 16 + 10);
      if (t < size) aligned((const char *)m + t, 4, 16 + (u16)mul(i, 12), 156, 0);
    }
    frame(0, 14, 159, 16 + (u16)mul(n, 12));
    do {
      EvtGetEvent(&e, -1);
      if (e.type == appStopEvent) { c->stopped = 1; return; }
    } while (e.type != penDownEvent);
    if (e.y >= 0 && e.y < 14 && e.x >= 0 && e.x < 160) {
      u16 w = (u16)(bars > 3 ? 160 / 5 : 53), k = 0, x = w;
      while (e.x >= x) { x += w; k++; }
      if (k < bars) { bar = k; continue; }
    }
    break;
  }
  i = e.y >= 16 ? (u16)(e.y - 16) / 12 : n;
  do {
    EvtGetEvent(&e, -1);
    if (e.type == appStopEvent) { c->stopped = 1; return; }
  } while (e.type != penUpEvent);
  restore_screen(c, under);
  if (i < n) post(c, MENUSELECTEVENT, be16(b + 20 + i * 16), 0);
}

/* Active areas are rectangles of the screen which report the pen themselves,
 * over whatever is drawn there: key pads are made of them. */
static u16 area_at(Ctx *c, s16 x, s16 y) {      /* index + 1 */
  u16 i;
  for (i = AREAS; i > 0; i--) {
    if (c->area[i - 1].on && !c->area[i - 1].suspended && c->area[i - 1].depth == c->depth &&
        x >= c->area[i - 1].x1 && x <= c->area[i - 1].x2 &&
        y >= c->area[i - 1].y1 && y <= c->area[i - 1].y2) return i;
  }
  return 0;
}

static void area_post(Ctx *c, u16 type, u32 id) {       /* the id is at offset 6 */
  u16 at = c->tail;
  post(c, type, 0, (u16)(id >> 16));
  if (c->tail != at) c->queue[at].more = (u16)id;
}

static u16 area_index(Ctx *c, u32 id) {         /* index + 1 */
  u16 i;
  for (i = 0; i < AREAS; i++)
    if (c->area[i].on && c->area[i].id == id) return i + 1;
  return 0;
}

static int event_get(Ctx *c, CvEvent *out) {
  PalmEvent e;
  MemSet(out, sizeof(CvEvent), 0);
  for (;;) {
    if (c->stopped) { out->type = APPSTOPEVENT; return 1; }
    if (c->head != c->tail) {
      out->type = c->queue[c->head].type;
      out->object = c->queue[c->head].object;
      out->data = c->queue[c->head].data;
      *(u16 *)out->rest = c->queue[c->head].more;
      c->head = (c->head + 1) % QUEUE;
      return 1;
    }
    {
      s32 wait;
      u16 id = timer_due(c, &wait);
      if (id) {                 /* the id is a 32 bit number at offset 6 */
        out->type = TIMEOUTEVENT;
        *(u16 *)out->rest = id;
        return 1;
      }
      EvtGetEvent(&e, wait);
    }
    if (e.type == appStopEvent) {
      c->stopped = 1;
    } else if (e.type == keyDownEvent && *(u16 *)e.data == 0x0105 /* vchrMenu */) {
      menu_run(c);
    } else if (e.type == keyDownEvent && !(*(u16 *)(e.data + 4) & commandKeyMask) &&
               field_key(c, *(u16 *)e.data)) {
      continue;
    } else if (e.type == penDownEvent && (c->area_down = area_at(c, e.x, e.y)) != 0) {
      area_post(c, AREATOUCHDOWNEVENT, c->area[c->area_down - 1].id);
    } else if (e.type == penUpEvent && c->area_down) {
      u16 i = c->area_down - 1;
      c->area_down = 0;
      if (c->area[i].on)
        area_post(c, area_at(c, e.x, e.y) == i + 1 ? AREATOUCHUPEVENT : AREATOUCHOUTEVENT, c->area[i].id);
    } else if (e.type == penDownEvent && (c->down = hit(c, e.x, e.y)) != 0) {
      if (pressed_look(c->comp[c->down - 1].type)) invert_inside(&c->comp[c->down - 1]);
      if (pen_too(c->comp[c->down - 1].type)) post(c, PENDOWNEVENT, 0, (u16)(e.x << 8 | e.y));
    } else if ((e.type == penDownEvent || (e.type == penUpEvent && !c->down)) &&
               e.x >= 0 && e.x < 160 && e.y >= 0 && e.y < 160) {
      /* outside the components: the program gets the pen itself */
      post(c, e.type == penDownEvent ? PENDOWNEVENT : PENUPEVENT, 0, (u16)(e.x << 8 | e.y));
      {
        u16 i = canvas_at(c, e.x, e.y);
        if (e.type == penDownEvent) {
          c->canvas = i ? c->comp[i - 1].id : 0;
          if (i) post(c, COMPONENTPENDOWNEVENT, c->canvas, (u16)(e.x << 8 | e.y));
        } else if (c->canvas) {
          if (i && c->comp[i - 1].id == c->canvas)
            post(c, COMPONENTPENUPEVENT, c->canvas, (u16)(e.x << 8 | e.y));
          c->canvas = 0;
        }
      }
    } else if (e.type == penUpEvent && c->down) {
      u16 i = c->down, old = c->selected;
      c->down = 0;
      if (pen_too(c->comp[i - 1].type)) post(c, PENUPEVENT, 0, (u16)(e.x << 8 | e.y));
      if (hit(c, e.x, e.y) == i) {
        if (is_cell(&c->comp[i - 1])) {
          c->selected = i;
          if (old) draw(c, old - 1);
        }
        u8 *o = c->obj[i - 1];
        u16 type = c->comp[i - 1].type;
        if (type == TABLEC) {
          table_tap(c, o, c->comp[i - 1].id, e.x, e.y);
        } else if (type == SCROLLBARC) {
          scroll_tap(c, o, c->comp[i - 1].id, e.y);
        } else if (type == LISTC) {
          u16 row = (u16)(e.y - c->comp[i - 1].top - 1) / LINE + o[18];
          if (row < o[17]) {
            o[19] = (u8)row;
            draw(c, i - 1);
            post(c, LISTSELECTEVENT, c->comp[i - 1].id, row);
          }
        } else {
          if (type == CHECKBOXC) o[10] = !o[10];
          if (type == PUSHBUTTONC || type == RADIOBUTTONC) { o[10] = 1; select_one(c, i - 1); }
          if (type == FIELDEDITC) focus(c, i);
          post(c, COMPONENTSELECTEVENT, c->comp[i - 1].id, (u16)(e.x << 8 | e.y));
        }
      }
      if (c->comp[i - 1].type != TABLEC) {
        draw(c, i - 1);
        color_areas(c);
      }
    } else {
      SysHandleEvent(&e);
    }
  }
}

__attribute__((section(".mid.component"))) static Comp *component(Ctx *c, u32 handle) {
  u16 i;
  for (i = 0; i < c->count; i++)
    if ((u32)c->obj[i] == handle) return &c->comp[i];
  return 0;
}

static void draw(Ctx *c, u16 i);

/* Push and radio buttons with the same group (number at 28) are one choice:
 * selecting component i takes the others out. Push buttons count their groups
 * from 0. Radio buttons of group 0 are left alone: one program has several of
 * them on at the start. */
static void select_one(Ctx *c, u16 i) {
  u16 j, type = c->comp[i].type, group;
  if (type != PUSHBUTTONC && type != RADIOBUTTONC) return;
  group = be16(c->obj[i] + 28);
  if (!group && type != PUSHBUTTONC) return;
  for (j = 0; j < c->count; j++) {
    if (j == i || c->comp[j].type != type || be16(c->obj[j] + 28) != group) continue;
    if (c->selected == j + 1) c->selected = 0;
    else if (!c->obj[j][10]) continue;
    c->obj[j][10] = 0;
    draw(c, j);
  }
}

static u16 index_of(Ctx *c, u32 id) {   /* component index + 1 */
  u16 i;
  for (i = 0; i < c->count; i++)
    if (c->comp[i].id == (u16)id) return i + 1;
  return 0;
}

#include "lunar.h"

/* Calendar. The U32 form of a date is in cvdate.h. */
static const u16 month_start[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };

__attribute__((section(".mid.leap_year"))) static int leap_year(u16 y) { return !(y & 3) && (y % 100 || !(y % 400)); }

static u16 days_in_month(u16 y, u16 m) {
  if (m < 1 || m > 12) return 0;
  if (m == 2) return leap_year(y) ? 29 : 28;
  return (u16)(30 + ((m + (m >> 3)) & 1));   /* no table: one may be out of reach */
}

__attribute__((section(".mid.diw"))) static u16 day_in_week(u16 y, u16 m, u16 d) { /* 0 is Sunday */
  /* a string stays in reach of this function, a table of its own does not */
  const char *add = "032503514624";
  if (m < 1 || m > 12) return 0;
  if (m < 3) y--;
  return (u16)(y + y / 4 - y / 100 + y / 400 + (add[m - 1] - '0') + d) % 7;
}

/* returns 0 when the date is in the table */
__attribute__((section(".tail.code.lunar"))) static int solar_to_lunar(u32 date, u16 *ly, u16 *lm, u16 *ld, u8 *leap) {
  u16 y, m, d;
  u16 days, i, len, count, extra;
  cv_date_parts(date, &y, &m, &d);
  if (y <= LUNAR_FIRST || y > LUNAR_LAST || m < 1 || m > 12) return -1;
  days = (u16)(month_start[m - 1] + d - 1 + (m > 2 && leap_year(y)));
  if (days < lunar[y - LUNAR_FIRST].start) {
    y--;
    days = (u16)(days + (leap_year(y) ? 366 : 365));
  }
  days = (u16)(days - lunar[y - LUNAR_FIRST].start);
  extra = lunar[y - LUNAR_FIRST].leap; /* it follows the month of that number */
  count = extra ? 13 : 12;
  for (i = 0; i < count; i++) {
    len = lunar[y - LUNAR_FIRST].bits & (1 << i) ? 30 : 29;
    if (days < len) break;
    days = (u16)(days - len);
  }
  *ly = y;
  *lm = (u16)(extra && i >= extra ? i : i + 1);
  *ld = (u16)(days + 1);
  *leap = (u8)(extra && i == extra);
  return 0;
}

/* PutRec: one bit a pixel, and the rows follow each other without any padding
 * to a byte (the stride is then the width). It becomes a version 0 Palm bitmap, whose rows are words. */
__attribute__((section(".mid.put_rec"))) static void put_rec(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 stride, int invert) {
  u16 row_bytes, size, i, j;
  u16 bit, line = 0;
  u8 *b, *row;
  if (!src || !w || !h || w > 160 || h > 160) return;
  row_bytes = (u16)((w + 15) / 16 * 2);
  size = (u16)(16 + row_bytes * h); /* 3216 at most */
  b = MemPtrNew(size);
  if (!b) return;
  MemSet(b, size, 0);
  ((u16 *)b)[0] = w;
  ((u16 *)b)[1] = h;
  ((u16 *)b)[2] = row_bytes;
  row = b + 16;
  for (j = 0; j < h; j++, row += row_bytes, line += stride) {
    for (i = 0, bit = line; i < w; i++, bit++) {
      int on = (src[bit >> 3] >> (7 - (u16)(bit & 7))) & 1;
      if (on != invert) row[i >> 3] |= (u8)(0x80 >> (i & 7));
    }
  }
  WinDrawBitmap(b, x, y);
  MemPtrFree(b);
}

__attribute__((section(".far.color_of"))) static u8 color_of(Ctx *c, const u8 *src, u16 w, u16 h) {
  u16 k, i, q = 0, n, len;
  int summed = 0;
  if (!c->colors || !src || !w || !h || w > 160 || h > 160) return 0;
  n = be16(c->colors);
  if (n > COLORS) return 0;
  len = (u16)((u16)((u16)mul(w, h) + 1) >> 1);
  for (k = 0; k < n; k++) {
    const u8 *e = c->colors + 4 + k * ENTRY;
    u16 want = be16(e);
    if (e[2] != w || e[3] != h) continue;
    if (want && !summed) {
      for (i = 0; i < len; i++) q = (u16)((q << 1 | q >> 15) + src[i]);
      summed = 1;
    }
    if (want && want != q) continue;
    if (want) c->seen[k] = src;
    return (u8)(k + 1);
  }
  /* the lower rows of a picture already seen, as it falls into place */
  for (k = 0; k < n; k++) {
    const u8 *e = c->colors + 4 + k * ENTRY;
    if (e[2] == w && h < e[3] && c->seen[k] && src > c->seen[k] &&
        src + len <= c->seen[k] + ((u16)((u16)mul(w, e[3]) + 1) >> 1))
      return (u8)(k + 1);
  }
  return 0;
}

static u8 rgb_index(const u8 *p) {
  RGBColor rgb;
  rgb.index = 0;
  rgb.r = p[0];
  rgb.g = p[1];
  rgb.b = p[2];
  return (u8)WinRGBToIndex(&rgb);
}

/* a colour for each grey of each picture; row 0 is plain grey */
static void load_colors(Ctx *c) {
  u16 k, v, n;
  c->colors = resource(0x43565870UL /* CVXp */, 1000);
  if (!c->colors) return;
  n = be16(c->colors);
  for (k = 0; k <= n && k <= COLORS; k++)
    for (v = 0; v < 16; v++) {
      if (k) c->ramp[k][v] = rgb_index(c->colors + 4 + (k - 1) * ENTRY + 4 + v * 3);
      else c->ramp[0][v] = (u8)(grey_index((u8)v) >> 8);
    }
}

/* Areas of the screen in which white or black becomes a colour: what the
 * system draws itself, such as buttons and the program's icon. */
/* One area: 8 bytes, x1 y1 x2 y2, what to colour, the colour. */
__attribute__((section(".mid.color_area"))) static void color_area(Ctx *c, const u8 *a) {
  static const u8 black[3] = { 0, 0, 0 };
  u16 from_colour = a[4] == 1 ? rgb_index(black) : 0;
  u16 coords = WinSetCoordinateSystem(144);     /* double */
  u8 old = WinSetForeColor((u16)(rgb_index(a + 5) << 8));
  s16 x, y, x2 = (a[2] << 1) + 1, y2 = (a[3] << 1) + 1;
  for (y = a[1] << 1; y <= y2; y++) {
    s16 from = -1;
    for (x = a[0] << 1; x <= x2 + 1; x++) {
      int hit = x <= x2 && (u8)WinGetPixel(x, y) == from_colour;
      if (hit && from < 0) from = x;
      if (!hit && from >= 0) {
        WinDrawLine(from, y, x - 1, y);
        from = -1;
      }
    }
  }
  WinSetForeColor((u16)old << 8);
  WinSetCoordinateSystem(coords);
}

/* All areas but those kept for text. With a text position (x >= 0), only the
 * text areas holding it: their white is what the letters were drawn on. */
static void color_at(Ctx *c, s16 x, s16 y) {
  const u8 *a;
  u16 k, n;
  if (!c->colors || c->dialog) return;
  n = be16(c->colors + 2);
  a = c->colors + 4 + be16(c->colors) * ENTRY;
  for (k = 0; k < n; k++, a += 8) {
    if (x < 0) {
      if (a[4] != 2) color_area(c, a);
    } else if (a[4] == 2 && x >= a[0] && x <= a[2] && y >= a[1] && y <= a[3]) {
      color_area(c, a);
    }
  }
}

static void color_areas(Ctx *c) { color_at(c, -1, -1); }
static void color_text(Ctx *c, s16 x, s16 y) { color_at(c, x, y); }

/* the same picture as put_image, 8 bit, in the colours */
static int put_colored(Ctx *c, const u8 *src, s16 x, s16 y, u16 w, u16 h) {
  const u8 *map = 0;
  u16 row_bytes, i, j;
  u32 n = 0, size;
  u8 *b, *row, one = 0;
  if (!c->colors || !src || !w || !h || w > 160 || h > 160) return 0;
  if (src == c->cmap_of && w == c->cmap_w && h == c->cmap_h) map = c->cmap;
  else if (!(one = color_of(c, src, w, h))) return 0;
  row_bytes = (u16)((w + 1) & ~1);
  size = 16 + (u32)(u16)(row_bytes * h);
  b = MemPtrNew(size);
  if (!b) return 0;
  MemSet(b, size, 0);
  ((u16 *)b)[0] = w;
  ((u16 *)b)[1] = h;
  ((u16 *)b)[2] = row_bytes;
  b[8] = 8;
  b[9] = 2;
  row = b + 16;
  for (j = 0; j < h; j++, row += row_bytes)
    for (i = 0; i < w; i++, n++) {
      u8 v = (n & 1) ? src[n >> 1] & 15 : src[n >> 1] >> 4;
      row[i] = c->ramp[map ? map[n] : one][v];
    }
  WinDrawBitmap(b, x, y);
  MemPtrFree(b);
  return 1;
}

/* A 1 bit picture of 16x16 with an entry in the colour file is a block. Its
 * black pixels take colour 15 at the rim and 14 inside, its white pixels a
 * face (2) with a light edge (1) and a shaded one (3). */
static u8 tile_of(Ctx *c, const u8 *src, u16 w, u16 h) {
  u16 k, i, q = 0, n;
  if (!c->colors || !src || w != 16 || h != 16) return 0;
  n = be16(c->colors);
  if (n > COLORS) return 0;
  for (i = 0; i < 32; i++) q = (u16)((q << 1 | q >> 15) + src[i]);
  for (k = 0; k < n; k++) {
    const u8 *e = c->colors + 4 + k * ENTRY;
    if (be16(e) == q && e[2] == 16 && e[3] == 16) return (u8)(k + 1);
  }
  return 0;
}

__attribute__((section(".mid.tile_pixel"))) static u8 tile_pixel(const u8 *src, u16 i, u16 j) {
  if ((src[(j << 1) + (i >> 3)] >> (7 - (i & 7))) & 1)
    return i < 2 || i > 13 || j < 3 || j > 14 ? 15 : 14;
  if (!i || i == 15 || !j) return 0;  /* the corners outside the rim */
  return i == 2 || j == 3 ? 1 : i == 13 || j == 14 ? 3 : 2;
}

static int put_tile(Ctx *c, const u8 *src, s16 x, s16 y, u16 w, u16 h) {
  u16 i, j;
  u8 *b, *row, k = tile_of(c, src, w, h);
  if (!k) return 0;
  b = MemPtrNew(16 + 256);
  if (!b) return 0;
  MemSet(b, 16 + 256, 0);
  ((u16 *)b)[0] = 16;
  ((u16 *)b)[1] = 16;
  ((u16 *)b)[2] = 16;
  b[8] = 8;
  b[9] = 2;
  row = b + 16;
  for (j = 0; j < 16; j++, row += 16)
    for (i = 0; i < 16; i++) row[i] = c->ramp[k][tile_pixel(src, i, j)];
  WinDrawBitmap(b, x, y);
  MemPtrFree(b);
  return 1;
}

/* A picture with 16 greys, two pixels a byte, as a 4 bit Palm bitmap. */
__attribute__((section(".mid.put_image"))) static void put_image(const u8 *src, s16 x, s16 y, u16 w, u16 h) {
  u16 row_bytes, size, i, j;
  u32 n = 0;
  u8 *b, *row;
  if (!src || !w || !h || w > 160 || h > 160) return;
  row_bytes = (u16)((w + 3) / 4 * 2);
  size = (u16)(16 + row_bytes * h); /* 12816 at most */
  b = MemPtrNew(size);
  if (!b) return;
  MemSet(b, size, 0);
  ((u16 *)b)[0] = w;
  ((u16 *)b)[1] = h;
  ((u16 *)b)[2] = row_bytes;
  b[8] = 4;                     /* bits per pixel */
  b[9] = 2;                     /* bitmap version */
  row = b + 16;
  for (j = 0; j < h; j++, row += row_bytes) {
    for (i = 0; i < w; i++, n++) {
      u8 v = (n & 1) ? src[n >> 1] & 15 : src[n >> 1] >> 4;
      row[i >> 1] |= (i & 1) ? v : (u8)(v << 4);
    }
  }
  WinDrawBitmap(b, x, y);
  MemPtrFree(b);
}

/* The application's own memory. Palm OS gives back what is left when the
 * application ends, as the chunks belong to it. */
__attribute__((section(".mid.allocate"))) static void *allocate(u32 size, int clear) {
  void *p;
  if (!size || size > 0x100000UL) return 0;
  p = MemPtrNew(size);
  if (p && clear) MemSet(p, size, 0);
  return p;
}

static void *reallocate(void *old, u32 size) {
  void *p;
  u32 keep;
  if (!old) return allocate(size, 0);
  if (!size) { MemPtrFree(old); return 0; }
  p = allocate(size, 0);
  if (!p) return 0;             /* the old block stays */
  keep = MemPtrSize(old);
  MemMove(p, old, keep < size ? keep : size);
  MemPtrFree(old);
  return p;
}

/* The grey of a dot of the screen, 0 to 15; what is not one of the four greys
 * of a picture counts as black. */
__attribute__((section(".far.level_at")))
static u8 level_at(s16 x, s16 y) {
  u8 index = (u8)WinGetPixel(x, y), k;
  if (!index) return 0;
  for (k = 5; k < 15; k += 5)
    if (index == (u8)(grey_index(k) >> 8)) return k;
  return 15;
}

/* A four grey picture on the screen, by way of the 16 grey one. */
__attribute__((section(".far.put_greys4")))
static void put_greys4(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 style) {
  u16 i, j;
  u32 n = 0;
  u8 *b;
  if (!src || !w || !h || w > 160 || h > 160) return;
  b = MemPtrNew((mul(w, h) + 1) >> 1);
  if (!b) return;
  for (j = 0; j < h; j++)
    for (i = 0; i < w; i++, n++) {
      u8 old = style >= 1 && style <= 3 ? level_at(x + i, y + j) : 0;
      u8 v = mix(old, dot2(src, n), style);
      if (n & 1) b[n >> 1] = (u8)((b[n >> 1] & 0xf0) | v);
      else b[n >> 1] = (u8)((b[n >> 1] & 0x0f) | (v << 4));
    }
  put_image(b, x, y, w, h);
  MemPtrFree(b);
}

/* Pictures come in three kinds, rows following each other without padding. */
#define DOTS1 0                 /* one bit */
#define DOTS4 1                 /* 16 greys */
#define DOTS2 2                 /* four greys: 0 white, 1 light, 2 dark, 3 black */

static u8 level_at(s16 x, s16 y);

/* The screen back into a picture: anything not white is black, except with four
 * greys, where the greys are read back too. */
__attribute__((section(".far.save_image")))
static void save_image(u8 *dst, s16 x, s16 y, u16 w, u16 h, int kind) {
  u16 i, j;
  u32 n = 0;
  if (!dst || w > 160 || h > 160) return;
  for (j = 0; j < h; j++) {
    for (i = 0; i < w; i++, n++) {
      if (kind == DOTS2) {
        u16 at = (u16)(6 - ((u16)(n & 3) << 1));
        u8 v = (u8)((level_at(x + i, y + j) + 2) / 5);
        dst[n >> 2] = (u8)((dst[n >> 2] & ~(3 << at)) | (v << at));
        continue;
      }
      int on = WinGetPixel(x + i, y + j) != 0;
      if (kind == DOTS4) {
        u8 v = on ? 15 : 0;
        if (n & 1) dst[n >> 1] = (u8)((dst[n >> 1] & 0xf0) | v);
        else dst[n >> 1] = (u8)((dst[n >> 1] & 0x0f) | (v << 4));
      } else {
        u8 bit = (u8)(0x80 >> (u16)(n & 7));
        if (on) dst[n >> 3] |= bit;
        else dst[n >> 3] &= (u8)~bit;
      }
    }
  }
}

static u32 mul(u16 a, u16 b);

/* What an application saves of the screen has only one bit for four of our
 * dots, and text put back from it falls apart. The dots are kept beside it,
 * for as long as the application leaves its buffer as it was. */
static u16 checksum(const u8 *p, u16 n) {
  u16 s = 0, i;
  for (i = 0; i < n; i++) s = (u16)((s << 1 | s >> 15) + p[i]);
  return s;
}

static u16 saved_size(u16 w, u16 h, int kind) {
  u16 dots = (u16)mul(w, h);
  if (kind == DOTS2) return (u16)((dots + 3) >> 2);
  return kind ? (u16)((dots + 1) >> 1) : (u16)((dots + 7) >> 3);
}

static void keep_dots(Ctx *c, const u8 *buffer, s16 x, s16 y, u16 w, u16 h, int grey) {
  Rect r = { x, y, (s16)w, (s16)h };
  u16 error = 0, i;
  if (!buffer || !w || !h || w > 160 || h > 160) return;
  for (i = 0; i < KEPT; i++)
    if (c->kept[i].buffer == buffer) break;
  if (i == KEPT) {
    i = c->kept_next;
    c->kept_next = (u16)((i + 1) & (KEPT - 1));
  }
  if (c->kept[i].bits) MemPtrFree(c->kept[i].bits);     /* a window is a chunk */
  c->kept[i].bits = WinSaveBits(&r, &error);
  c->kept[i].buffer = c->kept[i].bits ? buffer : 0;
  c->kept[i].w = w;
  c->kept[i].h = h;
  c->kept[i].sum = checksum(buffer, saved_size(w, h, grey));
}

/* Returns 1 when the kept dots were put instead of the buffer. */
static int put_kept(Ctx *c, const u8 *buffer, s16 x, s16 y, u16 w, u16 h, int grey) {
  u16 i;
  for (i = 0; i < KEPT; i++) {
    if (!buffer || c->kept[i].buffer != buffer || c->kept[i].w != w || c->kept[i].h != h) continue;
    if (c->kept[i].sum != checksum(buffer, saved_size(w, h, grey))) return 0;
    WinRestoreBits(c->kept[i].bits, x, y);       /* which lets them go */
    c->kept[i].bits = 0;
    c->kept[i].buffer = 0;
    return 1;
  }
  return 0;
}

static u32 mul(u16 a, u16 b) {
  u32 r = a;
  __asm__("mulu.w %1,%0" : "+d"(r) : "d"(b));
  return r;
}

/* A dot of a four grey picture on what is there, both as one of 16 greys. The
 * styles of the SDK: 0 replace, 1 and, 2 exclusive or, 3 or; others replace. */
__attribute__((section(".far.mix"))) static u8 mix(u8 old, u8 v, u16 style) {
  u8 o = (u8)((old + 2) / 5), r = v;
  if (style == 1) r = o & v;
  else if (style == 2) r = o ^ v;
  else if (style == 3) r = o | v;
  else return (u8)(v * 5);
  return r == o ? old : (u8)(r * 5);
}

__attribute__((section(".far.dot2"))) static u8 dot2(const u8 *src, u32 n) {
  return (u8)((src[n >> 2] >> (6 - ((u16)(n & 3) << 1))) & 3);
}

/* ChangeWindow turns drawing to a buffer of the application, 16 greys, two
 * pixels a byte, which it later puts on the screen as a picture. Only filled
 * rectangles and pictures are drawn there; lines and text are left out. */
static void window_pixel(Ctx *c, s16 x, s16 y, u8 v) {
  u32 n;
  if (x < 0 || y < 0 || (u16)x >= c->window_w || (u16)y >= c->window_h) return;
  n = mul(y, c->window_w) + x;
  if (c->cmap_of == c->window && c->cmap_w == c->window_w && c->cmap_h == c->window_h)
    c->cmap[n] = c->cls;
  if (n & 1) c->window[n >> 1] = (u8)((c->window[n >> 1] & 0xf0) | v);
  else c->window[n >> 1] = (u8)((c->window[n >> 1] & 0x0f) | (v << 4));
}

static void window_fill(Ctx *c, u8 v, s16 x, s16 y, s16 w, s16 h) {
  s16 i, j;
  for (j = 0; j < h && j < 320; j++)
    for (i = 0; i < w && i < 320; i++) window_pixel(c, x + i, y + j, v);
}

static u8 tile_of(Ctx *c, const u8 *src, u16 w, u16 h);
static u8 tile_pixel(const u8 *src, u16 i, u16 j);
__attribute__((section(".far.window_image"))) static void window_image(Ctx *c, const u8 *src, s16 x, s16 y, u16 w, u16 h, int grey, u16 style) {
  u16 i, j;
  u32 n = 0;
  if (!src || w > 320 || h > 320) return;
  c->cls = grey == DOTS4 ? color_of(c, src, w, h) : grey == DOTS1 ? tile_of(c, src, w, h) : 0;
  if (c->cls && (c->cmap_of != c->window || c->cmap_w != c->window_w || c->cmap_h != c->window_h)) {
    u32 size = mul(c->window_w, c->window_h);
    if (c->cmap) MemPtrFree(c->cmap);
    c->cmap = size && size <= 0x8000UL ? MemPtrNew(size) : 0;
    c->cmap_of = 0;
    if (c->cmap) {
      MemSet(c->cmap, size, 0);
      c->cmap_of = c->window;
      c->cmap_w = c->window_w;
      c->cmap_h = c->window_h;
    }
  }
  for (j = 0; j < h; j++) {
    for (i = 0; i < w; i++, n++) {
      u8 v;
      if (grey == DOTS2) {
        u32 at;
        s16 px = x + i, py = y + j;
        u8 old;
        if (px < 0 || py < 0 || (u16)px >= c->window_w || (u16)py >= c->window_h) continue;
        at = mul(py, c->window_w) + px;
        old = (at & 1) ? c->window[at >> 1] & 15 : c->window[at >> 1] >> 4;
        v = mix(old, dot2(src, n), style);
      } else if (grey) v = (n & 1) ? src[n >> 1] & 15 : src[n >> 1] >> 4;
      else if (c->cls) v = tile_pixel(src, i, j);
      else v = (src[n >> 3] >> (7 - (u16)(n & 7))) & 1 ? 15 : 0;
      window_pixel(c, x + i, y + j, v);
    }
  }
  c->cls = 0;
}

static char *number(char *p, char *end, u32 v, u16 base, int negative, u16 width, char pad) {
  char digits[12];
  u16 n = 0;
  do {
    /* long division by hand: there is no libgcc here */
    u32 q = 0;
    u16 d = 0, bit;
    for (bit = 32; bit > 0; bit--) {
      d = (u16)(d << 1 | ((v >> (bit - 1)) & 1));
      if (d >= base) { d -= base; q |= 1UL << (bit - 1); }
    }
    digits[n++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
    v = q;
  } while (v);
  if (negative) digits[n++] = '-';
  while (width > n && p < end) { *p++ = pad; width--; }
  while (n && p < end) *p++ = digits[--n];
  return p;
}

/* SnPrintf with %d %u %x %X %c %s, a width and l; the arguments are 4 bytes. */
__attribute__((section(".mid.format"))) static u16 format(char *out, u32 size, const char *f, const u32 *a) {
  char *p = out, *end;
  if (!out || !size || !f) return 0;
  end = out + size - 1;
  while (*f && p < end) {
    u16 width = 0, most;
    char pad = ' ';
    if (*f != '%') { *p++ = *f++; continue; }
    f++;
    if (*f == '0') pad = '0';
    while (*f >= '0' && *f <= '9') width = (u16)(width * 10 + *f++ - '0');
    most = 0x7fff;              /* %.4s: no more of a string than that */
    if (*f == '.')
      for (f++, most = 0; *f >= '0' && *f <= '9'; f++) most = (u16)(most * 10 + *f - '0');
    while (*f == 'l') f++;
    switch (*f) {
      case 'd': {
        s32 v = (s32)*a++;
        p = number(p, end, v < 0 ? (u32)-v : (u32)v, 10, v < 0, width, pad);
        break;
      }
      case 'u': p = number(p, end, *a++, 10, 0, width, pad); break;
      case 'x': case 'X': p = number(p, end, *a++, 16, 0, width, pad); break;
      case 'c': *p++ = (char)*a++; break;
      case 's': {
        const char *v = (const char *)*a++;
        while (v && *v && p < end && most--) *p++ = *v++;
        break;
      }
      case 0: continue;
      default: *p++ = *f; break;
    }
    f++;
  }
  *p = 0;
  return (u16)(p - out);
}

/* A horizontal or vertical line with only every second point. */
static void dotted(u16 grey, s16 x, s16 y, s16 n, int down) {
  s16 i;
  for (i = 0; i < n && i < 320; i += 2) {
    s16 px = down ? x : x + i, py = down ? y + i : y;
    if (grey) WinDrawLine(px, py, px, py);
    else WinEraseLine(px, py, px, py);
  }
}

__attribute__((section(".mid.box"))) static void box(u16 grey, s16 x, s16 y, s16 w, s16 h) {
  Rect r = { x, y, w, h };
  if (grey) WinDrawRectangle(&r, 0);
  else WinEraseRectangle(&r, 0);
}

__attribute__((section(".mid.line"))) static void line(u16 grey, s16 x1, s16 y1, s16 x2, s16 y2) {
  if (grey) WinDrawLine(x1, y1, x2, y2);
  else WinEraseLine(x1, y1, x2, y2);
}

/* An outline: for each row the widest x inside the ellipse, joined to the
 * row before so that there are no gaps. Only 16 x 16 bit multiplications. */
__attribute__((section(".mid.ellipse"))) static void ellipse(u16 grey, s16 cx, s16 cy, u16 rx, u16 ry, u16 filled) {
  s16 dy, x, prev = -1;
  u32 limit;
  if (rx > 120 || ry > 120) return;
  limit = mul(rx * rx + rx, ry * ry);
  for (dy = (s16)ry; dy >= 0; dy--) {
    x = (s16)rx;
    while (x > 0 && mul(x * x, ry * ry) + mul(dy * dy, rx * rx) > limit) x--;
    if (prev < 0 || filled) {    /* a whole row: the ends, or all when filled */
      line(grey, cx - x, cy - dy, cx + x, cy - dy);
      line(grey, cx - x, cy + dy, cx + x, cy + dy);
    } else {
      s16 from = prev < x ? prev + 1 : x;
      line(grey, cx - x, cy - dy, cx - from, cy - dy);
      line(grey, cx + from, cy - dy, cx + x, cy - dy);
      line(grey, cx - x, cy + dy, cx - from, cy + dy);
      line(grey, cx + from, cy + dy, cx + x, cy + dy);
    }
    prev = x;
  }
}

/* Saved state is kept in the unsaved preferences, one entry per application. */
#define STATE_CREATOR 0x43764153UL /* CvAS */

__attribute__((section(".mid.status"))) static u16 status(Ctx *c, const Status *s, int save) {
  u16 id = (u16)(c->app_id >> 16) ^ (u16)c->app_id;
  u16 n1, n2, size, stored;
  u8 *buf;
  if (!s || s->len1 < 0 || s->len2 < 0) return 0;
  n1 = s->blob1 ? s->len1 : 0;
  n2 = s->blob2 ? s->len2 : 0;
  size = n1 + n2;
  if (!size) return 1;
  if (size < n1 || size > 0x7000) return 0;
  buf = MemPtrNew(size);
  if (!buf) return 0;
  if (save) {
    if (n1) MemMove(buf, s->blob1, n1);
    if (n2) MemMove(buf + n1, s->blob2, n2);
    PrefSetAppPreferences(STATE_CREATOR, id, 1, buf, size, 0);
  } else {
    /* Nothing saved yet is not an error: the blocks stay as they are. */
    stored = size;
    if (PrefGetAppPreferences(STATE_CREATOR, id, buf, &stored, 0) != -1 && stored == size) {
      if (n1) MemMove(s->blob1, buf, n1);
      if (n2) MemMove(s->blob2, buf + n1, n2);
    }
  }
  MemPtrFree(buf);
  return 1;
}

static char *append(char *p, const char *s) {
  while (*s) *p++ = *s++;
  return p;
}

/* Writes the calls not yet done, as hexadecimal numbers, into a memo. It is
 * written at once, as the application may well crash soon after. */
static void write_memo(Ctx *c) {
  static const char digits[16] = "0123456789abcdef";
  void *db, *h = 0;
  char *text, *p, *rec;
  u16 i, n, at, head;

  text = MemPtrNew(MEMO);
  if (!text) return;
  MemSet(text, MEMO, 0);
  p = append(text, "CellVic 진단: ");
  p = append(p, c->name);
  *p++ = '\n';
  head = (u16)(p - text);
  for (i = 0; i < c->nmissing; i++) {
    u16 v = c->missing[i];
    *p++ = digits[v >> 12]; *p++ = digits[(v >> 8) & 15];
    *p++ = digits[(v >> 4) & 15]; *p++ = digits[v & 15];
    *p++ = ' ';
  }

  db = DmOpenDatabaseByTypeCreator(0x44415441UL /* DATA */, 0x6d656d6fUL /* memo */, 3);
  if (!db) {                    /* the memo program was never started */
    DmCreateDatabase(0, "MemoDB", 0x6d656d6fUL, 0x44415441UL, 0);
    db = DmOpenDatabaseByTypeCreator(0x44415441UL, 0x6d656d6fUL, 3);
  }
  if (db) {
    n = DmNumRecords(db);
    for (at = 0; at < n; at++) {        /* the memo of this application */
      h = DmQueryRecord(db, at);
      if (!h) continue;
      rec = MemHandleLock(h);
      for (i = 0; i < head && rec[i] == text[i]; i++) ;
      MemHandleUnlock(h);
      if (i == head) break;
    }
    if (at == n) {
      at = 0xffff;
      h = DmNewRecord(db, &at, MEMO);
    }
    if (h) {
      rec = MemHandleLock(h);
      DmWrite(rec, 0, text, MEMO);
      MemHandleUnlock(h);
      DmReleaseRecord(db, at, 0x0100);
    }
    DmCloseDatabase(db);
  }
  MemPtrFree(text);
}

/* A light grey laid over what is there: the white turns grey, the text stays. */
__attribute__((section(".mid.shade"))) static void shade(s16 x1, s16 y1, s16 x2, s16 y2) {
  u8 old = WinSetForeColor(grey_index(5));
  u16 coords;
  s16 x, y;
  if (x1 < 0) x1 = 0;
  if (y1 < 0) y1 = 0;
  if (x2 > 159) x2 = 159;
  if (y2 > 159) y2 = 159;
  /* pixel by pixel of the screen: letters are finer than the 160 grid */
  coords = WinSetCoordinateSystem(144);     /* double */
  x1 <<= 1; y1 <<= 1;
  x2 = (x2 << 1) + 1; y2 = (y2 << 1) + 1;
  for (y = y1; y <= y2; y++) {
    s16 from = -1;
    for (x = x1; x <= x2 + 1; x++) {
      int white = x <= x2 && WinGetPixel(x, y) == 0;
      if (white && from < 0) from = x;
      if (!white && from >= 0) {
        WinDrawLine(from, y, x - 1, y);
        from = -1;
      }
    }
  }
  WinSetCoordinateSystem(coords);
  WinSetForeColor((u16)old << 8);
}

/* While a whole form is being drawn the names on a highlight are not there
 * yet: the grey goes on afterwards. */
static void highlight(Ctx *c, s16 x1, s16 y1, s16 x2, s16 y2) {
  if (c->laying && c->ngrey < GREYS) {
    s16 *r = c->grey[c->ngrey++];
    r[0] = x1; r[1] = y1; r[2] = x2; r[3] = y2;
  } else {
    shade(x1, y1, x2, y2);
  }
}

static void missing(Ctx *c, u16 sel) {
  u16 i;
  for (i = 0; i < c->nmissing; i++) {
    if (c->missing[i] == sel) return;
  }
  if (c->nmissing >= MISSING) return;
  c->missing[c->nmissing++] = sel;
  write_memo(c);
}

/* CellVic programs may read locals they never set (Vexed compares the board
   with such an array to decide whether blocks fall). On the device the stack
   there holds old non-zero values, so leave the same below us. */
static __attribute__((noinline)) void dirty_stack(void) {
  volatile u32 junk[256];
  u16 i;
  for (i = 0; i < 256; i++) junk[i] = 0x01010101UL;
  (void)junk[0];
}

/* A game may point the LCD controller of the CellVic at a grey buffer of its
 * own and draw there. The core keeps what is written to the registers, and the
 * buffer is copied to the screen when the program waits. */
void *BmpCreate(s16 w, s16 h, u16 depth_high, void *ctab, u16 *err);
void *BmpGetBits(void *b);
u16 BmpDelete(void *b);

__attribute__((section(".far.lcd"))) static void lcd_show(Ctx *c) {
  u32 at;
  u16 depth, err;
  u8 mode;
  void *b;

  if (!c->lcd) return;
  at = *(volatile u32 *)0xFFFFFA00UL;
  mode = *(volatile u8 *)0xFFFFFA20UL;
  depth = mode == 10 ? 4 : mode == 9 ? 2 : 0;
  if (!at || !depth) return;
  b = BmpCreate(160, 160, (u16)(depth << 8), 0, &err);
  if (!b) return;
  MemMove(BmpGetBits(b), (void *)at, depth == 4 ? 12800 : 6400);
  WinDrawBitmap(b, 0, 0);
  BmpDelete(b);
  c->lcd_tick = TimGetTicks();
}

/* Microseconds. The core has a clock that fine; an older application knows
 * only ticks, which are 10000 of them. */
__attribute__((section(".far.fine"))) static u32 fine_time(Ctx *c) {
  u32 t = TimGetTicks();

  if (t - c->lcd_tick >= 5) lcd_show(c);
  if (c->lcd) return *(volatile u32 *)0xFFFFFBF0UL;
  /* ticks * 10000, without a 32 bit multiply */
  return (t << 13) + (t << 10) + (t << 9) + (t << 8) + (t << 4);
}

/* The windows of ShowHelpMessage and ShowAbout. */
#define HELP_TOP 34
#define HELP_ROWS ((140 - HELP_TOP) / LINE)

static void bar(const char *title) {
  Rect r = { 0, 0, 160, 15 };
  erase(0, 0, 160, 160);
  if (title) text(title, 2, 157, 2, 1);
  WinInvertRectangle(&r, 0);
}

static void button(s16 l, s16 r, const char *label) {
  frame(l, 144, r, 157);
  text(label, l + 1, r - 1, 145, 1);
}

/* APPHELPMSG: the caption at 0, then for an application's help (flag 1) the
 * number of subjects (4), the one to start with (5), their names (6) and their
 * texts (10); the other kinds have one text at 4. */
__attribute__((section(".far.help"), noinline)) static u32 show_help(Ctx *c, const u8 *m, u8 flag) {
  const char *const *subjects = 0;
  const char *const *texts = 0;
  const char *msg;
  u16 count = 0, at = 0, top = 0, choosing = 0, i, n, total;
  s16 x, y, row;
  void *under;
  if (!m || flag > 2) return 0;
  if (flag == 1) {
    count = m[4];
    subjects = (const char *const *)be32(m + 6);
    texts = (const char *const *)be32(m + 10);
    if (!count || !subjects || !texts) return 0;
    if (m[5] < count) at = m[5];
    msg = texts[at];
  } else msg = (const char *)be32(m + 4);
  under = save_screen();
  for (;;) {
    const char *p = msg;
    bar((const char *)be32(m));
    total = 0;
    row = flag == 1 ? HELP_TOP : 18;
    while (p && *p) {
      u16 len;
      n = FntWordWrap(p, 152);
      if (!n) break;
      len = n;
      while (len && (p[len - 1] == '\n' || p[len - 1] == ' ' || p[len - 1] == '\r')) len--;
      if (total >= top && total < top + HELP_ROWS) {
        chars(p, len, 4, row);
        row += LINE;
      }
      p += n;
      total++;
    }
    if (flag == 1) {
      frame(2, 17, 157, 30);
      text(subjects[at], 5, 140, 18, 0);
      text("▼", 142, 156, 18, 1);
    }
    if (top) button(4, 30, "▲");
    if (top + HELP_ROWS < total) button(34, 60, "▼");
    button(116, 155, "닫기");
    if (choosing) {             /* the list of subjects, over the text */
      u16 rows = count > 10 ? 10 : count, first = at >= 10 ? at - 9 : 0;
      erase(2, 30, 156, rows * LINE + 3);
      frame(2, 30, 157, 32 + rows * LINE);
      for (i = 0; i < rows; i++) {
        text(subjects[first + i], 5, 154, 32 + i * LINE, 0);
        if (first + i == at) {
          Rect r = { 3, (s16)(32 + i * LINE), 154, LINE };
          WinInvertRectangle(&r, 0);
        }
      }
    }
    if (!tap(c, &x, &y) || c->stopped) break;
    if (choosing) {
      u16 rows = count > 10 ? 10 : count, first = at >= 10 ? at - 9 : 0;
      choosing = 0;
      if (y >= 32 && y < 32 + rows * LINE) {
        at = first + (y - 32) / LINE;
        msg = texts[at];
        top = 0;
      }
      continue;
    }
    if (flag == 1 && y >= 17 && y <= 30) { choosing = 1; continue; }
    if (y < 142) continue;
    if (x >= 116) break;
    if (x <= 31 && top) top = top > HELP_ROWS ? top - HELP_ROWS : 0;
    else if (x >= 33 && x <= 61 && top + HELP_ROWS < total) top += HELP_ROWS;
  }
  restore_screen(c, under);
  return 1;
}

/* The name and, when the converter kept it, the version. */
__attribute__((section(".far.help"), noinline)) static void show_about(Ctx *c) {
  const char *version = resource(0x74766572UL /* tver */, 1000);
  const char *name = c->name;
  s16 x, y;
  void *under = save_screen();
  if (name[0] == 'C' && name[1] == 'v' && name[2] == ' ') name += 3;
  erase(12, 34, 137, 90);
  frame(12, 34, 148, 123);
  text(name, 16, 145, 48, 1);
  text(version, 16, 145, 66, 1);
  frame(62, 103, 98, 116);
  text("닫기", 63, 97, 104, 1);
  while (tap(c, &x, &y) && !c->stopped) {
    if (x >= 62 && x <= 98 && y >= 103 && y <= 116) break;
  }
  restore_screen(c, under);
}

__attribute__((section(".far.cv_call"))) u32 cv_call(Ctx *c, u16 sel, u32 *a) {
  {
    u32 result;
    int done = cvdb_call(&c->cvdb, sel, a, &result);
    if (done == 2) missing(c, sel);
    if (done) return result;
  }
  Comp *p;
  u16 plain = 0;
  switch (sel) {
    case 0x044f: plain = 0x0405; break; /* ClearScreen */
    case 0x0450: plain = 0x0406; break; /* DrawDot */
    case 0x0451: plain = 0x0428; break; /* DrawLine */
    case 0x0452: plain = 0x0407; break; /* DrawHorz */
    case 0x0453: plain = 0x0408; break; /* DrawVert */
    case 0x0454: plain = 0x040c; break; /* ClearRec */
    case 0x0455: plain = 0x0414; break; /* DrawRec */
    case 0x0456: plain = 0x0415; break; /* DrawCircle */
    case 0x0457: plain = 0x0416; break; /* DrawEllipse */
  }
  switch (sel) {
    case 0x073c: return show_help(c, (const u8 *)a[0], (u8)a[1]);
    case 0x051f: show_about(c); return 0;
    case 0x067a: c->tools_off &= ~a[0]; return 0;        /* SystemToolEnable */
    case 0x067b: c->tools_off |= a[0]; return 0;         /* SystemToolDisable */
    case 0x054a: return 0x7fUL & ~c->tools_off;          /* GetSystemToolStatus */
    case 0x0546: return 0;      /* GetAppInfoWithAID: no other application */
    case 0x073d: return 1;      /* RequestToApplication: not found */
    case 0x0559: return c->app_id;                       /* GetOrgAppID */
    case 0x052a: return 1;      /* PowerCtrlEnable: the battery allows it */
    case 0x052b: return 1;      /* PowerCtrlDisable */
    case 0x055d: return 1;      /* IsLcdDeviceOn */
    case 0x073b: return 0;      /* GetPasswordStatus: none is set */
  }
  /* a light grey rectangle is laid over text already drawn, as a highlight */
  if (sel == 0x0454 && !c->window && (u16)a[0] > 0 && (u16)a[0] < 8) {
    highlight(c, (s16)a[1], (s16)a[2], (s16)a[1] + (s16)a[3] - 1, (s16)a[2] + (s16)a[4] - 1);
    return 0;
  }
  if (plain) {
    sel = plain;
    a[0] = (u16)a[0] >= 8;
  }
  if (c->window) {
    switch (sel) {
      case 0x0405: /* ClearScreen */
        window_fill(c, (u16)a[0] ? 15 : 0, 0, 0, c->window_w, c->window_h);
        return 0;
      case 0x040c: /* ClearRec */
        window_fill(c, (u16)a[0] ? 15 : 0, (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[4]);
        return 0;
      case 0x0414: /* DrawRec: only a filled one */
        if (c->fill) window_fill(c, (u16)a[0] ? 15 : 0, (s16)a[1], (s16)a[2],
                                 (s16)a[3] - (s16)a[1] + 1, (s16)a[4] - (s16)a[2] + 1);
        return 0;
      case 0x0409: /* PutRec */
        window_image(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], DOTS1, 0);
        return 0;
      case 0x0448: /* PutImage */
        window_image(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4],
                     (u16)a[6] == 2 ? DOTS4 : (u16)a[6] == 1 ? DOTS2 : DOTS1, (u16)a[5]);
        return 0;
      case 0x0406: case 0x0407: case 0x0408: case 0x0415: case 0x0416:
      case 0x0428: case 0x063c: /* lines, shapes and text: not in a buffer yet */
        return 0;
    }
  }
  switch (sel) {
    /* Puzzle Bobble gives the number 160 where the old width and height are
     * to be written: anything that low is not an address. */
    case 0x0422: /* ChangeWindow(buffer, width, height, &old, &old width, &old height) */
      if (a[3]) *(u32 *)a[3] = (u32)c->window;  /* 0 stands for the screen */
      if (a[4] >= 0x1000) *(u16 *)a[4] = c->window ? c->window_w : 160;
      if (a[5] >= 0x1000) *(u16 *)a[5] = c->window ? c->window_h : 160;
      c->window = (u8 *)a[0];
      c->window_w = (u16)a[1];
      c->window_h = (u16)a[2];
      return 0;
    case 0x0516: /* RefFineTimeRead, taken to be in microseconds */
      return fine_time(c);
    case 0x0518: /* RefFineTimeDiff(begin, end) */
      return a[1] - a[0];
    case 0x0306: /* SystemHandleEvent */
    case 0x0317: /* MenuHandleEvent */
      return 0;
    case 0x062b: /* GUIInit */
      return 1;
    case 0x030e: /* FormGo */
      post(c, FORMLOADEVENT, (u16)a[0], 0);
      return 1;
    case 0x030f: /* FormNew(id) */
      {
        const u8 *f = resource(0x43565866UL /* CVXf */, (u16)a[0]);
        if (f) c->form = f;     /* an unknown id keeps the present one */
      }
      c->down = 0;
      c->dialog = 0;
      load_form(c);
      return 1;
    case 0x030d: { /* ButtonGroupGetSelectedButtonID(group) */
      u16 j;
      for (j = 0; j < c->count; j++) {
        u16 type = c->comp[j].type;
        if (type != PUSHBUTTONC && type != RADIOBUTTONC) continue;
        if (be16(c->obj[j] + 28) != (u16)a[0]) continue;
        if (c->obj[j][10] || c->selected == j + 1) return c->comp[j].id;
      }
      return 0;
    }
    case 0x0310: /* FormSetEventHandler */
      c->handler = a[0];
      return 0;
    case 0x0202: /* ActiveAreaEnable(&id, code, mode, x1, y1, x2, y2) */
      {
        u16 i;
        if (!a[0]) return 1;
        for (i = 0; i < AREAS && c->area[i].on; i++) {}
        if (i == AREAS) return 1;
        c->area[i].id = 0x41410000UL | ++c->areas_made;
        c->area[i].x1 = (s16)a[3]; c->area[i].y1 = (s16)a[4];
        c->area[i].x2 = (s16)a[5]; c->area[i].y2 = (s16)a[6];
        c->area[i].on = 1;
        c->area[i].suspended = 0;
        c->area[i].depth = (u8)c->depth;
        *(u32 *)a[0] = c->area[i].id;
        return 0;
      }
    case 0x0203: /* ActiveAreaSuspend(id, flag) */
    case 0x0204: /* ActiveAreaDisable(id) */
      {
        u16 i = area_index(c, a[0]);
        if (!i) return 1;
        if (sel == 0x0204) c->area[i - 1].on = 0;
        else c->area[i - 1].suspended = (u8)a[1] != 0;
        return 0;
      }
    case 0x0205: /* ActiveAreaRead(id, &x1, &y1, &x2, &y2) */
      {
        u16 i = area_index(c, a[0]);
        if (!i) return 1;
        if (a[1]) *(s16 *)a[1] = c->area[i - 1].x1;
        if (a[2]) *(s16 *)a[2] = c->area[i - 1].y1;
        if (a[3]) *(s16 *)a[3] = c->area[i - 1].x2;
        if (a[4]) *(s16 *)a[4] = c->area[i - 1].y2;
        return 0;
      }
    case 0x0311: /* FormDraw */
      draw_all(c);
      return 0;
    case 0x0312: /* FormDispatchEvent */
      if (c->handler) {
        dirty_stack();
        ((s32 (*)(u32))c->handler)(a[0]);
      }
      return 0;
    case 0x0313: /* FormFree */
      if (c->depth) {
        pop_level(c);
      } else {
        c->count = 0;
        c->loaded = 0;
        c->handler = 0;
      }
      return 0;
    case 0x0314: /* FormGetComponentPtr */
      {
        u16 i = index_of(c, a[0]);
        return i ? (u32)c->obj[i - 1] : 0;
      }
    case 0x036b: /* DBoxNew(id) */
      {
        const u8 *f = resource(0x43565866UL /* CVXf */, (u16)a[0]);
        if (!f || c->depth >= LEVELS) return 0;
        push_level(c);
        c->form = f;
        c->dialog = 1;
        c->down = 0;
        load_form(c);
        return 1;
      }
    case 0x036a: /* DBoxDo(id): its own loop until the dialog is closed */
      {
        CvEvent ev;
        draw_all(c);
        for (;;) {
          event_get(c, &ev);
          if (c->handler) {
            dirty_stack();
            ((s32 (*)(CvEvent *))c->handler)(&ev);
          }
          if (ev.type == DBOXCLOSEEVENT || ev.type == APPSTOPEVENT) break;
        }
        return 0;
      }
    case 0x0726: /* DBoxSetDrawCallback(function) */
      c->drawer = a[0];
      return 0;
    case 0x0524: /* EventPutDBoxCloseEvent */
      post(c, DBOXCLOSEEVENT, 0, 0);
      return 0;
    case 0x0602: /* EventPut(event) */
      {
        const CvEvent *ev = (const CvEvent *)a[0];
        u16 tail = c->tail;
        if (!ev) return 0;
        if (ev->type == KEYBOARDEVENT && posted_key(c, (u8)(ev->data >> 8))) return 1;
        post(c, (u16)ev->type, ev->object, ev->data);
        if (tail != c->tail) c->queue[tail].more = *(const u16 *)ev->rest;
        return 1;
      }
    case 0x073e: /* ChangeToApplication(id, command, parameter): 1 is the
                    home screen; other programs cannot be started */
      if (a[0] == 1) c->stopped = 1;
      return 0;
    case 0x0365: /* TableSetDrawCallback(table, function) */
      p = component(c, a[0]);
      if (p && p->type == TABLEC) {
        *(u32 *)(c->obj[p - c->comp] + 40) = a[1];
        draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x0632: /* TableGetRegion(table, row, column, region) */
      p = component(c, a[0]);
      if (!p || p->type != TABLEC || !a[3] || (u8)a[2] >= 10) return 0;
      cell_region(c->obj[p - c->comp], (u8)a[1], (u8)a[2], (u8 *)a[3]);
      return 1;
    case 0x0525: /* TableInvCell(id, row, column, left, top, width, height) */
      {
        u16 i = index_of(c, a[0]);
        u8 r[4];
        Rect q;
        if (!i || c->comp[i - 1].type != TABLEC || (u8)a[2] >= 10) return 0;
        cell_region(c->obj[i - 1], (u8)a[1], (u8)a[2], r);
        q.x = r[0] + (signed char)a[3];
        q.y = r[1] + (signed char)a[4];
        q.w = r[2] - r[0] + 1 + (signed char)a[5];
        q.h = r[3] - r[1] + 1 + (signed char)a[6];
        WinInvertRectangle(&q, 0);
        return 0;
      }
    case 0x040d: /* InvRec(x, y, width, height) */
      {
        Rect q = { (s16)a[0], (s16)a[1], (s16)a[2], (s16)a[3] };
        WinInvertRectangle(&q, 0);
        return 0;
      }
    case 0x0725: /* FontShrinkDrawString(region, text, align) */
      {
        const u8 *r = (const u8 *)a[0];
        if (r) aligned((const char *)a[1], r[0], r[1] + (r[3] - r[1] + 1 - 11) / 2, r[2], (u8)a[2]);
        return 0;
      }
    case 0x063d: /* FMGetStringWidth(text) */
      return a[0] ? width_in(c, (const char *)a[0], StrLen((const char *)a[0])) : 0;
    case 0x063a: /* FMSetTextAttribute(grey, style, underline): style 4 is the
                    reversed one; the others look the same here */
      c->reverse = (u8)a[1] == 4;
      return 0;
    case 0x063b: /* FMDrawChar(x, y, code) */
      {
        char one[3];
        u16 code = (u16)a[2];
        if (code > 255) { one[0] = (char)(code >> 8); one[1] = (char)code; one[2] = 0; }
        else { one[0] = (char)code; one[1] = 0; }
        if (!c->window) {
          chars_in(c, one, StrLen(one), (s16)a[0], (s16)a[1]);
          color_text(c, (s16)a[0], (s16)a[1]);
        }
        return 0;
      }
    case 0x0640: /* FMTruncateString(text, width, out, &rest) */
      return cut(c, (const char *)a[0], (s16)a[1], (char *)a[2], (const char **)a[3], 0);
    case 0x037d: /* FontShrinkString(text, out, width, font, dotted) */
      {
        u8 was = c->small;
        c->small = (u8)a[3] == 0;
        cut(c, (const char *)a[0], (s16)a[2], (char *)a[1], 0, (u8)a[4] != 0);
        c->small = was;
        return 0;
      }
    case 0x0732: /* TextFieldSetBuffer(field, text) */
    case 0x065e: /* ListSetList(list, count, chosen, strings, draw) */
      {
        u16 i;
        for (i = 0; i < c->count; i++)
          if (c->obj[i] == (u8 *)a[0]) break;
        if (i == c->count) return 0;
        if (sel == 0x0732 && c->comp[i].type == TEXTFIELDC) {
          u16 k;                        /* a new text is read from its top */
          for (k = 0; k < c->count; k++)
            if (c->comp[k].type == SCROLLBARC && be16(c->obj[k] + 16) == c->comp[i].id)
              *(u16 *)(c->obj[k] + 18) = 0;
          *(u32 *)(c->obj[i] + 16) = a[1];
          draw(c, i);
        } else if (sel == 0x065e && c->comp[i].type == LISTC) {
          c->obj[i][17] = (u8)a[1];
          c->obj[i][18] = 0;
          c->obj[i][19] = (u8)a[2];
          *(u32 *)(c->obj[i] + 20) = a[3];
          if ((u8)a[4]) draw(c, i);
        }
        return 0;
      }
    case 0x0651: /* ComponentSetVisible(component, draw) */
    case 0x0652: /* ComponentSetInvisible(component, clear) */
      p = component(c, a[0]);
      if (p) {
        u16 i = (u16)(p - c->comp);
        c->obj[i][8] = sel == 0x0651;
        if ((u8)a[1]) {
          if (sel == 0x0651) draw(c, i);
          else erase(p->left, p->top, p->right - p->left + 1, p->bottom - p->top + 1);
        }
      }
      return 0;
    case 0x0650: /* ComponentIsVisible(component) */
      p = component(c, a[0]);
      return p ? c->obj[p - c->comp][8] : 0;
    case 0x0339: /* CheckBoxSelectOn */
    case 0x033a: /* CheckBoxSelectOff */
    case 0x032c: /* RadioButtonSelectOn */
    case 0x032d: /* RadioButtonSelectOff */
    case 0x0332: /* PushButtonSelectOn */
    case 0x0333: /* PushButtonSelectOff */
      p = component(c, a[0]);
      if (p) {
        {
          int on = sel != 0x033a && sel != 0x032d && sel != 0x0333;
          c->obj[p - c->comp][10] = on;
          if (!on && c->selected == (u16)(p - c->comp) + 1) c->selected = 0;
          if (on) select_one(c, (u16)(p - c->comp));
        }
        draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x033f: /* FieldEditSetBuffer(field, buffer, size) */
      p = component(c, a[0]);
      if (p && p->type == FIELDEDITC) {
        u8 *o = c->obj[p - c->comp];
        *(u16 *)(o + 18) = (u16)a[2];
        *(u16 *)(o + 20) = a[1] ? StrLen((const char *)a[1]) : 0;
        *(u32 *)(o + 22) = a[1];
        cursor_to_rear(o);
        draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x0638: /* FormSetFocus(id) */
      focus(c, index_of(c, a[0]));
      return 1;
    case 0x035d: /* ComponentFocusOn(component) */
    case 0x035e: /* ComponentFocusOff(component) */
      p = component(c, a[0]);
      focus(c, p && sel == 0x035d ? (u16)(p - c->comp) + 1 : 0);
      return 0;
    case 0x0639: /* FMSetFont(font): 0 is the small one, the others are ours */
      c->small = (u8)a[0] == 0;
      return 0;
    case 0x0566: /* FieldEditSetCursorToRear(field) */
      p = component(c, a[0]);
      if (p && p->type == FIELDEDITC) cursor_to_rear(c->obj[p - c->comp]);
      return 0;
    case 0x0529: /* SetRepeatKeyPeriod */
    case 0x077b: /* SystemSoundOn */
      return 0;
    case 0x0520: { /* ConvDateString(text, year, month, day) */
      u32 parts[3];
      parts[0] = (u16)a[1];
      parts[1] = (u16)a[2];
      parts[2] = (u16)a[3];
      /* the date format a CellVic starts with */
      if (a[0]) format((char *)a[0], 16, "%d년%d월%d일", parts);
      return 0;
    }
    case 0x056c: /* FieldEditBufferRefresh(field) */
      p = component(c, a[0]);
      if (p && p->type == FIELDEDITC) {
        u8 *o = c->obj[p - c->comp];
        *(u16 *)(o + 20) = be32(o + 22) ? StrLen((const char *)be32(o + 22)) : 0;
        cursor_to_rear(o);
        draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x0643: { /* DecodeDate(date, &year, &month, &day) */
      u16 y, m, d;
      cv_date_parts(a[0], &y, &m, &d);
      if (a[1]) *(u16 *)a[1] = y;
      if (a[2]) *(u16 *)a[2] = m;
      if (a[3]) *(u16 *)a[3] = d;
      return 0;
    }
    case 0x0659: /* GRDrawSimpleMsgBox(region, text) */
    case 0x065d: /* GRDrawSimpleVariableMsgBox(region, text, flag) */
      if (a[0]) note_box((const u8 *)a[0], (const char *)a[1], sel == 0x065d);
      return 0;
    case 0x0316: /* MsgBoxDo(kind, caption, message, buttons): */
      return message(c, (const char *)a[1], (const char *)a[2], (u16)a[3]);
    case 0x0738: /* OpenEditGroupName(group, table, &index, &count, names, title) */
      return edit_groups(c, (u16)a[1], (u32 *)a[3], (char **)a[4], (const char *)a[5]);
    case 0x0676: /* OpenSelectDate(title, year, month, day, &date) */
      return select_date(c, (const char *)a[0], (u16)a[1], (u16)a[2], (u16)a[3], (u32 *)a[4]);
    case 0x0368: /* PopupDo */
      popup(c);
      return 0;
    case 0x0369: /* PopupSetList(component, count, preset, list) */
      p = component(c, a[0]);
      c->popup = p ? (u16)(p - c->comp) + 1 : 0;
      c->nitems = (u8)a[1];
      c->preset = (u8)a[2];
      c->items = (const char *const *)a[3];
      return 0;
    case 0x036f: /* GenericButtonSetLabel(component, text, draw) */
      p = component(c, a[0]);
      if (p) {
        /* a string made on the stack is gone by the next redraw: keep a copy */
        p->label = keep_label(c->copy + (u16)(p - c->comp), (const char *)a[1]);
        *(u32 *)(c->obj[p - c->comp] + 20) = (u32)p->label;
        if ((u8)a[2]) { draw(c, (u16)(p - c->comp)); }
      }
      return 0;
    case 0x0104: /* MoveBlock(source, destination, size) */
      if (a[0] && a[1] && a[2]) MemMove((void *)a[1], (const void *)a[0], a[2]);
      return 0;
    case 0x0118: /* Lmalloc */
    case 0x051a: /* sLmalloc */
      return (u32)allocate(a[0], 0);
    case 0x0119: /* Lcalloc(size) */
    case 0x051c: /* sLcalloc */
      return (u32)allocate(a[0], 1);
    case 0x011a: /* Lrealloc */
    case 0x051b: /* sLrealloc */
      return (u32)reallocate((void *)a[0], a[1]);
    case 0x011b: /* Lfree */
    case 0x0519: /* sLfree */
      if (a[0]) MemPtrFree((void *)a[0]);
      return 0;
    case 0x035c: /* ComponentDraw(component) */
      p = component(c, a[0]);
      if (p) draw(c, (u16)(p - c->comp));
      return 0;
    case 0x0649: /* strx_printv(&length, out, size, format, va_list) */
      {
        u16 n = format((char *)a[1], a[2], (const char *)a[3], (const u32 *)a[4]);
        if (a[0]) *(u32 *)a[0] = n;
      }
      return 0;
    case 0x035b: /* LabelSetLabel(component, text, draw) */
      p = component(c, a[0]);
      if (p) {
        p->label = keep_label(c->copy + (u16)(p - c->comp), (const char *)a[1]);
        if ((u8)a[2]) draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x0405: /* ClearScreen(grey) */
      box((u16)a[0], 0, 0, 160, 160);
      return 0;
    case 0x0409: /* PutRec(bitmap, x, y, width, height, style, invert) */
      if ((u16)a[6] == 0 &&
          put_tile(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4]))
        return 0;
      if ((u16)a[6] != 0 ||
          !put_kept(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], 0))
        put_rec((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[3], (u16)a[6] != 0);
      return 0;
    case 0x040c: /* ClearRec(grey, x, y, width, height, style) */
      box((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[4]);
      return 0;
    case 0x0513: /* RefTimeRead, taken to be in milliseconds */
      if (TimGetTicks() - c->lcd_tick >= 5) lcd_show(c);
      SysTaskDelay(1);
      {
      u32 t = TimGetTicks();
      return (t << 3) + (t << 1);
    }
    case 0x0515: /* RefTimeDiff(begin, end) */
      return a[1] - a[0];
    case 0x0503: { /* DateTimeRead(&year, &month, &date, &hour, &minute, &second) */
      DateTimeType dt;
      TimSecondsToDateTime(TimGetSeconds(), &dt);
      if (a[0]) *(u16 *)a[0] = (u16)dt.year;
      if (a[1]) *(u16 *)a[1] = (u16)dt.month;
      if (a[2]) *(u16 *)a[2] = (u16)dt.day;
      if (a[3]) *(u16 *)a[3] = (u16)dt.hour;
      if (a[4]) *(u16 *)a[4] = (u16)dt.minute;
      if (a[5]) *(u16 *)a[5] = (u16)dt.second;
      return 0;
    }
    case 0x0644: /* EncodeDate(year, month, day) */
      return cv_day_number((u16)a[0], (u16)a[1], (u16)a[2]);
    case 0x0645: /* DayInWeek(year, month, day) */
      return day_in_week((u16)a[0], (u16)a[1], (u16)a[2]);
    case 0x0646: /* DaysInMonth(year, month) */
      return days_in_month((u16)a[0], (u16)a[1]);
    case 0x0648: /* SolarToLunarDay(date, &year, &month, &day, &leap) */
      return solar_to_lunar(a[0], (u16 *)a[1], (u16 *)a[2], (u16 *)a[3], (u8 *)a[4]) ? 1 : 0;
    case 0x052c: /* GetCurAppID */
      return c->app_id;
    case 0x0545: /* SnPrintf(buffer, size, format, ...) */
      return format((char *)a[0], a[1], (const char *)a[2], a + 3);
    case 0x063c: /* FMDrawString(x, y, text) */
      if (a[2]) {
        a[1] = (u32)inside_box(c, (s16)a[0], (s16)a[1]);
        chars_in(c, (const char *)a[2], StrLen((const char *)a[2]), (s16)a[0], (s16)a[1]);
        color_text(c, (s16)a[0], (s16)a[1]);
        if (c->laying && c->reverse && StrLen((const char *)a[2]) < (s16)sizeof(c->late.text)) {
          MemMove(c->late.text, (const void *)a[2], StrLen((const char *)a[2]) + 1);
          c->late.x = (s16)a[0];
          c->late.y = (s16)a[1];
          c->late.small = c->small;
        }
      }
      return 0;
    case 0x0406: /* DrawDot(grey, x, y, style) */
      line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[1], (s16)a[2]);
      return 0;
    case 0x0407: /* DrawHorz(grey, x, y, width, dots, style) */
      if (!(u16)a[3]) return 0;
      if ((u16)a[4]) dotted((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], 0);
      else line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[1] + (s16)a[3] - 1, (s16)a[2]);
      return 0;
    case 0x0408: /* DrawVert(grey, x, y, height, dots, style) */
      if (!(u16)a[3]) return 0;
      if ((u16)a[4]) dotted((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], 1);
      else line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[1], (s16)a[2] + (s16)a[3] - 1);
      return 0;
    case 0x0428: /* DrawLine(grey, x1, y1, x2, y2, dots, style) */
      line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[4]);
      return 0;
    case 0x0425: /* SetPatternFill(on, back grey, border, space): plain fill only */
      c->fill = (u16)a[0];
      c->back = c->border = 0;
      return 0;
    case 0x045a: /* SetPatternFill4(mode, back grey, border, space) */
      c->fill = (u16)a[0];
      c->back = (u16)a[1];
      c->border = (u16)a[2];
      c->space = (u16)a[3];
      return 0;
    case 0x0636: /* GetPatternFill(&mode, &back, &border, &space) */
      if (a[0]) *(u16 *)a[0] = c->fill;
      if (a[1]) *(u16 *)a[1] = c->back;
      if (a[2]) *(u16 *)a[2] = c->border;
      if (a[3]) *(u16 *)a[3] = c->space;
      return 0;
    case 0x0414: /* DrawRec(grey, x1, y1, x2, y2, dots, style) */
      /* EXOR_STYLE: the same call again takes the frame away. The corners
       * belong to the top and bottom, or they would be inverted twice. */
      if ((u16)a[6] == 2) {
        s16 x1 = (s16)a[1], y1 = (s16)a[2], x2 = (s16)a[3], y2 = (s16)a[4];
        if (c->fill) {
          Rect q = { x1, y1, x2 - x1 + 1, y2 - y1 + 1 };
          WinInvertRectangle(&q, 0);
        } else {
          WinInvertLine(x1, y1, x2, y1);
          if (y2 > y1) WinInvertLine(x1, y2, x2, y2);
          if (y2 > y1 + 1) {
            WinInvertLine(x1, y1 + 1, x1, y2 - 1);
            if (x2 > x1) WinInvertLine(x2, y1 + 1, x2, y2 - 1);
          }
        }
        return 0;
      }
      /* a light grey laid over what is there: shown as a frame */
      if (c->fill == 4 && c->back > 0 && c->back < 8) {
        highlight(c, (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[4]);
        return 0;
      }
      if (c->fill) {
        box((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3] - (s16)a[1] + 1, (s16)a[4] - (s16)a[2] + 1);
        return 0;
      }
      line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[2]);
      line((u16)a[0], (s16)a[1], (s16)a[4], (s16)a[3], (s16)a[4]);
      line((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[1], (s16)a[4]);
      line((u16)a[0], (s16)a[3], (s16)a[2], (s16)a[3], (s16)a[4]);
      return 0;
    case 0x0415: /* DrawCircle(grey, x, y, radius, style) */
      ellipse((u16)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[3], c->fill);
      return 0;
    case 0x0416: /* DrawEllipse(grey, x, y, x radius, y radius, style) */
      ellipse((u16)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], c->fill);
      return 0;
    case 0x0601: /* EventGet */
      lcd_show(c);
      return event_get(c, (CvEvent *)a[0]);
    case 0x0741: /* SetAppStatusInfo */
      return status(c, (const Status *)a[0], 1);
    case 0x0742: /* GetAppStatusInfo */
      return status(c, (const Status *)a[0], 0);
    case 0x077d: /* InitASIBlock */
      if (a[0]) MemSet((void *)a[0], sizeof(Status), 0);
      return 0;
    /* 0448-0459 are the 16 grey versions of the drawing calls. They are not in
     * the SDK headers; the accounts program picks one or the other. */
    case 0x0448: /* PutImage(picture, x, y, width, height, style, type) */
      if (put_kept(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4],
                   (u16)a[6] == 2 ? DOTS4 : (u16)a[6] == 1 ? DOTS2 : DOTS1)) {
        return 0;
      } else if ((u16)a[6] == 1) {     /* four greys */
        put_greys4((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[5]);
      } else if ((u16)a[6] == 2) {     /* 16 greys */
        if (!put_colored(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4]))
          put_image((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4]);
      } else {                  /* 1 bit */
        put_rec((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[3], 0);
      }
      return 0;
    case 0x040a: /* SaveRec(bitmap, x, y, width, height, invert): one bit a
                  * dot, rows following each other as PutRec reads them */
      save_image((u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], 0);
      if ((u16)a[5] == 0) {
        keep_dots(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], 0);
      } else if (a[0] && (u16)a[3] <= 160 && (u16)a[4] <= 160) {
        u16 k, n = (u16)((mul((u16)a[3], (u16)a[4]) + 7) >> 3);
        for (k = 0; k < n; k++) ((u8 *)a[0])[k] ^= 0xff;
      }
      return 0;
    case 0x0449: /* SaveImage(picture, x, y, width, height, type) */
      {
        int kind = (u16)a[5] == 2 ? DOTS4 : (u16)a[5] == 1 ? DOTS2 : DOTS1;
        save_image((u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], kind);
        keep_dots(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], kind);
      }
      return 0;
    case 0x0547: /* GetOSVersion: programs use their greys only on 1.5. One
                  * reads the last three characters as a number, above 1.49 */
      return (u32)"ver 1.50";
    case 0x0743: /* TimeoutPeriodic(id, milliseconds) */
      return timer_start(c, (u32 *)a[0], a[1], 1);
    case 0x0744: /* TimeoutId(id, milliseconds, periodic) */
      return timer_start(c, (u32 *)a[0], a[1], (u16)a[2]);
    case 0x0745: /* KillTimerId(id) */
      if (a[0] >= 1 && a[0] <= TIMERS) c->timer[(u16)a[0] - 1].active = 0;
      return 0;
    default:     /* not done yet: noted in a memo */
      missing(c, sel);
      return 0;
  }
}

/* moveq #n,d0; trap #k; rts; nop -> jsr trampoline; .word (k << 8 | n) */
static void patch_calls(u8 *image, u32 text_size, u32 trampoline) {
  u32 i;
  for (i = 0; i + 8 <= text_size; i += 2) {
    /* not image + i: with -mshort the compiler cuts an offset added to a
     * pointer down to 16 bits, and programs go past 32 KB */
    u8 *s = (u8 *)((u32)image + i);
    u16 sel;
    if (s[0] != 0x70 || s[2] != 0x4e || s[3] < 0x41 || s[3] > 0x47 || be16(s + 4) != 0x4e75) continue;
    sel = (u16)((s[3] & 7) << 8 | s[1]);
    *(u16 *)s = 0x4eb9;
    *(u32 *)(s + 2) = trampoline;
    *(u16 *)(s + 6) = sel;
    i += 6;
  }
}

/* PumpkinOS clears the locals which "link.w a6,#-n" allocates. CellVic does
 * not, and programs lean on what is left there (Vexed). In the program that
 * instruction becomes "bsr.w" to a stub below the image which does the same
 * without clearing. Functions too far from the stubs keep the instruction. */
#define LINKS 48
#define STUB 12

static u16 link_size(const u8 *s) {
  u16 d;
  if (s[0] != 0x4e || s[1] != 0x56) return 0;
  d = be16(s + 2);
  return (d >= 0xc000 && !(d & 1)) ? d : 0;
}

static void keep_locals(u8 *image, u32 text_size) {
  u16 sizes[LINKS], n = 0, k, d;
  u32 i;
  u8 *stubs = (u8 *)((u32)image - (u32)LINKS * STUB);
  for (i = 0; i + 4 <= text_size && i < 0x8000UL - LINKS * STUB - 2; i += 2) {
    u8 *s = (u8 *)((u32)image + i);
    if (!(d = link_size(s))) continue;
    for (k = 0; k < n && sizes[k] != d; k++) ;
    if (k == n) {
      u16 *t;
      if (n == LINKS) continue;
      sizes[n++] = d;
      t = (u16 *)((u32)stubs + (u32)k * STUB);
      t[0] = 0x2057;            /* movea.l (sp),a0 */
      t[1] = 0x2e8e;            /* move.l a6,(sp) */
      t[2] = 0x2c4f;            /* movea.l sp,a6 */
      t[3] = 0x4fef;            /* lea d(sp),sp */
      t[4] = d;
      t[5] = 0x4ed0;            /* jmp (a0) */
    }
    *(u16 *)s = 0x6100;         /* bsr.w */
    *(u16 *)(s + 2) = (u16)((u32)stubs + (u32)k * STUB - ((u32)s + 2));
  }
}

static void run(void) {
  const u32 *meta = resource(0x4356586dUL /* CVXm */, 1000);
  const u8 *reloc = resource(0x43565872UL /* CVXr */, 1000);
  const u8 *form = resource(0x43565866UL /* CVXf */, 1000);
  u32 text_size, load_size, total, i, relocs, text_relocs;
  void *palm_form;
  u8 *image;
  Ctx *c;

  if (!meta || !reloc || !form) return;
  text_size = meta[0];
  load_size = text_size + meta[1];
  total = load_size + meta[2];
  text_relocs = meta[3] / 8;
  relocs = text_relocs + meta[4] / 8;
  c = MemPtrNew(sizeof(Ctx));
  image = MemPtrNew(total + (u32)LINKS * STUB);
  if (!c || !image) return;
  image = (u8 *)((u32)image + (u32)LINKS * STUB);
  MemSet(c, sizeof(Ctx), 0);
  load_colors(c);
  MemSet(image, total, 0);
  for (i = 0; i < load_size; i += 0x8000UL) { /* CVXt 1000, 1001 ...: 32 KB each */
    const u8 *piece = resource(0x43565874UL /* CVXt */, 1000 + (u16)(i >> 15));
    if (!piece) return;
    MemMove((u8 *)((u32)image + i), piece,
            load_size - i < 0x8000UL ? load_size - i : 0x8000UL);
  }
  c->image = image;
  {                             /* an older application has no registers */
    u32 v = 0;
    if (!FtrGet(0x506b4c43UL /* PkLC */, 0, &v) && v) c->lcd = 1;
  }
  c->form = form;
  c->app_id = meta[5];
  c->name = resource(0x7441494eUL /* tAIN */, 1000);
  if (!c->name) c->name = "?";

  for (i = 0; i < relocs; i++) {
    const u8 *entry = (const u8 *)((u32)reloc + i * 8);
    u32 at = be32(entry) + (i < text_relocs ? 0 : text_size);
    /* only 32 bit absolute ones; PC relative branches are right as they are */
    if ((entry[7] & 0xe0) != 0x40) continue;
    if (at + 4 <= load_size) *(u32 *)((u32)image + at) += (u32)image;
  }
  *(u16 *)c->trampoline = 0x227c;       /* move.l #c,a1 */
  *(u32 *)(c->trampoline + 2) = (u32)c;
  *(u16 *)(c->trampoline + 6) = 0x4ef9; /* jmp cvdisp */
  *(u32 *)(c->trampoline + 8) = (u32)&cvdisp;
  patch_calls(image, text_size, (u32)c->trampoline);
  keep_locals(image, text_size);

  /* An empty Palm form under everything, so that the system has one. */
  palm_form = FrmNewForm(1000, 0, 0, 0, 160, 160, 0, 0, 0, 0);
  if (palm_form) {
    FrmSetActiveForm(palm_form);
    FrmDrawForm(palm_form);
  }
  /* A CellVic program stays in memory, so what it sets up when it is installed
   * (some do their first level there) is there at every later start. Here the
   * program is loaded anew each time: AppMain(REQ_INITDB, 0) comes first.
   * The databases are shut to that call: some would ask to delete what is
   * there, or write into memory that only a normal start sets up. */
  c->cvdb.app_id = c->app_id;
  c->cvdb.shut = 1;
  ((s32 (*)(s32, s32))image)(3, 0);
  c->cvdb.shut = 0;
  /* the data files which came with the program */
  for (i = 0; ; i++) {
    const u8 *data = resource(0x43565864UL /* CVXd */, (u16)(1000 + i));
    if (!data) break;
    {
      u32 file = (u32)data;
      cv_call(c, CVDB_IMPORT, &file);
    }
  }
  ((s32 (*)(s32, s32))image)(0, 0);     /* AppMain(NORMAL_START, 0) */
  cvdb_close(&c->cvdb);
  while (c->depth) {
    Level *l = c->level[--c->depth];
    if (l->mem) MemPtrFree(l->mem);
    MemPtrFree(l);
  }
  if (c->mem) MemPtrFree(c->mem);
  if (palm_form) FrmDeleteForm(palm_form);
  MemPtrFree((u8 *)((u32)image - (u32)LINKS * STUB));
  MemPtrFree(c);
}

__attribute__((section(".text.start"))) u32 start(void) {
  s16 *info = 0;
  void *prev = 0, *globals = 0;

  if (SysAppStartup(&info, &prev, &globals) || !info) return 0;
  if (info[0] == 0) run();      /* a normal launch; not reset, sync, find... */
  SysAppExit(info, prev, globals);
  return 0;
}
