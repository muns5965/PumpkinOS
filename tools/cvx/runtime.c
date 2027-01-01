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
void *DmGet1Resource(u32 type, u16 id);
u8 SysHandleEvent(void *event);
void EvtGetEvent(void *event, s32 timeout);
void WinDrawChars(const char *s, s16 len, s16 x, s16 y);
#include "cvdb.h"

typedef struct { s16 x, y, w, h; } Rect;
void WinEraseRectangle(const Rect *r, u16 corner);
void WinInvertRectangle(const Rect *r, u16 corner);
void WinDrawLine(s16 x1, s16 y1, s16 x2, s16 y2);
s16 FntCharsWidth(const char *s, s16 len);
u16 FntWordWrap(const char *s, u16 width);
u16 StrLen(const char *s);
void *FrmNewForm(u16 id, const char *title, s16 x, s16 y, s16 w, s16 h, u16 modal, u16 def, u16 help, u16 menu);
void FrmSetActiveForm(void *form);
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
u32 TimGetTicks(void);
u8 WinGetPixel(s16 x, s16 y);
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
#define appStopEvent 22
typedef struct { s16 type; u8 penDown, tapCount; s16 x, y; u8 data[16]; } PalmEvent;

/* CellVic event numbers (Guiall.h) */
#define PENDOWNEVENT 3
#define PENUPEVENT 4
#define FORMLOADEVENT 9
#define COMPONENTSELECTEVENT 16
#define POPUPCLOSEEVENT 29
#define APPSTOPEVENT 42
#define TIMEOUTEVENT 34
typedef struct { u32 type; u16 object; u16 data; u8 rest[8]; } CvEvent;

#define BUTTONC 1
#define POPUPTRIGGERC 2
#define PUSHBUTTONC 5
#define LABELC 11
#define CANVASC 12

#define MAXCOMP 112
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

typedef struct {
  u8 trampoline[12];
  u8 *image;
  const u8 *form;
  u32 handler;
  u16 count, selected, head, tail;
  u16 down;                     /* component index + 1 under the pen */
  u8 *window;                   /* 4 bit drawing buffer, 0 for the screen */
  u16 fill;                     /* SetPatternFill: rectangles are filled */
  u16 window_w, window_h;
  u8 stopped, loaded;
  CvDb cvdb;
  struct { u16 type, object, data; } queue[QUEUE];
  u16 popup;                    /* component index + 1 set by PopupSetList */
  const char *const *items;
  u16 nitems, preset;
  Comp comp[MAXCOMP];
  u16 picture[MAXCOMP];         /* picture resource of a component, or 0 */
  struct { u32 due, period; u8 active, periodic; } timer[TIMERS];
  u32 app_id;
  const char *name;
  u16 nmissing, missing[MISSING];
} Ctx;

/* Big-endian like the 68000 and always at even addresses. (Assembling these
 * from bytes is miscompiled by gcc with -mshort: a 16 bit load comes out.) */
static u16 be16(const u8 *p) { return *(const u16 *)p; }
static u32 be32(const u8 *p) { return *(const u32 *)p; }

static void post(Ctx *c, u16 type, u16 object, u16 data) {
  u16 next = (c->tail + 1) % QUEUE;
  if (next == c->head) return;
  c->queue[c->tail].type = type;
  c->queue[c->tail].object = object;
  c->queue[c->tail].data = data;
  c->tail = next;
}

static void frame(s16 l, s16 t, s16 r, s16 b) {
  WinDrawLine(l, t, r, t);
  WinDrawLine(l, b, r, b);
  WinDrawLine(l, t, l, b);
  WinDrawLine(r, t, r, b);
}

static void erase(s16 l, s16 t, s16 w, s16 h) {
  Rect r = { l, t, w, h };
  WinEraseRectangle(&r, 0);
}

static void text(const char *s, s16 left, s16 right, s16 y, int centre) {
  s16 len, w;
  if (!s || !*s) return;
  len = StrLen(s);
  w = FntCharsWidth(s, len);
  WinDrawChars(s, len, centre && w < right - left ? left + (right - left - w) / 2 : left, y);
}

static void invert_inside(const Comp *p) {
  Rect r = { p->left + 1, p->top + 1, p->right - p->left - 1, p->bottom - p->top - 1 };
  WinInvertRectangle(&r, 0);
}

static int is_cell(const Comp *p) { return p->type == PUSHBUTTONC; }

static void put_rec(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 stride, int invert);

/* A picture resource: width and height at 8 and 10, from byte 24 on one bit a
 * pixel, rows following each other as in PutRec. It is centred on the component. */
static int put_picture(const Comp *p, u16 id) {
  void *handle = id ? DmGet1Resource(0x43565862UL /* CVXb */, id) : 0;
  const u8 *f;
  u16 w, h;
  if (!handle) return 0;
  f = MemHandleLock(handle);
  w = be16(f + 8);
  h = be16(f + 10);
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

static void draw(Ctx *c, u16 i) {
  Comp *p = &c->comp[i];
  s16 y;
  if (!p->visible || p->type == 0) return;
  y = p->top + (p->bottom - p->top + 1 - 11) / 2;
  erase(p->left, p->top, p->right - p->left + 1, p->bottom - p->top + 1);
  if (put_picture(p, c->picture[i])) {
    if (i + 1 == c->selected) invert_inside(p);
    return;
  }
  if (p->type == LABELC) {
    text(p->label, p->left, p->right, p->top + 1, 0);
    return;
  }
  if (p->border || is_cell(p)) frame(p->left, p->top, p->right, p->bottom);
  text(p->label, p->left + 1, p->right, y, 1);
  if (i + 1 == c->selected) invert_inside(p);
}

/* The cells have no border on the CellVic; thick lines every third cell are
 * added here so that the boxes can be told apart. */
static void box_lines(Ctx *c) {
  u16 i, n = 0;
  for (i = 0; i < c->count; i++) {
    const Comp *p = &c->comp[i];
    if (!is_cell(p)) continue;
    if (n % 9 == 2 || n % 9 == 5) WinDrawLine(p->right - 1, p->top, p->right - 1, p->bottom);
    if (n / 9 == 2 || n / 9 == 5) WinDrawLine(p->left, p->bottom - 1, p->right, p->bottom - 1);
    n++;
  }
}

static void draw_all(Ctx *c) {
  u16 i;
  erase(0, 0, 160, 160);
  for (i = 0; i < c->count; i++) draw(c, i);
  box_lines(c);
}

static void *resource(u32 type, u16 id) {
  void *h = DmGet1Resource(type, id);
  return h ? MemHandleLock(h) : 0;
}

static void load_form(Ctx *c) {
  const u8 *f = c->form, *r = f + 48;
  u16 i, n = be16(f + 34);
  if (n > MAXCOMP) n = MAXCOMP;
  for (i = 0; i < n; i++) {
    Comp *p = &c->comp[i];
    u32 label = 0;
    p->id = be16(r);
    p->left = r[2]; p->top = r[3]; p->right = r[4]; p->bottom = r[5];
    p->type = r[6];
    p->visible = r[8];
    p->popup = 0;
    p->border = 0;
    c->picture[i] = p->type == CANVASC ? be16(r + 16) : 0;
    if (p->type == LABELC) {
      label = be32(r + 16);
    } else if (p->type == BUTTONC || p->type == POPUPTRIGGERC || p->type == PUSHBUTTONC) {
      p->border = r[16];
      label = be32(r + 20);
      if (p->type == BUTTONC) c->picture[i] = be16(r + 24);
      p->popup = be16(r + 26);
    }
    p->label = label ? (const char *)f + label : 0;
    r += p->type == LABELC ? 24 : 32;
  }
  c->count = n;
  c->selected = 0;
  c->loaded = 1;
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
static int tap(Ctx *c, s16 *x, s16 *y) {
  PalmEvent e;
  for (;;) {
    EvtGetEvent(&e, -1);
    if (e.type == appStopEvent) { c->stopped = 1; return 0; }
    if (e.type == penUpEvent) { *x = e.x; *y = e.y; return 1; }
    if (e.type != penDownEvent) SysHandleEvent(&e);
  }
}

/* A list in a box; the first and last rows turn the pages. */
static void popup(Ctx *c) {
  u16 top = 0, i, rows, paged = c->nitems > 12;
  s16 x, y, height, first;
  if (!c->popup || !c->nitems) return;
  rows = paged ? 10 : c->nitems;
  height = (rows + (paged ? 2 : 0)) * LINE + 2;
  first = (160 - height) / 2;
  if (paged && c->preset < c->nitems) top = c->preset / rows * rows;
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
    if (!tap(c, &x, &y)) return;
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
  draw_all(c);
}

static void message(Ctx *c, const char *caption, const char *msg) {
  s16 x, y, row = 46;
  erase(10, 28, 140, 104);
  frame(10, 28, 149, 131);
  text(caption, 14, 146, 31, 1);
  WinDrawLine(10, 43, 149, 43);
  while (msg && *msg && row < 110) {
    u16 n = FntWordWrap(msg, 132), len = n;
    if (!n) break;
    while (len && (msg[len - 1] == '\n' || msg[len - 1] == ' ')) len--;
    WinDrawChars(msg, len, 14, row);
    msg += n;
    row += LINE;
  }
  frame(62, 114, 98, 127);
  text("확인", 63, 98, 115, 1);
  tap(c, &x, &y);
  if (c->loaded) draw_all(c);
}

static u16 hit(Ctx *c, s16 x, s16 y) {
  u16 i;
  for (i = c->count; i > 0; i--) {
    const Comp *p = &c->comp[i - 1];
    if (p->visible && (p->type == BUTTONC || p->type == POPUPTRIGGERC || p->type == PUSHBUTTONC) &&
        x >= p->left && x <= p->right && y >= p->top && y <= p->bottom) return i;
  }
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
    } else if (e.type == penDownEvent && (c->down = hit(c, e.x, e.y)) != 0) {
      if (!is_cell(&c->comp[c->down - 1])) invert_inside(&c->comp[c->down - 1]);
    } else if ((e.type == penDownEvent || (e.type == penUpEvent && !c->down)) &&
               e.x >= 0 && e.x < 160 && e.y >= 0 && e.y < 160) {
      /* outside the components: the program gets the pen itself */
      post(c, e.type == penDownEvent ? PENDOWNEVENT : PENUPEVENT, 0, (u16)(e.x << 8 | e.y));
    } else if (e.type == penUpEvent && c->down) {
      u16 i = c->down, old = c->selected;
      c->down = 0;
      if (hit(c, e.x, e.y) == i) {
        if (is_cell(&c->comp[i - 1])) {
          c->selected = i;
          if (old) draw(c, old - 1);
        }
        post(c, COMPONENTSELECTEVENT, c->comp[i - 1].id, (u16)(e.x << 8 | e.y));
      }
      draw(c, i - 1);
      box_lines(c);
    } else {
      SysHandleEvent(&e);
    }
  }
}

static Comp *component(Ctx *c, u32 handle) {
  u16 i, id = (u16)handle;
  for (i = 0; i < c->count; i++)
    if (c->comp[i].id == id) return &c->comp[i];
  return 0;
}

#include "lunar.h"

/* Calendar. A CellVic date in a U32 is only handed from one call to another by
 * the programs seen so far; it is year, month and day in bytes here. */
static const u16 month_start[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };

static int leap_year(u16 y) { return !(y & 3) && (y % 100 || !(y % 400)); }

static u16 days_in_month(u16 y, u16 m) {
  u16 n;
  if (m < 1 || m > 12) return 0;
  n = (u16)((m == 12 ? 365 : month_start[m]) - month_start[m - 1]);
  return m == 2 && leap_year(y) ? 29 : n;
}

static u16 day_in_week(u16 y, u16 m, u16 d) { /* 0 is Sunday */
  static const u16 add[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
  if (m < 1 || m > 12) return 0;
  if (m < 3) y--;
  return (u16)(y + y / 4 - y / 100 + y / 400 + add[m - 1] + d) % 7;
}

/* returns 0 when the date is in the table */
static int solar_to_lunar(u32 date, u16 *ly, u16 *lm, u16 *ld, u8 *leap) {
  u16 y = (u16)(date >> 16), m = (u16)(date >> 8) & 255, d = (u16)date & 255;
  u16 days, i, len, count, extra;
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
static void put_rec(const u8 *src, s16 x, s16 y, u16 w, u16 h, u16 stride, int invert) {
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

/* A picture with 16 greys, two pixels a byte, as a 4 bit Palm bitmap. */
static void put_image(const u8 *src, s16 x, s16 y, u16 w, u16 h) {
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
static void *allocate(u32 size, int clear) {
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

/* The screen back into a picture: 1 bit (anything not white is set) or 4 bit
 * (white 0, otherwise 15; the greys in between are not read back). */
static void save_image(u8 *dst, s16 x, s16 y, u16 w, u16 h, int grey) {
  u16 i, j;
  u32 n = 0;
  if (!dst || w > 160 || h > 160) return;
  for (j = 0; j < h; j++) {
    for (i = 0; i < w; i++, n++) {
      int on = WinGetPixel(x + i, y + j) != 0;
      if (grey) {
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

static u32 mul(u16 a, u16 b) {
  u32 r = a;
  __asm__("mulu.w %1,%0" : "+d"(r) : "d"(b));
  return r;
}

/* ChangeWindow turns drawing to a buffer of the application, 16 greys, two
 * pixels a byte, which it later puts on the screen as a picture. Only filled
 * rectangles and pictures are drawn there; lines and text are left out. */
static void window_pixel(Ctx *c, s16 x, s16 y, u8 v) {
  u32 n;
  if (x < 0 || y < 0 || (u16)x >= c->window_w || (u16)y >= c->window_h) return;
  n = mul(y, c->window_w) + x;
  if (n & 1) c->window[n >> 1] = (u8)((c->window[n >> 1] & 0xf0) | v);
  else c->window[n >> 1] = (u8)((c->window[n >> 1] & 0x0f) | (v << 4));
}

static void window_fill(Ctx *c, u8 v, s16 x, s16 y, s16 w, s16 h) {
  s16 i, j;
  for (j = 0; j < h && j < 320; j++)
    for (i = 0; i < w && i < 320; i++) window_pixel(c, x + i, y + j, v);
}

static void window_image(Ctx *c, const u8 *src, s16 x, s16 y, u16 w, u16 h, int grey) {
  u16 i, j;
  u32 n = 0;
  if (!src || w > 320 || h > 320) return;
  for (j = 0; j < h; j++) {
    for (i = 0; i < w; i++, n++) {
      u8 v;
      if (grey) v = (n & 1) ? src[n >> 1] & 15 : src[n >> 1] >> 4;
      else v = (src[n >> 3] >> (7 - (u16)(n & 7))) & 1 ? 15 : 0;
      window_pixel(c, x + i, y + j, v);
    }
  }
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
static u16 format(char *out, u32 size, const char *f, const u32 *a) {
  char *p = out, *end;
  if (!out || !size || !f) return 0;
  end = out + size - 1;
  while (*f && p < end) {
    u16 width = 0;
    char pad = ' ';
    if (*f != '%') { *p++ = *f++; continue; }
    f++;
    if (*f == '0') pad = '0';
    while (*f >= '0' && *f <= '9') width = (u16)(width * 10 + *f++ - '0');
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
        while (v && *v && p < end) *p++ = *v++;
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

static void box(u16 grey, s16 x, s16 y, s16 w, s16 h) {
  Rect r = { x, y, w, h };
  if (grey) WinDrawRectangle(&r, 0);
  else WinEraseRectangle(&r, 0);
}

static void line(u16 grey, s16 x1, s16 y1, s16 x2, s16 y2) {
  if (grey) WinDrawLine(x1, y1, x2, y2);
  else WinEraseLine(x1, y1, x2, y2);
}

/* An outline: for each row the widest x inside the ellipse, joined to the
 * row before so that there are no gaps. Only 16 x 16 bit multiplications. */
static void ellipse(u16 grey, s16 cx, s16 cy, u16 rx, u16 ry) {
  s16 dy, x, prev = -1;
  u32 limit;
  if (rx > 120 || ry > 120) return;
  limit = mul(rx * rx + rx, ry * ry);
  for (dy = (s16)ry; dy >= 0; dy--) {
    x = (s16)rx;
    while (x > 0 && mul(x * x, ry * ry) + mul(dy * dy, rx * rx) > limit) x--;
    if (prev < 0) {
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

static u16 status(Ctx *c, const Status *s, int save) {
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

static void missing(Ctx *c, u16 sel) {
  u16 i;
  for (i = 0; i < c->nmissing; i++) {
    if (c->missing[i] == sel) return;
  }
  if (c->nmissing >= MISSING) return;
  c->missing[c->nmissing++] = sel;
  write_memo(c);
}

u32 cv_call(Ctx *c, u16 sel, u32 *a) {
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
        window_image(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], 0);
        return 0;
      case 0x0448: /* PutImage */
        window_image(c, (const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[6] == 2);
        return 0;
      case 0x0406: case 0x0407: case 0x0408: case 0x0415: case 0x0416:
      case 0x0428: case 0x063c: /* lines, shapes and text: not in a buffer yet */
        return 0;
    }
  }
  switch (sel) {
    case 0x0422: /* ChangeWindow(buffer, width, height, &old, &old width, &old height) */
      if (a[3]) *(u32 *)a[3] = (u32)c->window;  /* 0 stands for the screen */
      if (a[4]) *(u16 *)a[4] = c->window ? c->window_w : 160;
      if (a[5]) *(u16 *)a[5] = c->window ? c->window_h : 160;
      c->window = (u8 *)a[0];
      c->window_w = (u16)a[1];
      c->window_h = (u16)a[2];
      return 0;
    case 0x0516: /* RefFineTimeRead, taken to be in microseconds */
      {                         /* ticks * 10000, without a 32 bit multiply */
        u32 t = TimGetTicks();
        return (t << 13) + (t << 10) + (t << 9) + (t << 8) + (t << 4);
      }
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
      load_form(c);
      return 1;
    case 0x0310: /* FormSetEventHandler */
      c->handler = a[0];
      return 0;
    case 0x0311: /* FormDraw */
      draw_all(c);
      return 0;
    case 0x0312: /* FormDispatchEvent */
      if (c->handler) ((s32 (*)(u32))c->handler)(a[0]);
      return 0;
    case 0x0313: /* FormFree */
      c->count = 0;
      c->loaded = 0;
      c->handler = 0;
      return 0;
    case 0x0314: /* FormGetComponentPtr: the program only passes it back */
      return 0x10000UL | (u16)a[0];
    case 0x0316: /* MsgBoxDo(kind, caption, message, buttons): OK only */
      message(c, (const char *)a[1], (const char *)a[2]);
      return 1;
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
        p->label = (const char *)a[1];
        if ((u8)a[2]) { draw(c, (u16)(p - c->comp)); box_lines(c); }
      }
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
    case 0x035b: /* LabelSetLabel(component, text, draw) */
      p = component(c, a[0]);
      if (p) {
        p->label = (const char *)a[1];
        if ((u8)a[2]) draw(c, (u16)(p - c->comp));
      }
      return 0;
    case 0x0405: /* ClearScreen(grey) */
      box((u16)a[0], 0, 0, 160, 160);
      return 0;
    case 0x0409: /* PutRec(bitmap, x, y, width, height, style, invert) */
      put_rec((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[3], (u16)a[6] != 0);
      return 0;
    case 0x040c: /* ClearRec(grey, x, y, width, height, style) */
      box((u16)a[0], (s16)a[1], (s16)a[2], (s16)a[3], (s16)a[4]);
      return 0;
    case 0x0513: /* RefTimeRead, taken to be in milliseconds */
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
      return ((u32)(u16)a[0] << 16) | ((u16)a[1] << 8) | ((u16)a[2] & 255);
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
      if (a[2]) WinDrawChars((const char *)a[2], StrLen((const char *)a[2]), (s16)a[0], (s16)a[1]);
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
      return 0;
    case 0x0414: /* DrawRec(grey, x1, y1, x2, y2, dots, style) */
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
      ellipse((u16)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[3]);
      return 0;
    case 0x0416: /* DrawEllipse(grey, x, y, x radius, y radius, style) */
      ellipse((u16)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4]);
      return 0;
    case 0x0601: /* EventGet */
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
      if ((u16)a[6] == 2) {     /* 16 greys */
        put_image((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4]);
      } else {                  /* 1 bit */
        put_rec((const u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[3], 0);
      }
      return 0;
    case 0x0449: /* SaveImage(picture, x, y, width, height, type) */
      save_image((u8 *)a[0], (s16)a[1], (s16)a[2], (u16)a[3], (u16)a[4], (u16)a[5] == 2);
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

static void run(void) {
  const u32 *meta = resource(0x4356586dUL /* CVXm */, 1000);
  const u8 *program = resource(0x43565874UL /* CVXt */, 1000);
  const u8 *reloc = resource(0x43565872UL /* CVXr */, 1000);
  const u8 *form = resource(0x43565866UL /* CVXf */, 1000);
  u32 text_size, load_size, total, i, relocs, text_relocs;
  void *palm_form;
  u8 *image;
  Ctx *c;

  if (!meta || !program || !reloc || !form) return;
  text_size = meta[0];
  load_size = text_size + meta[1];
  total = load_size + meta[2];
  text_relocs = meta[3] / 8;
  relocs = text_relocs + meta[4] / 8;
  c = MemPtrNew(sizeof(Ctx));
  image = MemPtrNew(total);
  if (!c || !image) return;
  MemSet(c, sizeof(Ctx), 0);
  MemSet(image, total, 0);
  MemMove(image, program, load_size);
  c->image = image;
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
  ((s32 (*)(s32, s32))image)(0, 0);     /* AppMain(NORMAL_START, 0) */
  cvdb_close(&c->cvdb);
  if (palm_form) FrmDeleteForm(palm_form);
  MemPtrFree(image);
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
