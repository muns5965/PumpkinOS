/*
 * CellVic databases: tables of typed fields with categories, kept in one Palm
 * database for each application (by its CellVic id), so that they last.
 *
 * One Palm record each for the header, a table's definition and a data record.
 * The header holds a format version. Layouts below are the program's own (its
 * int is 32 bits): FieldInfo 26 bytes, FieldData 14, FieldDataInfo 10, Cat 26.
 *
 * Built with -mshort: no offsets beyond 32 KB are added to pointers, and there
 * is no libgcc, so no 32 bit multiply or divide.
 */
#include "cvdb.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned long u32;
typedef long s32;

void *MemPtrNew(u32 size);
u16 MemPtrFree(void *p);
u16 MemSet(void *p, s32 n, u16 value_high);
u16 MemMove(void *d, const void *s, s32 n);
void *MemHandleLock(void *h);
void MemHandleUnlock(void *h);
u32 MemHandleSize(void *h);
u16 StrLen(const char *s);
u16 DmCreateDatabase(u16 card, const char *name, u32 creator, u32 type, u16 resource_high);
u32 DmFindDatabase(u16 card, const char *name);
void *DmOpenDatabase(u16 card, u32 id, u16 mode);
u16 DmCloseDatabase(void *db);
u16 DmNumRecords(void *db);
void *DmQueryRecord(void *db, u16 index);
void *DmGetRecord(void *db, u16 index);
void *DmNewRecord(void *db, u16 *at, u32 size);
u16 DmReleaseRecord(void *db, u16 index, u16 dirty_high);
void *DmResizeRecord(void *db, u16 index, u32 size);
u16 DmRemoveRecord(void *db, u16 index);
u16 DmWrite(void *record, u32 offset, const void *src, u32 size);

enum {
  OK = 0, BAD_TABLE = -1000, BAD_REC = -1001, BAD_FIELD = -1002, BAD_CAT = -1003,
  BAD_SCAN = -1004, BAD_TABLE_NAME = -1010, BAD_CAT_NAME = -1012,
  TABLE_EXISTS = -1020, CAT_EXISTS = -1022, TOO_MANY_CATS = -1030,
  TOO_MANY_SCANS = -1031, TOO_MANY_FIELDS = -1032, BAD_LEN = -1041,
  EMPTY_FIELD = -1051, NO_MORE = -1053, NO_MEMORY = -1060, FAIL = -1070
};
enum { INT2, INT4, STRING, BLOB };
#define OK_MATCH 1

#define KIND_TABLE 1
#define KIND_REC 2
#define VERSION 1
#define MAXFIELDS 32
#define MAXCATS 32
#define INFO 26                 /* FieldInfo and Cat */
#define TABLE_HEAD 34           /* kind, secondary key, id, next record id, counts, name */
#define REC_HEAD 10             /* kind, category, table, record id, status, fields */
#define NAME 22
#define TABLE_NAME 21          /* TABLE_NAME_LEN + 1 of the SDK */
#define MAXDATA 16000           /* one field */
#define ALL 0xff
#define UNFILED 0xfe

#include "cvdate.h"

static u16 w16(const u8 *p) { return *(const u16 *)p; }
static u32 w32(const u8 *p) { return *(const u32 *)p; }
static void p16(u8 *p, u16 v) { *(u16 *)p = v; }
static void p32(u8 *p, u32 v) { *(u32 *)p = v; }
static void clear(void *p, s32 n) { if (n) MemSet(p, n, 0); }

static int same(const char *a, const char *b, u16 max) {
  u16 i;
  for (i = 0; i < max; i++) {
    if (a[i] != b[i]) return 0;
    if (!a[i]) return 1;
  }
  return 1;
}

static void copy_name(u8 *to, const char *from) {
  u16 i;
  clear(to, NAME);
  for (i = 0; from && from[i] && i < NAME - 2; i++) to[i] = (u8)from[i];
}

/* ---- the Palm database ---- */

static void db_name(const CvDb *d, char *name) {
  u16 i;
  name[0] = 'C'; name[1] = 'v'; name[2] = 'D'; name[3] = 'B'; name[4] = '_';
  for (i = 0; i < 8; i++) {
    u16 v = (u16)(d->app_id >> (28 - 4 * i)) & 15;
    name[5 + i] = (char)(v < 10 ? '0' + v : 'A' + v - 10);
  }
  name[13] = 0;
}

/* a new record with these bytes */
static int add_record(CvDb *d, const u8 *bytes, u16 size) {
  u16 at = 0xffff;
  void *h = DmNewRecord(d->db, &at, size);
  void *p;
  u16 err;
  if (!h) return NO_MEMORY;
  d->wrote = 1;
  p = MemHandleLock(h);
  err = DmWrite(p, 0, bytes, size);
  MemHandleUnlock(h);
  DmReleaseRecord(d->db, at, 0x0100);
  if (err) { DmRemoveRecord(d->db, at); return FAIL; }
  return OK;
}

/* A record is replaced by writing the new one at the end and only then taking
 * the old one away: when a step fails, what was there is still there. The
 * header (record 0) never grows and is written where it is. */
static int put_record(CvDb *d, u16 index, const u8 *bytes, u16 size) {
  int err;
  if (!index) {
    void *h = DmGetRecord(d->db, 0);
    u16 failed;
    if (!h) return FAIL;
    d->wrote = 1;
    failed = DmWrite(MemHandleLock(h), 0, bytes, size);
    MemHandleUnlock(h);
    DmReleaseRecord(d->db, 0, 0x0100);
    return failed ? FAIL : OK;
  }
  err = add_record(d, bytes, size);
  if (err) return err;
  if (DmRemoveRecord(d->db, index)) {
    DmRemoveRecord(d->db, (u16)(DmNumRecords(d->db) - 1));
    return FAIL;
  }
  return OK;
}

/* A replacement cut off between its two steps leaves the new record at the end
 * beside the old one: the new one goes. */
static void drop_double(CvDb *d) {
  u16 i, n = DmNumRecords(d->db), size, off;
  u8 key[10];
  void *h;
  const u8 *p;
  if (n < 3) return;
  h = DmQueryRecord(d->db, (u16)(n - 1));
  if (!h) return;
  p = MemHandleLock(h);
  MemMove(key, p, sizeof(key));
  MemHandleUnlock(h);
  size = key[0] == KIND_TABLE ? 4 : 8; /* kind, table and record number */
  for (i = 1; i + 1 < n; i++) {
    h = DmQueryRecord(d->db, i);
    if (!h) continue;
    p = MemHandleLock(h);
    for (off = 2; off < size && p[off] == key[off]; off++)
      ;
    MemHandleUnlock(h);
    if (p[0] == key[0] && off == size) {
      DmRemoveRecord(d->db, (u16)(n - 1));
      return;
    }
  }
}

static int open_db(CvDb *d) {
  char name[16];
  u32 id;
  if (d->db) return 1;
  db_name(d, name);
  id = DmFindDatabase(0, name);
  if (!id) {
    if (DmCreateDatabase(0, name, 0x43764442UL /* CvDB */, 0x64617461UL /* data */, 0)) return 0;
    id = DmFindDatabase(0, name);
    if (!id) return 0;
  }
  d->db = DmOpenDatabase(0, id, 3);
  if (!d->db) return 0;
  if (!DmNumRecords(d->db)) {
    u8 head[8];
    p32(head, 0x43564442UL /* CVDB */);
    p16(head + 4, VERSION);
    p16(head + 6, 0); /* next table id */
    if (add_record(d, head, sizeof(head))) return 0;
  } else {
    void *h = DmQueryRecord(d->db, 0);
    const u8 *p = h ? MemHandleLock(h) : 0;
    int good = p && w32(p) == 0x43564442UL && w16(p + 4) == VERSION;
    if (p) MemHandleUnlock(h);
    if (!good) { DmCloseDatabase(d->db); d->db = 0; return 0; } /* a newer format is left alone */
    drop_double(d);
  }
  return 1;
}

/* The records are in storage, which stays where it is: the lock is given back
 * at once. A pointer is good until that record is written. */
/* Strings handed out as pointers. The record they come from may move, so they
 * are copies; applications keep any number of them (a list to choose from), so
 * they stay until the application ends. The same text is copied once. */
typedef struct Kept { struct Kept *next; u16 len; char text[1]; } Kept;

static const char *kept_string(CvDb *d, const u8 *bytes, u16 len) {
  Kept *k;
  u16 i;
  for (k = d->strings; k; k = k->next) {
    if (k->len != len) continue;
    for (i = 0; i < len && (u8)k->text[i] == bytes[i]; i++) {}
    if (i == len) return k->text;
  }
  k = MemPtrNew(sizeof(Kept) + (u32)len);
  if (!k) return 0;
  k->len = len;
  if (len) MemMove(k->text, bytes, len);
  k->text[len] = 0;
  k->next = d->strings;
  d->strings = k;
  return k->text;
}

static const u8 *record(CvDb *d, u16 index, u16 *size) {
  void *h = DmQueryRecord(d->db, index);
  const u8 *p;
  if (!h) return 0;
  p = MemHandleLock(h);
  MemHandleUnlock(h);
  if (size) *size = (u16)MemHandleSize(h);
  return p;
}

static const u8 *find_table(CvDb *d, u16 table, u16 *index) {
  u16 i, n = DmNumRecords(d->db);
  for (i = 1; i < n; i++) {
    const u8 *p = record(d, i, 0);
    if (p && p[0] == KIND_TABLE && w16(p + 2) == table) {
      if (index) *index = i;
      return p;
    }
  }
  return 0;
}

static const u8 *find_rec(CvDb *d, u16 table, u32 id, u16 *index, u16 *size) {
  u16 i, n = DmNumRecords(d->db);
  for (i = 1; i < n; i++) {
    const u8 *p = record(d, i, size);
    if (p && p[0] == KIND_REC && w16(p + 2) == table && w32(p + 4) == id) {
      if (index) *index = i;
      return p;
    }
  }
  return 0;
}

/* ---- table definitions ---- */

static const u8 *cats_of(const u8 *t) {
  const u8 *p = t + TABLE_HEAD;
  u16 i, n = w16(t + 8);
  for (i = 0; i < n; i++) p += INFO;
  return p;
}

static u16 table_size(u16 fields, u16 cats) {
  u16 size = TABLE_HEAD, i;
  for (i = 0; i < fields + cats; i++) size += INFO;
  return size;
}

static const u8 *find_cat(const u8 *t, u8 id) {
  const u8 *c = cats_of(t);
  u16 i, n = w16(t + 10);
  for (i = 0; i < n; i++, c += INFO)
    if (c[0] == id) return c;
  return 0;
}

/* a copy of the table record with room for one more category */
static u8 *table_copy(const u8 *t, u16 size, u16 room) {
  u8 *b = MemPtrNew((u32)size + room);
  if (b) { clear(b, size + room); MemMove(b, t, size); }
  return b;
}

static int table_by_name(CvDb *d, const char *name, u16 *id) {
  u16 i, n = DmNumRecords(d->db);
  u8 want[NAME];
  copy_name(want, name);
  for (i = 1; i < n; i++) {
    const u8 *p = record(d, i, 0);
    if (p && p[0] == KIND_TABLE && same((const char *)p + 12, (const char *)want, NAME)) {
      *id = w16(p + 2);
      return 1;
    }
  }
  return 0;
}

static int create_table(CvDb *d, const char *name, u32 nfields, const u8 *fields, u8 secondary, u16 *out) {
  u16 id, size, i;
  u8 *b, head[8];
  const u8 *h;
  int err;
  if (!name || !*name) return BAD_TABLE_NAME;
  if (table_by_name(d, name, &id)) { if (out) *out = id; return TABLE_EXISTS; }
  if (!nfields || nfields > MAXFIELDS || !fields) return TOO_MANY_FIELDS;
  h = record(d, 0, 0);
  if (!h) return FAIL;
  MemMove(head, h, sizeof(head));
  id = w16(head + 6);
  size = table_size((u16)nfields, 0);
  b = MemPtrNew(size);
  if (!b) return NO_MEMORY;
  clear(b, size);
  b[0] = KIND_TABLE;
  b[1] = secondary;
  p16(b + 2, id);
  p32(b + 4, 1); /* next record id */
  p16(b + 8, (u16)nfields);
  copy_name(b + 12, name);
  for (i = 0; i < (u16)nfields; i++, fields += INFO) {
    u8 *f = b + TABLE_HEAD;
    u16 k;
    for (k = 0; k < i; k++) f += INFO;
    MemMove(f, fields, INFO);
  }
  err = add_record(d, b, size);
  MemPtrFree(b);
  if (err) return err;
  p16(head + 6, (u16)(id + 1));
  err = put_record(d, 0, head, sizeof(head));
  if (err) return err;
  if (out) *out = id;
  return OK;
}

/* ---- records ---- */

static u16 field_room(u16 len) { return (u16)((len + 2) & ~1); } /* a 0 follows */

/* the field in a data record, or 0 */
static const u8 *find_field(const u8 *r, u8 id) {
  const u8 *p = r + REC_HEAD;
  u16 i;
  for (i = 0; i < r[9]; i++) {
    if (p[0] == id) return p;
    p += 4 + field_room(w16(p + 2));
  }
  return 0;
}

static u16 value_len(const u8 *fd) {
  u16 type = (u16)w32(fd + 2);
  if (type == INT2) return 2;
  if (type == INT4) return 4;
  return (u16)w32(fd + 6);
}

static int good_field(const u8 *fd) {
  u32 type = w32(fd + 2);
  if (type > BLOB) return 0;
  if (type == INT2 || type == INT4) return 1;
  return w32(fd + 6) <= MAXDATA && (!w32(fd + 6) || w32(fd + 10));
}

static u8 *add_field(u8 *p, const u8 *fd) {
  u16 len = value_len(fd), type = (u16)w32(fd + 2);
  p[0] = fd[0];
  p[1] = (u8)type;
  p16(p + 2, len);
  clear(p + 4, field_room(len));
  if (type == INT2 || type == INT4) MemMove(p + 4, fd + 10, len);
  else if (len) MemMove(p + 4, (const void *)w32(fd + 10), len);
  return p + 4 + field_room(len);
}

/* A new image of a record: the old fields, without "drop", plus n new ones.
 * Returns 0 and the reason in *err when it cannot be made. */
static u8 *build(const u8 *old, int drop, u16 n, const u8 *fd, u16 *size, int *err) {
  u32 total = REC_HEAD;
  const u8 *p, *f;
  u8 *b, *to;
  u16 i, k, count = 0;
  *err = OK;
  if (n > MAXFIELDS) { *err = TOO_MANY_FIELDS; return 0; }
  for (i = 0, f = fd; i < n; i++, f += 14) {
    if (!good_field(f)) { *err = BAD_LEN; return 0; }
    total += 4 + field_room(value_len(f));
  }
  if (old)
    for (i = 0, p = old + REC_HEAD; i < old[9]; i++, p += 4 + field_room(w16(p + 2)))
      total += 4 + field_room(w16(p + 2));
  if (total > 30000) { *err = BAD_LEN; return 0; }
  b = MemPtrNew(total);
  if (!b) { *err = NO_MEMORY; return 0; }
  clear(b, (s32)total);
  if (old) MemMove(b, old, REC_HEAD);
  to = b + REC_HEAD;
  if (old)
    for (i = 0, p = old + REC_HEAD; i < old[9]; i++) {
      u16 whole = (u16)(4 + field_room(w16(p + 2)));
      int replaced = p[0] == drop;
      for (k = 0, f = fd; k < n; k++, f += 14)
        if (f[0] == p[0]) replaced = 1;
      if (!replaced) { MemMove(to, p, whole); to += whole; count++; }
      p += whole;
    }
  for (i = 0, f = fd; i < n; i++, f += 14, count++) to = add_field(to, f);
  b[9] = (u8)count;
  *size = (u16)(to - b);
  return b;
}

/* ---- scans ---- */

static CvScan *scan_of(CvDb *d, u32 id) {
  if (id < 1 || id > CVDB_SCANS || !d->scan[(u16)id - 1].used) return 0;
  return &d->scan[(u16)id - 1];
}

static void close_scan(CvScan *s) {
  if (s->ids) MemPtrFree(s->ids);
  s->ids = 0;
  s->used = 0;
}

/* order of two records by one field; a record without it comes first */
static int compare(const u8 *a, const u8 *b, u8 key) {
  const u8 *x = find_field(a, key), *y = find_field(b, key);
  if (!x || !y) return x ? 1 : y ? -1 : 0;
  if (x[1] == INT2 || x[1] == INT4) {
    s32 m = x[1] == INT2 ? (s32)*(const s16 *)(x + 4) : (s32)cv_date_value(w32(x + 4));
    s32 n = y[1] == INT2 ? (s32)*(const s16 *)(y + 4) : (s32)cv_date_value(w32(y + 4));
    return m < n ? -1 : m > n ? 1 : 0;
  } else {
    u16 i, la = w16(x + 2), lb = w16(y + 2);
    x += 4;
    y += 4;
    for (i = 0; i < la && i < lb; i++)
      if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return la < lb ? -1 : la > lb ? 1 : 0;
  }
}

static int contains(const u8 *text, u16 len, const u8 *part, u16 n) {
  u16 i, k;
  if (n > len) return 0;
  for (i = 0; i + n <= len; i++) {
    for (k = 0; k < n && text[i + k] == part[k]; k++)
      ;
    if (k == n) return 1;
  }
  return 0;
}

/* FieldData of a search: strings match a part, numbers the whole. "one" 2 is
 * an index search: the key field, whole. */
static int matches(const u8 *r, const u8 *fd, int one) {
  const u8 *p = r + REC_HEAD;
  u16 i, type = (u16)w32(fd + 2), len = 0;
  const u8 *want = 0;
  if (type == STRING || type == BLOB) {
    want = (const u8 *)w32(fd + 10);
    if (!want) return 1;
    len = StrLen((const char *)want);
  }
  for (i = 0; i < r[9]; i++, p += 4 + field_room(w16(p + 2))) {
    if (one && p[0] != fd[0]) continue;
    if (want && one == 2) {     /* a 0 follows what is stored */
      u16 k;
      if (p[1] != STRING && p[1] != BLOB) continue;
      for (k = 0; k < len && k < w16(p + 2) && p[4 + k] == want[k]; k++)
        ;
      if (k == len && !p[4 + k]) return 1;
    } else if (want) {
      if ((p[1] == STRING || p[1] == BLOB) && contains(p + 4, w16(p + 2), want, len)) return 1;
    } else if (type == INT2) {
      if (p[1] == INT2 && w16(p + 4) == w16(fd + 10)) return 1;
    } else if (p[1] == INT4 && cv_date_value(w32(p + 4)) == cv_date_value(w32(fd + 10))) {
      return 1;
    }
  }
  return 0;
}

/* The records of a table, or of one category of it, in the order asked for.
 * "where" are their places in the database. */
static int collect(CvDb *d, u16 table, u8 cat, u8 key, int order, const u8 *search, int one,
                   u32 **ids, u16 *count, u16 *max) {
  u16 i, j, n = DmNumRecords(d->db), m = 0;
  u32 *list;
  u16 *where;
  if (n > 4000) return NO_MEMORY;
  list = MemPtrNew((u32)(n + 32) << 2);
  where = MemPtrNew((u32)n << 1);
  if (!list || !where) {
    if (list) MemPtrFree(list);
    if (where) MemPtrFree(where);
    return NO_MEMORY;
  }
  for (i = 1; i < n; i++) {
    const u8 *r = record(d, i, 0);
    u32 id;
    if (!r || r[0] != KIND_REC || w16(r + 2) != table) continue;
    if (cat != ALL && r[1] != cat) continue;
    if (search && !matches(r, search, one)) continue;
    id = w32(r + 4);
    for (j = m; j > 0; j--) {
      const u8 *other = record(d, where[j - 1], 0);
      int c = compare(other, r, key);
      if (!c) c = list[j - 1] < id ? -1 : 1;
      if (order) c = -c;
      if (c < 0) break;
      list[j] = list[j - 1];
      where[j] = where[j - 1];
    }
    list[j] = id;
    where[j] = i;
    m++;
  }
  MemPtrFree(where);
  *ids = list;
  *count = m;
  *max = (u16)(n + 32);
  return OK;
}

static int open_scan(CvDb *d, u16 table, u8 cat, u32 index, s32 offset, u32 order,
                     const u8 *search, int one, u32 *scan) {
  const u8 *t = find_table(d, table, 0);
  CvScan *s = 0;
  u16 i;
  u8 key = 0, wanted[14];
  int err;
  if (scan) *scan = 0xffffffffUL;
  if (!t) return BAD_TABLE;
  if (cat != ALL && !find_cat(t, cat)) return BAD_CAT;
  if (index && t[1] != 0xff) key = t[1];
  if (one == 2) {               /* the value looked for is the key's */
    MemMove(wanted, search, 14);
    wanted[0] = key;
    search = wanted;
  }
  for (i = 0; i < CVDB_SCANS; i++)
    if (!d->scan[i].used) { s = &d->scan[i]; break; }
  if (!s || !scan) return TOO_MANY_SCANS;
  err = collect(d, table, cat, key, order != 0, search, one, &s->ids, &s->n, &s->max);
  if (err) return err;
  s->used = one == 2 ? 2 : 1;   /* 2: looking for a key */
  s->table = table;
  s->index = (u8)index;
  s->order = (u8)order;
  s->cur = (s16)(offset > 0 && offset <= s->n ? offset - 1 : -1);
  *scan = (u32)i + 1;
  return OK;
}

/* the fields a record has, in the order of their numbers */
static void describe(const u8 *r, u32 *nfields, u8 *info) {
  u16 id;
  if (nfields) *nfields = r[9];
  if (!info) return;
  for (id = 0; id < MAXFIELDS; id++) {
    const u8 *p = find_field(r, (u8)id);
    if (!p) continue;
    info[0] = p[0];
    p32(info + 2, p[1]);
    p32(info + 6, w16(p + 2));
    info += 10;
  }
}

static int step(CvDb *d, CvScan *s, s32 by, u32 *rec, u32 *nfields, u8 *info) {
  s16 at = s->cur;
  u16 jumps = (u16)(by < 0 ? -by : by);
  while (jumps) {
    at += by < 0 ? -1 : 1;
    if (at < 0 || at >= (s16)s->n) {
      s->cur = at < 0 ? -1 : (s16)s->n;
      if (rec) *rec = 0xffffffffUL;
      return NO_MORE;
    }
    if (find_rec(d, s->table, s->ids[at], 0, 0)) jumps--;
  }
  {
    const u8 *r = find_rec(d, s->table, s->ids[at], 0, 0);
    if (!r) return NO_MORE;
    s->cur = at;
    if (rec) *rec = s->ids[at];
    describe(r, nfields, info);
  }
  return OK;
}

static int insert(CvDb *d, CvScan *s, u16 n, const u8 *fd, u32 *rec) {
  u16 index, size, tsize;
  const u8 *t = find_table(d, s->table, &index);
  u8 *b, *copy;
  u32 id;
  int err;
  if (rec) *rec = 0xffffffffUL;
  if (!t) return BAD_TABLE;
  id = w32(t + 4);
  b = build(0, -1, n, fd, &size, &err);
  if (!b) return err;
  b[0] = KIND_REC;
  b[1] = s->pad; /* the category of a category scan, else 0 */
  p16(b + 2, s->table);
  p32(b + 4, id);
  /* take the number first: a failure then only leaves it unused */
  tsize = table_size(w16(t + 8), w16(t + 10));
  copy = table_copy(t, tsize, 0);
  if (!copy) { MemPtrFree(b); return NO_MEMORY; }
  p32(copy + 4, id + 1);
  err = put_record(d, index, copy, tsize);
  MemPtrFree(copy);
  if (!err) err = add_record(d, b, size);
  MemPtrFree(b);
  if (err) return err;
  if (s->n < s->max) s->ids[s->n++] = id;
  if (rec) *rec = id;
  return OK;
}

/* replace fields of a record, drop one, or change its category */
static int change(CvDb *d, u16 table, u32 id, int drop, u16 n, const u8 *fd, int cat) {
  u16 index, size;
  const u8 *r = find_rec(d, table, id, &index, 0);
  u8 *b;
  int err;
  if (!r) return BAD_REC;
  /* removing what is not there is done already: programs clear every field
   * left blank and give the record up if that fails */
  if (drop >= 0 && !find_field(r, (u8)drop)) return OK;
  b = build(r, drop, n, fd, &size, &err);
  if (!b) return err;
  if (cat >= 0) b[1] = (u8)cat;
  err = put_record(d, index, b, size);
  MemPtrFree(b);
  return err;
}

/* ---- CVD files ---- */

static int drop_table(CvDb *d, u16 table);

/* volatile: see be32 in module/module.c (gcc loses the upper half otherwise) */
static u32 le32(const u8 *b) {
  const volatile u8 *p = b;
  return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* A CVD file is one table: name[20], number of fields (numbers are little
 * endian), {id, name[21], type} each, secondary key, number of records, and
 * for each the number of fields it has and {id, type, length, bytes}.
 * cvx2prc.py has checked it. A table which is there is left as it is, unless
 * not all its records were ever put in: then it is done again. */
static int import(CvDb *d, const u8 *p) {
  u32 n = le32(p + 20), records, r;
  const u8 *q = p + 24, *t;
  u8 *info, *fd, secondary;
  u8 numbers[MAXFIELDS << 2];
  char name[21];
  u16 i, k, id;
  CvScan s;
  int err;
  if (!n || n > MAXFIELDS) return FAIL;
  MemMove(name, p, 20);
  name[20] = 0;
  secondary = q[(u16)n * 23];
  records = le32(q + (u16)n * 23 + 1);
  if (table_by_name(d, name, &id)) {
    t = find_table(d, id, 0);
    if (!t || w32(t + 4) > records) return OK;
    err = drop_table(d, id);
    if (err) return err;
  }
  info = MemPtrNew((u32)n * (u16)INFO);
  fd = MemPtrNew((u32)MAXFIELDS * (u16)14);
  if (!info || !fd) { err = NO_MEMORY; goto out; }
  for (i = 0; i < (u16)n; i++, q += 23) {
    u8 *f = info + i * INFO;
    clear(f, INFO);
    MemMove(f, q, 22);
    p32(f + 22, q[22]);
  }
  err = create_table(d, name, n, info, secondary, &id);
  if (err) goto out;
  clear(&s, sizeof(s));
  s.table = id;
  q += 5;
  for (r = 0; !err && r < records; r++) {
    k = *q++;
    if (k > MAXFIELDS) { err = FAIL; break; }
    for (i = 0; i < k; i++) {
      u8 *f = fd + i * 14, type = q[1];
      u32 len = le32(q + 2);
      clear(f, 14);
      f[0] = q[0];
      p32(f + 2, type);
      q += 6;
      if (type == INT2 || type == INT4) {       /* to the program's byte order */
        u8 *v = numbers + (i << 2);
        u16 b, bytes = type == INT2 ? 2 : 4;
        for (b = 0; b < bytes; b++) v[b] = q[bytes - 1 - b];
        MemMove(f + 10, v, bytes);
      } else {
        p32(f + 6, len);
        p32(f + 10, (u32)q);
      }
      q += (u16)len;
    }
    err = insert(d, &s, k, fd, 0);
  }
  if (err) drop_table(d, id);
out:
  if (info) MemPtrFree(info);
  if (fd) MemPtrFree(fd);
  return err;
}

/* ---- tables built into a CellVic device ---- */

/* The memo table of the device: the text and the day it was written, both
 * strings. It is made, empty, when an application first asks for it; the
 * application's own database holds it. The field names are ours. */
static void built_in(CvDb *d, const char *name) {
  u8 info[2 * INFO];
  u16 id;
  if (!same(name, "MemoDB", NAME) || table_by_name(d, name, &id)) return;
  clear(info, sizeof(info));
  MemMove(info + 1, "Memo", 5);
  p32(info + 22, STRING);
  info[INFO] = 1;
  MemMove(info + INFO + 1, "Date", 5);
  p32(info + INFO + 22, STRING);
  create_table(d, name, 2, info, 1, &id);
}

/* one field in the form in which a program reads it */
static int field_data(CvDb *d, const u8 *f, u8 *fd) {
  u16 len = w16(f + 2);
  fd[0] = f[0];
  p32(fd + 2, f[1]);
  p32(fd + 6, len);
  p32(fd + 10, 0);
  if (f[1] == INT2 || f[1] == INT4) {
    MemMove(fd + 10, f + 4, len);
    if (f[1] == INT4) p32(fd + 10, cv_date_value(w32(f + 4)));
  } else {
    const char *copy = kept_string(d, f + 4, len);
    if (!copy) return NO_MEMORY;
    p32(fd + 10, (u32)copy);
  }
  return OK;
}

/* the status flags of a record: added, deleted, modified, archived, secret */
static int set_status(CvDb *d, u16 table, u32 id, u16 flag, int on) {
  u16 index, size;
  const u8 *r = find_rec(d, table, id, &index, &size);
  u8 *b;
  int err;
  if (!r) return BAD_REC;
  if (flag > 7) return FAIL;
  b = MemPtrNew(size);
  if (!b) return NO_MEMORY;
  MemMove(b, r, size);
  if (on) b[8] |= (u8)(1 << flag);
  else b[8] &= (u8)~(1 << flag);
  err = put_record(d, index, b, size);
  MemPtrFree(b);
  return err;
}

/* ---- the calls ---- */

static int get_field(CvDb *d, CvScan *s, u32 id, u8 field, const u8 **out) {
  const u8 *r = find_rec(d, s->table, id, 0, 0);
  if (!r) return BAD_REC;
  *out = find_field(r, field);
  return *out ? OK : EMPTY_FIELD;
}

/* a new name for a category; its records stay where they are */
static int cat_rename(CvDb *d, u16 table, u8 id, const char *name) {
  u16 index, size, i, cats;
  const u8 *t = find_table(d, table, &index), *c, *e;
  u8 want[NAME], *b;
  int err;
  if (!t) return BAD_TABLE;
  c = find_cat(t, id);
  if (!c) return BAD_CAT;
  if (!name) return BAD_CAT_NAME;
  copy_name(want, name);
  cats = w16(t + 10);
  size = table_size(w16(t + 8), cats);
  e = cats_of(t);
  for (i = 0; i < cats; i++, e += INFO)
    if (e != c && same((const char *)e + 1, (const char *)want, NAME - 1)) return CAT_EXISTS;
  b = table_copy(t, size, 0);
  if (!b) return NO_MEMORY;
  MemMove(b + (c - t) + 1, want, NAME - 1);
  err = put_record(d, index, b, size);
  MemPtrFree(b);
  return err;
}

static int cat_change(CvDb *d, u16 table, u8 id, const char *name) { /* name 0: remove */
  u16 index, size, i, n = DmNumRecords(d->db), fields, cats;
  const u8 *t = find_table(d, table, &index), *c;
  u8 *b;
  int err;
  if (!t) return BAD_TABLE;
  fields = w16(t + 8);
  cats = w16(t + 10);
  size = table_size(fields, cats);
  c = find_cat(t, id);
  if (name) {
    const u8 *e = cats_of(t);
    u8 want[NAME];
    copy_name(want, name);
    for (i = 0; i < cats; i++, e += INFO)
      if (same((const char *)e + 1, (const char *)want, NAME - 1)) return CAT_EXISTS;
    if (c) return CAT_EXISTS;
    if (cats >= MAXCATS || id == ALL) return TOO_MANY_CATS;
    b = table_copy(t, size, INFO);
    if (!b) return NO_MEMORY;
    b[size] = id;
    MemMove(b + size + 1, want, NAME - 1);
    p16(b + 10, (u16)(cats + 1));
    err = put_record(d, index, b, (u16)(size + INFO));
  } else {
    u16 at, rest;
    if (!c) return BAD_CAT;
    at = (u16)(c - t);
    rest = (u16)(size - at - INFO);
    b = table_copy(t, size, 0);
    if (!b) return NO_MEMORY;
    if (rest) MemMove(b + at, t + at + INFO, rest);
    p16(b + 10, (u16)(cats - 1));
    err = put_record(d, index, b, (u16)(size - INFO));
    /* its records are kept, in category 0: nothing of the user's is destroyed */
    for (i = n; !err && i-- > 1;) {
      const u8 *r = record(d, i, 0);
      if (r && r[0] == KIND_REC && w16(r + 2) == table && r[1] == id)
        err = change(d, table, w32(r + 4), -1, 0, 0, 0);
    }
  }
  MemPtrFree(b);
  return err;
}

/* the records first, the definition last: after a failure it can be asked again */
static int drop_table(CvDb *d, u16 table) {
  u16 i, index;
  if (!find_table(d, table, 0)) return BAD_TABLE;
  d->wrote = 1;
  i = DmNumRecords(d->db);
  while (i-- > 1) {
    const u8 *p = record(d, i, 0);
    if (p && p[0] == KIND_REC && w16(p + 2) == table && DmRemoveRecord(d->db, i)) return FAIL;
  }
  if (!find_table(d, table, &index) || DmRemoveRecord(d->db, index)) return FAIL;
  return OK;
}

static int call(CvDb *d, u16 sel, u32 *a) {
  CvScan *s;
  const u8 *t, *r, *f;
  u16 i, n, index;
  int err;

  /* calls on a table */
  switch (sel) {
    case 0x0604: /* DBMInitDB() */
      return OK;
    case 0x074b: /* DBMGetNumTables(&n) */
    case 0x0770: { /* DBMGetNameTables(n, names) */
      char **names = sel == 0x0770 ? (char **)a[1] : 0;
      u32 found = 0;
      n = DmNumRecords(d->db);
      for (i = 1; i < n; i++) {
        r = record(d, i, 0);
        if (!r || r[0] != KIND_TABLE) continue;
        if (names && found < a[0] && names[(u16)found]) MemMove(names[(u16)found], r + 12, TABLE_NAME);
        found++;
      }
      if (sel == 0x074b) {
        if (!a[0]) return FAIL;
        *(u32 *)a[0] = found;
        return OK;
      }
      return names ? OK : FAIL;
    }
    case 0x0606: /* DBMCreateTable(name, n, fields, secondary key, &table) */
      return create_table(d, (const char *)a[0], a[1], (const u8 *)a[2], (u8)a[3], (u16 *)a[4]);
    case 0x060d: { /* DBMGetTableId(name, &table) */
      u16 id;
      if (a[0]) built_in(d, (const char *)a[0]);
      if (!a[0] || !table_by_name(d, (const char *)a[0], &id)) return BAD_TABLE_NAME;
      if (a[1]) *(u16 *)a[1] = id;
      return OK;
    }
    case 0x0608: /* DBMDropTable(table) */
      return drop_table(d, (u16)a[0]);
    case 0x0609: /* DBMGetNumFieldsInTable(table, &n) */
      t = find_table(d, (u16)a[0], 0);
      if (!t) return BAD_TABLE;
      if (a[1]) *(u32 *)a[1] = w16(t + 8);
      return OK;
    case 0x060b: /* DBMGetNumRecordsTable(table, &n) */
    case 0x064f: /* DBMGetNumRecordsCategory(table, category, &n) */
    case 0x060e: { /* DBMGetTableSize(table, &bytes) */
      u32 total = 0, *out = (u32 *)a[sel == 0x064f ? 2 : 1];
      u16 count = DmNumRecords(d->db), size;
      if (!find_table(d, (u16)a[0], 0)) return BAD_TABLE;
      for (i = 1; i < count; i++) {
        r = record(d, i, &size);
        if (!r || w16(r + 2) != (u16)a[0]) continue;
        if (sel == 0x060e) total += size;
        else if (r[0] == KIND_REC && (sel == 0x060b || r[1] == (u8)a[1])) total++;
      }
      if (out) *out = total;
      return OK;
    }
    case 0x0617: /* DBMCreateCategory(table, category, name) */
      if (!a[2]) return BAD_CAT_NAME;
      return cat_change(d, (u16)a[0], (u8)a[1], (const char *)a[2]);
    case 0x061c: /* DBMSetCategoryName(table, category, name) */
      return cat_rename(d, (u16)a[0], (u8)a[1], (const char *)a[2]);
    case 0x0618: /* DBMDropCategory(table, category) */
    case 0x0533: /* DBMCompDropCategory(table, category) */
      return cat_change(d, (u16)a[0], (u8)a[1], 0);
    case 0x0619: { /* DBMGetCategoryId(table, name, &category) */
      u8 want[NAME];
      t = find_table(d, (u16)a[0], 0);
      if (!t) return BAD_TABLE;
      copy_name(want, (const char *)a[1]);
      f = cats_of(t);
      for (i = 0; i < w16(t + 10); i++, f += INFO)
        if (same((const char *)f + 1, (const char *)want, NAME - 1)) {
          if (a[2]) *(u8 *)a[2] = f[0];
          return OK;
        }
      /* The memo table of a device answers for its "unfiled" category, which is
       * not one of the listed ones (inferred from the diary, which makes its own
       * category number 0 in an empty list). */
      if (same((const char *)t + 12, "MemoDB", NAME) && same((const char *)want, "비분류", NAME)) {
        if (a[2]) *(u8 *)a[2] = UNFILED;
        return OK;
      }
      return BAD_CAT_NAME;
    }
    case 0x064c: { /* DBMGetInfoCategories(table, Cat *, &n) */
      u8 *cat = (u8 *)a[1];
      u16 count = DmNumRecords(d->db);
      t = find_table(d, (u16)a[0], 0);
      if (!t) return BAD_TABLE;
      n = w16(t + 10);
      if (a[2]) *(u32 *)a[2] = n;
      f = cats_of(t);
      for (i = 0; cat && i < n; i++, f += INFO, cat += INFO) {
        u16 k, recs = 0;
        for (k = 1; k < count; k++) {
          r = record(d, k, 0);
          if (r && r[0] == KIND_REC && w16(r + 2) == (u16)a[0] && r[1] == f[0]) recs++;
        }
        clear(cat, INFO);
        MemMove(cat, f, NAME);
        p16(cat + 22, recs);
      }
      return OK;
    }
    case 0x064d: /* DBMGetNumCategories(table, &n) */
      t = find_table(d, (u16)a[0], 0);
      if (!t) return BAD_TABLE;
      if (a[1]) *(u32 *)a[1] = w16(t + 10);
      return OK;
    case 0x0656: { /* DBMGetOffset(table, category, index, record, order, &offset) */
      u32 *ids;
      u16 count, max;
      u8 key = 0, cat = (u8)a[1];
      t = find_table(d, (u16)a[0], 0);
      if (!t) return BAD_TABLE;
      if (a[2] && t[1] != 0xff) key = t[1];
      if (cat != ALL && !find_cat(t, cat)) cat = ALL;
      err = collect(d, (u16)a[0], cat, key, a[4] != 0, 0, 0, &ids, &count, &max);
      if (err) return err;
      err = BAD_REC;
      for (i = 0; i < count; i++)
        if (ids[i] == a[3]) {
          if (a[5]) *(u32 *)a[5] = i;
          err = OK;
          break;
        }
      MemPtrFree(ids);
      return err;
    }
    case 0x0627: /* DBMOpenSeqScanTable(table, index, offset, order, &scan) */
    case 0x0626: /* DBMOpenSeqScanCategory(table, category, index, offset, order, &scan) */
    case 0x0625: /* DBMOpenSearchScanTable(table, flag, data, &scan) */
    case 0x0624: /* DBMOpenSearchScanCategory(table, category, flag, data, &scan) */
    case 0x0623: /* DBMOpenIndexScanTable(table, index, key, &scan) */
    case 0x0509: /* DBMOpenIndexScanCategory(table, category, index, key, &scan) */
    case 0x0622: { /* DBMOpenCompSeqScanTable(table, &scan) */
      u32 *scan;
      u8 cat = ALL;
      if (sel == 0x0627) {
        scan = (u32 *)a[4];
        err = open_scan(d, (u16)a[0], cat, a[1], (s32)a[2], a[3], 0, 0, scan);
      } else if (sel == 0x0626) {
        scan = (u32 *)a[5];
        cat = (u8)a[1];
        err = open_scan(d, (u16)a[0], cat, a[2], (s32)a[3], a[4], 0, 0, scan);
      } else if (sel == 0x0625) {
        if (!a[2]) return FAIL;
        scan = (u32 *)a[3];
        err = open_scan(d, (u16)a[0], cat, 0, 0, 0, (const u8 *)a[2], a[1] != 0, scan);
      } else if (sel == 0x0624) {
        if (!a[3]) return FAIL;
        scan = (u32 *)a[4];
        cat = (u8)a[1];
        err = open_scan(d, (u16)a[0], cat, 0, 0, 0, (const u8 *)a[3], a[2] != 0, scan);
      } else if (sel == 0x0623) {
        if (!a[2]) return FAIL;
        scan = (u32 *)a[3];
        err = open_scan(d, (u16)a[0], cat, a[1], 0, 0, (const u8 *)a[2], 2, scan);
      } else if (sel == 0x0509) {
        if (!a[3]) return FAIL;
        scan = (u32 *)a[4];
        cat = (u8)a[1];
        err = open_scan(d, (u16)a[0], cat, a[2], 0, 0, (const u8 *)a[3], 2, scan);
      } else {
        scan = (u32 *)a[1];
        err = open_scan(d, (u16)a[0], cat, 0, 0, 0, 0, 0, scan);
      }
      if (!err) d->scan[(u16)*scan - 1].pad = cat == ALL ? 0 : cat;
      return err;
    }
    case 0x052f: /* DBMOpenSeqScanCatWithCursor(table, category, index, record, order, &scan) */
    case 0x0530: { /* DBMOpenSeqScanTableWithCursor(table, index, record, order, &scan) */
      u16 k = sel == 0x052f;
      u8 cat = k ? (u8)a[1] : ALL;
      u32 *scan = (u32 *)a[4 + k];
      err = open_scan(d, (u16)a[0], cat, a[1 + k], 0, a[3 + k], 0, 0, scan);
      if (err) return err;
      s = &d->scan[(u16)*scan - 1];
      s->pad = cat == ALL ? 0 : cat;
      for (i = 0; i < s->n; i++)     /* the next one given is that record */
        if (s->ids[i] == a[2 + k]) { s->cur = (s16)i - 1; break; }
      return OK;
    }
  }

  /* calls on an open scan */
  s = scan_of(d, a[0]);
  if (!s) return BAD_SCAN;
  switch (sel) {
    case 0x061e: /* DBMCloseScan(scan) */
      close_scan(s);
      return OK;
    case 0x0620: /* DBMGetNumResultsOfScan(scan, &n) */
      n = 0;
      for (i = 0; i < s->n; i++)
        if (find_rec(d, s->table, s->ids[i], 0, 0)) n++;
      if (a[1]) *(u32 *)a[1] = n;
      return OK;
    case 0x061f: /* DBMGetNextRecordId(scan, &record, &nfields, info) */
      err = step(d, s, 1, (u32 *)a[1], (u32 *)a[2], (u8 *)a[3]);
      break;
    case 0x0621: /* DBMGetPrevRecordId(...) */
      err = step(d, s, -1, (u32 *)a[1], (u32 *)a[2], (u8 *)a[3]);
      break;
    case 0x0658: /* DBMGetNextRecordIdWithJump(scan, jumps, ...): 1 is the next one */
      err = step(d, s, a[1] ? (s32)a[1] : 1, (u32 *)a[2], (u32 *)a[3], (u8 *)a[4]);
      break;
    case 0x0657: /* DBMGetPrevRecordIdWithJump */
      err = step(d, s, a[1] ? -(s32)a[1] : -1, (u32 *)a[2], (u32 *)a[3], (u8 *)a[4]);
      break;
    case 0x0727: /* DBMGetRecFieldInfo(scan, record, &nfields, info) */
      r = find_rec(d, s->table, a[1], 0, 0);
      if (!r) return BAD_REC;
      describe(r, (u32 *)a[2], (u8 *)a[3]);
      return OK;
    case 0x0615: /* DBMInsertRecord(scan, &record) */
      return insert(d, s, 0, 0, (u32 *)a[1]);
    case 0x064e: /* DBMInsertRecordWithField(scan, n, FieldData *, &record) */
      return insert(d, s, (u16)a[1], (const u8 *)a[2], (u32 *)a[3]);
    case 0x0616: /* DBMSetFieldContent(scan, record, FieldData *) */
      if (!a[2]) return FAIL;
      return change(d, s->table, a[1], -1, 1, (const u8 *)a[2], -1);
    case 0x0611: /* DBMDeleteFieldContent(scan, record, field) */
      return change(d, s->table, a[1], (u8)a[2], 0, 0, -1);
    case 0x0612: /* DBMDeleteRecord(scan, record, type) */
      if (!find_rec(d, s->table, a[1], &index, 0)) return BAD_REC;
      d->wrote = 1;
      return DmRemoveRecord(d->db, index) ? FAIL : OK;
    case 0x0613: /* DBMGetFieldLength(scan, record, field, &len) */
      err = get_field(d, s, a[1], (u8)a[2], &f);
      if (a[3]) *(u32 *)a[3] = err ? 0 : w16(f + 2);
      return err;
    case 0x0614: /* DBMGetRecordField(scan, record, field, size, &type, buffer) */
      err = get_field(d, s, a[1], (u8)a[2], &f);
      if (err) return err;
      if (a[4]) *(u32 *)a[4] = f[1];
      if (a[5]) {
        u16 len = w16(f + 2);
        if (f[1] == INT2 || f[1] == INT4) {
          MemMove((void *)a[5], f + 4, len);
          if (f[1] == INT4) p32((u8 *)a[5], cv_date_value(w32(f + 4)));
        } else {
          u32 size = a[3];
          if (size < len) len = (u16)size;
          if (len) MemMove((void *)a[5], f + 4, len);
          /* added in 32 bits: -mshort would do pointer + len in 16 */
          /* a program asks for a text with the length it read for the field
           * and expects the end to be put after that */
          if (size > len || (f[1] == STRING && size == len)) *(char *)(a[5] + len) = 0;
        }
      }
      return OK;
    case 0x0554: /* DBMGetRecordFieldPtr(scan, record, field, FieldData *) */
      err = get_field(d, s, a[1], (u8)a[2], &f);
      if (err) return err;
      if (!a[3]) return FAIL;
      return field_data(d, f, (u8 *)a[3]);
    case 0x0555: { /* DBMGetRecordAllFieldsPtr(scan, record, n, FieldData[]) */
      u8 *fd = (u8 *)a[3];
      u16 id, done = 0;
      r = find_rec(d, s->table, a[1], 0, 0);
      if (!r) return BAD_REC;
      if (!fd) return FAIL;
      for (id = 0; id < MAXFIELDS && done < (u16)a[2]; id++) {
        f = find_field(r, (u8)id);
        if (!f) continue;
        err = field_data(d, f, fd);
        if (err) return err;
        fd += 14;
        done++;
      }
      return OK;
    }
    case 0x0628: /* DBMGetRecordStatus(scan, record, flag, &value) */
      r = find_rec(d, s->table, a[1], 0, 0);
      if (!r) return BAD_REC;
      if ((u16)a[2] > 7 || !a[3]) return FAIL;
      *(u32 *)a[3] = r[8] >> (u16)a[2] & 1;
      return OK;
    case 0x0629: /* DBMResetRecordStatus(scan, record, flag) */
    case 0x062a: /* DBMSetRecordStatus */
      return set_status(d, s->table, a[1], (u16)a[2], sel == 0x062a);
    case 0x061a: /* DBMGetCategoryOfRecord(scan, record, &category) */
      r = find_rec(d, s->table, a[1], 0, 0);
      if (!r) return BAD_REC;
      if (a[2]) *(u8 *)a[2] = r[1];
      return OK;
    case 0x061d: /* DBMSetCategoryOfRecord(scan, record, category) */
      t = find_table(d, s->table, 0);
      if (!t) return BAD_TABLE;
      if (!find_cat(t, (u8)a[2])) return BAD_CAT;
      return change(d, s->table, a[1], -1, 0, 0, (u8)a[2]);
    case 0x0548: /* DBMDeleteAllRecords(scan) */
      d->wrote = 1;
      for (i = 0; i < s->n; i++)
        if (find_rec(d, s->table, s->ids[i], &index, 0) && DmRemoveRecord(d->db, index)) return FAIL;
      s->n = 0;
      s->cur = -1;
      return OK;
    default:
      return FAIL;
  }
  /* after a step: a program which looked for a key expects to be told that
   * the record is the one (DBM_OK_MATCH) */
  return err == OK && s->used == 2 ? OK_MATCH : err;
}

/* every DBM selector of the SDK; the ones not handled above report failure */
static int is_dbm(u16 sel) {
  u16 trap = sel >> 8, n = sel & 255;
  if (trap == 6) return (n >= 3 && n <= 42) || (n >= 76 && n <= 79) || (n >= 86 && n <= 88);
  if (trap == 5) return n == 9 || (n >= 45 && n <= 54) || n == 72 || n == 73 || (n >= 83 && n <= 85);
  return sel == 0x0727 || sel == 0x074b || sel == 0x0770;
}

static int is_there(u16 sel) {
  switch (sel) {
    case 0x0509:
    case 0x052f:
    case 0x0530:
    case 0x0533:
    case 0x0555:
    case 0x0628:
    case 0x0629:
    case 0x062a:
    case 0x0623:
    case 0x0548:
    case 0x0554:
    case 0x0604:
    case 0x0606:
    case 0x0608:
    case 0x0609:
    case 0x060b:
    case 0x060d:
    case 0x060e:
    case 0x0611:
    case 0x0612:
    case 0x0613:
    case 0x0614:
    case 0x0615:
    case 0x0616:
    case 0x0617:
    case 0x0618:
    case 0x0619:
    case 0x061a:
    case 0x061c:
    case 0x061d:
    case 0x061e:
    case 0x061f:
    case 0x0620:
    case 0x0621:
    case 0x0622:
    case 0x0624:
    case 0x0625:
    case 0x0626:
    case 0x0627:
    case 0x064c:
    case 0x064d:
    case 0x064e:
    case 0x064f:
    case 0x0656:
    case 0x0657:
    case 0x0658:
    case 0x0727:
    case 0x074b:
    case 0x0770:
      return 1;
  }
  return 0;
}

/* PumpkinOS writes the number of the next record only when a database is
 * closed; after an application which was ended without that, a new record can
 * take the number of an old one and replace it. So the database is closed
 * after every change, and opened again by the next call. */
static void settle(CvDb *d) {
  if (!d->wrote || !d->db) return;
  DmCloseDatabase(d->db);
  d->db = 0;
  d->wrote = 0;
}

int cvdb_call(CvDb *d, u16 sel, u32 *a, u32 *result) {
  if (sel == CVDB_IMPORT) {
    *result = (u32)(s32)(open_db(d) ? import(d, (const u8 *)a[0]) : FAIL);
    settle(d);
    return 1;
  }
  if (!is_dbm(sel)) return 0;
  *result = (u32)(s32)FAIL;
  /* DBMDestroyDB would throw away the user's data: not there either */
  if (!is_there(sel)) return 2;
  if (!d->shut && open_db(d)) *result = (u32)(s32)call(d, sel, a);
  settle(d);
  return 1;
}

__attribute__((section(".text.near"))) void cvdb_close(CvDb *d) {
  u16 i;
  for (i = 0; i < CVDB_SCANS; i++)
    if (d->scan[i].used) close_scan(&d->scan[i]);
  while (d->strings) {
    Kept *k = d->strings;
    d->strings = k->next;
    MemPtrFree(k);
  }
  if (d->db) DmCloseDatabase(d->db);
  d->db = 0;
}
