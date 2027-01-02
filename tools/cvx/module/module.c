/* The CellVic module: a Palm application which makes Palm applications out of
 * the CellVic files PumpkinOS received. It carries the runtime, so a newer
 * module is all it takes to bring a newer runtime: the applications are made
 * again from the files, which are kept.
 *
 * PumpkinOS (deploy.c) stores each .cvx and .cvd it receives as a database of
 * creator 'CvMd', type 'CVXn' or 'CVDn' (new), name "....new": record 0 is ours
 * (State), the rest is the file. A new file becomes the kept one ('CVXa',
 * 'CVDa') only once the application is made from it; an application is made
 * under a temporary name and takes the place of the old one only when it is
 * complete. So a failure leaves the old application and the old file.
 *
 * Built -mshort, without globals. A pointer plus a 32 bit offset would be done
 * in 16 bits: at() is used for that. Same conversion as cvx2prc.py. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef short s16;
typedef long s32;

#ifndef MODULE_VERSION
#error "MODULE_VERSION comes from build.sh"
#endif

#define CREATOR 0x43764d64UL    /* CvMd */
#define SOURCE 0x43565861UL     /* CVXa */
#define TABLES 0x43564461UL     /* CVDa */
#define SOURCE_NEW 0x4356586eUL /* CVXn */
#define TABLES_NEW 0x4356446eUL /* CVDn */
#define TEMPORARY 0x4356746dUL  /* CVtm */
#define APPL 0x6170706cUL       /* appl */
#define RESULT "CellVic Result" /* read and deleted by the Launcher */
#define MESSAGE 3000         /* room for a line for each file; shortened at the end */
/* State.flags */
#define COMPLETE 1              /* the whole file is there */
#define SWAPPING 2              /* the application is being replaced */
#define REMOVED 4               /* the user deleted the application */
#define CHUNK 0x8000UL
#define SOURCES 48
#define TRUE_BYTE 0x0100        /* a Boolean argument, in its half of a word */

void *MemPtrNew(u32 size);
u16 MemPtrFree(void *p);
u16 MemSet(void *p, u32 n, u16 v_high);
u16 MemMove(void *d, const void *s, u32 n);
void *MemHandleLock(void *h);
u16 MemHandleUnlock(void *h);
u32 MemHandleSize(void *h);
void *DmGet1Resource(u32 type, u16 id);
void *DmNewResource(void *db, u32 type, u16 id, u32 size);
u16 DmReleaseResource(void *h);
u16 DmWrite(void *rec, u32 offset, const void *src, u32 n);
u16 DmCreateDatabase(u16 card, const char *name, u32 creator, u32 type, u16 resource);
u16 DmDeleteDatabase(u16 card, u32 id);
u32 DmFindDatabase(u16 card, const char *name);
void *DmOpenDatabase(u16 card, u32 id, u16 mode);
u16 DmCloseDatabase(void *db);
u16 DmNumRecords(void *db);
void *DmQueryRecord(void *db, u16 index);
void *DmGetRecord(void *db, u16 index);
u16 DmReleaseRecord(void *db, u16 index, u16 dirty);
void *DmNewRecord(void *db, u16 *at, u32 size);
u16 DmDatabaseInfo(u16 card, u32 id, char *name, void *attr, void *version, void *cr, void *mod, void *bck,
                   void *num, void *appinfo, void *sortinfo, void *type, void *creator);
u16 DmSetDatabaseInfo(u16 card, u32 id, const char *name, void *attr, void *version, void *cr, void *mod, void *bck,
                      void *num, void *appinfo, void *sortinfo, const u32 *type, void *creator);
u16 DmGetNextDatabaseByTypeCreator(u16 first, void *state, u32 type, u32 creator, u16 latest, u16 *card, u32 *id);
u16 SysAppStartup(s16 **info, void **prev, void **globals);
u16 SysAppExit(s16 *info, void *prev, void *globals);
u16 SysHandleEvent(void *event);
void EvtGetEvent(void *event, s32 timeout);
void WinDrawChars(const char *s, s16 len, s16 x, s16 y);
u16 StrLen(const char *s);

/* record 0 of a file: the module version which made the application, and the
 * one which failed to */
typedef struct { u8 flags, failed; u16 version; char title[32]; } State;

static const u8 *at(const u8 *p, u32 off) { return (const u8 *)((u32)p + off); }
/* volatile: with -mshort, gcc (13) merges the byte loads of a 32 bit value into
 * one 16 bit load and loses the other half */
static u16 be16(const u8 *p) {
  const volatile u8 *v = p;
  return (u16)(v[0] << 8 | v[1]);
}
static u32 be32(const u8 *p) { return (u32)be16(p) << 16 | be16(p + 2); }

static void copy_name(char *to, const char *from, u16 size) {
  u16 i;
  for (i = 0; i + 1 < size && from[i]; i++) to[i] = from[i];
  for (; i < size; i++) to[i] = 0;
}

/* the ids of the stored files of one kind */
static u16 sources(u32 type, u32 *ids) {
  u8 search[64];
  u16 n = 0, card, first = TRUE_BYTE;
  u32 id;
  while (n < SOURCES &&
         !DmGetNextDatabaseByTypeCreator(first, search, type, CREATOR, 0, &card, &id)) {
    ids[n++] = id;
    first = 0;
  }
  return n;
}

/* record 0 alone */
static int state_of(u32 id, State *state) {
  void *db = DmOpenDatabase(0, id, 1), *h;
  int ok = 0;
  if (!db) return 0;
  h = DmQueryRecord(db, 0);
  if (h && MemHandleSize(h) >= sizeof(State)) {
    MemMove(state, MemHandleLock(h), sizeof(State));
    MemHandleUnlock(h);
    ok = 1;
  }
  DmCloseDatabase(db);
  return ok;
}

/* the state and the whole file of a source; 0 if there is no memory for it */
static u8 *load(u32 id, State *state, u32 *size) {
  void *db = DmOpenDatabase(0, id, 1), *h;
  u16 i, n;
  u32 total = 0, off = 0;
  u8 *file = 0;
  if (!db) return 0;
  n = DmNumRecords(db);
  if (n < 2 || !(h = DmQueryRecord(db, 0)) || MemHandleSize(h) < sizeof(State)) goto out;
  MemMove(state, MemHandleLock(h), sizeof(State));
  MemHandleUnlock(h);
  for (i = 1; i < n; i++)
    if ((h = DmQueryRecord(db, i))) total += MemHandleSize(h);
  file = MemPtrNew(total);
  if (!file) goto out;
  for (i = 1; i < n; i++)
    if ((h = DmQueryRecord(db, i))) {
      u32 len = MemHandleSize(h);
      MemMove((void *)at(file, off), MemHandleLock(h), len);
      MemHandleUnlock(h);
      off += len;
    }
  *size = total;
out:
  DmCloseDatabase(db);
  return file;
}

static void save(u32 id, const State *state) {
  void *db = DmOpenDatabase(0, id, 3), *h;
  if (!db) return;
  h = DmGetRecord(db, 0);
  if (h) {
    DmWrite(MemHandleLock(h), 0, state, sizeof(State));
    MemHandleUnlock(h);
    DmReleaseRecord(db, 0, TRUE_BYTE);
  }
  DmCloseDatabase(db);
}

static int put(void *db, u32 type, u16 id, const void *data, u32 size) {
  void *h = DmNewResource(db, type, id, size), *p;
  u16 err;
  if (!h) return 0;
  p = MemHandleLock(h);
  err = size ? DmWrite(p, 0, data, size) : 0;
  MemHandleUnlock(h);
  DmReleaseResource(h);
#ifdef FAULT_PUT                /* tests: as if the storage were full */
  if (type == 0x43565874UL) return 0;
#endif
  return !err;
}

/* the a.out header (OMAGIC) of the program, after a loader of varying length */
static int program(const u8 *d, u32 len, u32 *start, u32 *sizes) {
  u32 res_at, p;
  if (len < 0x60) return 0;
  res_at = be32(d + 0x14);
  if (res_at > len) return 0;
  for (p = 0x40; p + 32 < len && p < 0x1000; p += 2) {
    const u8 *h = at(d, p);
    u32 text = be32(h + 4), data = be32(h + 8), tr = be32(h + 24), dr = be32(h + 28);
    if (be32(h) != 0x20107 || be32(h + 20)) continue;
    if (text > 0x80000 || data > 0x80000 || tr > 0xfff0 || dr > 0xfff0) continue;
    if (p + 32 + text + data + tr + dr > res_at) continue;
    *start = p + 32;
    sizes[0] = text;
    sizes[1] = data;
    sizes[2] = be32(h + 12);    /* bss */
    sizes[3] = tr;
    sizes[4] = dr;
    return 1;
  }
  return 0;
}

/* Does a program name the table of a .cvd? The first 20 bytes of the file are
 * the name; digits at its end (a date) are put on by the program, if at all. */
static int uses_table(const u8 *d, u32 len, const u8 *cvd) {
  u16 n = 0, k;
  u32 i;
  while (n < 20 && cvd[n]) n++;
  while (n > 4 && cvd[n - 1] >= '0' && cvd[n - 1] <= '9') n--;
  if (n < 4) return 0;
  for (i = 0; i + n <= len; i++) {
    const u8 *p = at(d, i);
    for (k = 0; k < n && p[k] == cvd[k]; k++) {}
    if (k == n) return 1;
  }
  return 0;
}

/* "Cv " and the name inside a .cvx, 31 bytes; 0 if there is none */
static int make_title(const u8 *d, u32 len, char *title) {
  u32 name_at;
  u16 k;
  if (len < 0x60) return 0;
  name_at = be32(d + 4) - 0x70000;
  if (name_at >= len) return 0;
  title[0] = 'C'; title[1] = 'v'; title[2] = ' ';
  for (k = 3; k < 31 && name_at + (k - 3) < len && *at(d, name_at + (k - 3)); k++)
    title[k] = (char)*at(d, name_at + (k - 3));
  for (; k < 32; k++) title[k] = 0;
  return 1;
}

static u32 le32(const u8 *b) {
  const volatile u8 *p = b;
  return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* does all of a .cvd read? (check_cvd of cvx2prc.py) */
static int check_cvd(const u8 *d, u32 len) {
  u32 fields, records, off = 24, i, j, size;
  if (len <= 24 || len > 65000) return 0;
  fields = le32(at(d, 20));
  if (!fields || fields > 32) return 0;
  for (i = 0; i < fields; i++, off += 23)
    if (off + 23 > len || *at(d, off + 22) > 3) return 0;
  if (off + 5 > len) return 0;
  records = le32(at(d, off + 1));
  off += 5;
  for (i = 0; i < records; i++) {
    u8 n;
    if (off >= len) return 0;
    n = *at(d, off);
    off++;
    if (n > 32) return 0;
    for (j = 0; j < n; j++) {
      u8 kind;
      if (off + 6 > len) return 0;
      kind = *at(d, off + 1);
      size = le32(at(d, off + 2));
      if (kind > 3 || size > 16000 || (kind <= 1 && size != (u32)(2 << kind))) return 0;
      off += 6 + size;
    }
  }
  return off == len;
}

/* add "name what" to the message for the user */
static void report(char *message, const char *name, const char *what) {
  u16 n = StrLen(message);
  const char *part[4];
  u16 i, k;
  part[0] = n ? "\n" : "";
  part[1] = name;
  part[2] = " ";
  part[3] = what;
  /* whole lines only */
  for (i = 0, k = 1; i < 4; i++) k += StrLen(part[i]);
  if (n + k > MESSAGE) return;
  for (i = 0; i < 4; i++)
    for (k = 0; part[i][k] && n + 1 < MESSAGE; k++) message[n++] = part[i][k];
  message[n] = 0;
}

static int ends_with(const char *line, u16 n, const char *end) {
  u16 m = StrLen(end), i;
  if (n < m) return 0;
  for (i = 0; i < m && line[n - m + i] == end[i]; i++) {}
  return i == m;
}

/* A message which is too long for the screen: the applications which went well
 * are counted, and of the other lines the first ones are shown. */
static void shorten(char *message) {
  char *out;
  u16 i, k, n, lines = 1, good = 0, others = 0;
  for (i = 0; message[i]; i++)
    if (message[i] == '\n') lines++;
  if (lines <= 6 || !(out = MemPtrNew(MESSAGE))) return;
  out[0] = 0;
  for (i = 0; message[i]; i += n + (message[i + n] ? 1 : 0)) {
    for (n = 0; message[i + n] && message[i + n] != '\n'; n++) {}
    if (ends_with(message + i, n, "설치했습니다.") || ends_with(message + i, n, "업데이트했습니다.")) {
      good++;
    } else if (++others <= 4) {
      u16 at = StrLen(out);
      if (at) out[at++] = '\n';
      for (k = 0; k < n; k++) out[at++] = message[i + k];
      out[at] = 0;
    }
  }
  message[0] = 0;
  if (good) {
    char count[] = "00개";
    count[0] = (char)('0' + good / 10);
    count[1] = (char)('0' + good % 10);
    report(message, good < 10 ? count + 1 : count, "설치·업데이트했습니다.");
  }
  k = StrLen(message);
  if (k && out[0]) message[k++] = '\n';
  for (i = 0; out[i]; i++) message[k++] = out[i];
  message[k] = 0;
  if (others > 4) report(message, "그 밖의", "알림이 더 있습니다.");
  MemPtrFree(out);
}

static void delete_named(const char *name) {
  u32 id = DmFindDatabase(0, name);
  if (id) DmDeleteDatabase(0, id);
}

/* .cvx file -> the Palm application, which replaces the one of the same title.
 * src and state are the file's, to note the time in which there is none.
 * 1 made, 0 failed (the old one is still there), -1 not a file for this. */
static int convert(const u8 *d, u32 len, char *title, const u8 *runtime, u32 runtime_size, u32 src, State *state) {
  static const u8 code0[16] = { 0, 0, 0, 4, 0, 0, 0, 4 };
  u32 start, sizes[5], meta[6], res_at, name_at, off, id, i, relocs;
  const u8 *res, *name;
  char creator[4];
  u32 old;
  void *db, *h;
  u16 k, j, forms = 0, ok = 1;
  u32 ids[SOURCES];
  u16 cvd = 0;
  u8 *colours = 0;
  u32 colours_size = 0;

  if (!make_title(d, len, title) || !program(d, len, &start, sizes)) return -1;
  res_at = be32(d + 0x14);
  name_at = be32(d + 4) - 0x70000;
  name = at(d, name_at);

  /* creator: "Cv" and two letters of the name, one '?' for each letter which is
   * not ASCII */
  creator[0] = 'C'; creator[1] = 'v';
  for (k = 0, j = 2; j < 4; j++) {
    u8 ch = name[k];
    if (!ch) { creator[j] = 'x'; continue; }
    creator[j] = ch < 0x80 ? (char)ch : '?';
    k += ch >= 0x81 && name[k + 1] ? 2 : 1;
  }

  /* colours drawn up for this program: read now, DmGet1Resource looks into the
   * database opened last */
  for (k = 0; !colours && (h = DmGet1Resource(0x43564343UL /* CVCC */, (u16)(1000 + k))); k++) {
    const u8 *c = MemHandleLock(h);
    if (be32(c) == be32(d)) {
      colours_size = MemHandleSize(h) - 4;
      colours = MemPtrNew(colours_size);
      if (colours) MemMove(colours, c + 4, colours_size);
    }
    MemHandleUnlock(h);
    DmReleaseResource(h);
  }

  delete_named("CellVic Temporary");
  db = 0;
  if (!DmCreateDatabase(0, "CellVic Temporary", be32((const u8 *)creator), TEMPORARY, TRUE_BYTE)) {
    old = DmFindDatabase(0, "CellVic Temporary");
    if (old) db = DmOpenDatabase(0, old, 3);
  }
  if (!db) {
    delete_named("CellVic Temporary");
    if (colours) MemPtrFree(colours);
    return 0;
  }

  meta[0] = sizes[0]; meta[1] = sizes[1]; meta[2] = sizes[2];
  meta[3] = sizes[3]; meta[4] = sizes[4]; meta[5] = be32(d);
  relocs = sizes[3] + sizes[4];
  ok &= put(db, 0x636f6465UL /* code */, 0, code0, 16);
  ok &= put(db, 0x636f6465UL, 1, runtime, runtime_size);
  ok &= put(db, 0x7441494eUL /* tAIN */, 1000, title, (u32)StrLen(title) + 1);
  ok &= put(db, 0x4356586dUL /* CVXm */, 1000, meta, 24);
  {                             /* "Ver 1.0" follows the name */
    char version[16];
    u32 p = name_at, n = 0;
    while (p < len && d[p]) p++;
    while (p < len && !d[p]) p++;
    if (p + 3 < len && d[p] == 'V' && d[p + 1] == 'e' && d[p + 2] == 'r') {
      while (n < 15 && p + n < len && d[p + n]) { version[n] = (char)d[p + n]; n++; }
      version[n] = 0;
      ok &= put(db, 0x74766572UL /* tver */, 1000, version, n + 1);
    }
  }
  ok &= put(db, 0x43565872UL /* CVXr */, 1000, at(d, start + sizes[0] + sizes[1]), relocs);

  /* resource directory: 4 zero bytes, then {kind, id, size, offset, 0} */
  res = at(d, res_at);
  for (off = 4; res_at + off + 16 <= len; off += 16) {
    const u8 *e = at(res, off);
    u16 kind = be16(e), ident = be16(e + 2);
    u32 size = be32(e + 4), where = be32(e + 8), type = 0;
    if (!kind) break;
    if (kind == 50 || kind == 52) { type = 0x43565866UL /* CVXf */; forms++; }
    else if (kind == 51) type = 0x4356586eUL /* CVXn */;
    else if (kind == 55) type = 0x43565862UL /* CVXb */;
    if (!type) continue;
    if (size > 0xfff0 || res_at + where + size > len) { ok = 0; break; }
    ok &= put(db, type, ident, at(res, where), size);
  }

  /* a resource stops short of 64 KB: the program goes in 32 KB pieces */
  for (i = 0, id = 1000; i < sizes[0] + sizes[1]; i += CHUNK, id++) {
    u32 n = sizes[0] + sizes[1] - i;
    ok &= put(db, 0x43565874UL /* CVXt */, (u16)id, at(d, start + i), n > CHUNK ? CHUNK : n);
  }

  /* the tables which came for this program */
  k = sources(TABLES, ids);
  for (j = 0; j < k; j++) {
    State state;
    u32 size;
    u8 *file = load(ids[j], &state, &size);
    if (!file) continue;
    if (size > 24 && size <= 65000 && uses_table(d, len, file))
      ok &= put(db, 0x43565864UL /* CVXd */, (u16)(1000 + cvd++), file, size);
    MemPtrFree(file);
  }

  if (colours) ok &= put(db, 0x43565870UL /* CVXp */, 1000, colours, colours_size);

  DmCloseDatabase(db);
  if (colours) MemPtrFree(colours);
  if (!forms) {
    delete_named("CellVic Temporary");
    return -1;
  }
  old = DmFindDatabase(0, "CellVic Temporary");
  if (!ok || !old) {
    delete_named("CellVic Temporary");
    return 0;
  }

  /* complete: it takes the old one's place */
  state->flags |= SWAPPING;
  save(src, state);
  {
    u32 app = DmFindDatabase(0, title), type = APPL;
    if (app && DmDeleteDatabase(0, app)) {
      delete_named("CellVic Temporary");
      state->flags &= (u8)~SWAPPING;
      save(src, state);
      return 0;
    }
#ifdef FAULT_KILL               /* tests: as if stopped here */
    SysAppExit(0, 0, 0);
#endif
    if (DmSetDatabaseInfo(0, old, title, 0, 0, 0, 0, 0, 0, 0, 0, &type, 0)) return 0;
  }
  state->flags &= (u8)~SWAPPING;
  return 1;
}

/* a new file becomes the kept one, under its name without ".new" */
static void keep(u32 id, u32 type) {
  char name[32];
  u16 n;
  if (DmDatabaseInfo(0, id, name, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)) return;
  n = StrLen(name);
  if (n < 5) return;
  name[n - 4] = 0;
  delete_named(name);
  DmSetDatabaseInfo(0, id, name, 0, 0, 0, 0, 0, 0, 0, 0, &type, 0);
}

/* the state of the file kept under the name of a new one */
static int kept_state(u32 id, State *state) {
  char name[32];
  u16 n;
  u32 kept;
  if (DmDatabaseInfo(0, id, name, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)) return 0;
  n = StrLen(name);
  if (n < 5) return 0;
  name[n - 4] = 0;
  kept = DmFindDatabase(0, name);
  return kept && state_of(kept, state);
}

/* one file with a program: make its application if that is due */
static void app_file(u32 id, int new_file, u8 **cvd, u16 tables, const u8 *runtime, u32 runtime_size, char *message) {
  State state, old;
  u32 size;
  u8 *file;
  u16 j;
  int due, result, had;
  char title[32];

  if (!state_of(id, &state)) return;
  if (new_file && !(state.flags & COMPLETE)) {
    DmDeleteDatabase(0, id);            /* it arrived in part only */
    return;
  }
  if (!new_file) {
    if (state.flags & REMOVED) return;
    if (state.version && !(state.flags & SWAPPING) && !DmFindDatabase(0, state.title)) {
      state.flags |= REMOVED;           /* the user deleted the application */
      save(id, &state);
      return;
    }
  }
  due = (state.version != MODULE_VERSION && state.failed != MODULE_VERSION) || (state.flags & SWAPPING);
  for (j = 0; j < tables && !due; j++)
    if (cvd[j]) break;
  if (!due && (new_file || j >= tables)) return;
  file = load(id, &state, &size);
  if (!file) {
    if (new_file) report(message, "CellVic", "메모리가 부족합니다.");
    return;
  }
  for (j = 0; j < tables && !due; j++)
    if (cvd[j] && uses_table(file, size, cvd[j])) due = 1;
  if (due) {
    had = new_file && kept_state(id, &old) && old.version && DmFindDatabase(0, old.title);
    result = convert(file, size, title, runtime, runtime_size, id, &state);
    if (result > 0) {
      /* the name of the program changed: the application under the old one */
      if (had && DmFindDatabase(0, old.title) != DmFindDatabase(0, title)) delete_named(old.title);
      state.version = MODULE_VERSION;
      state.failed = 0;
      copy_name(state.title, title, 32);
      save(id, &state);
      if (new_file) {
        keep(id, SOURCE);
        report(message, title, had ? "업데이트했습니다." : "설치했습니다.");
      }
    } else {
      u8 told = new_file && state.failed;  /* a new file is reported once */
      state.failed = MODULE_VERSION;
      save(id, &state);
      if (told) {
        MemPtrFree(file);
        return;
      }
      if (!make_title(file, size, title)) copy_name(title, "CellVic 파일", 32);
      report(message, title, result < 0 ? "지원하지 않는 파일입니다." : "변환에 실패했습니다.");
      if (had || (!new_file && DmFindDatabase(0, state.title))) report(message, " ", "기존 앱은 그대로입니다.");
    }
  }
  MemPtrFree(file);
}

static void tell(const char *message) {
  void *db, *h;
  u16 where = 0;
  u32 id, n = (u32)StrLen(message) + 1;
  delete_named(RESULT);
  if (n == 1 || DmCreateDatabase(0, RESULT, CREATOR, 0x43567273UL /* CVrs */, 0)) return;
  id = DmFindDatabase(0, RESULT);
  db = id ? DmOpenDatabase(0, id, 3) : 0;
  if (!db) return;
  h = DmNewRecord(db, &where, n);
  if (h) {
    DmWrite(MemHandleLock(h), 0, message, n);
    MemHandleUnlock(h);
    DmReleaseRecord(db, where, TRUE_BYTE);
  }
  DmCloseDatabase(db);
}

/* Brings the applications up to date with the files and with this module.
 * The runtime is read before any other database is opened. */
static void sync(void) {
  u32 ids[SOURCES], tables[SOURCES], runtime_size, size;
  u16 n, t, i, j;
  void *rh = DmGet1Resource(0x43565852UL /* CVXR */, 1000);
  const u8 *runtime;
  State state;
  u8 *file, *cvd[SOURCES];
  char *message;

  if (!rh) return;
  if (!(message = MemPtrNew(MESSAGE))) return;
  runtime_size = MemHandleSize(rh);
  runtime = MemHandleLock(rh);
  message[0] = 0;
  delete_named("CellVic Temporary");    /* left from a run which was stopped */

  /* new data files which read take the place of the kept ones */
  n = sources(TABLES_NEW, ids);
  for (i = 0; i < n; i++) {
    file = load(ids[i], &state, &size);
    if (!file) continue;
    char name[21];
    copy_name(name, (const char *)file, 21);
    if ((state.flags & COMPLETE) && check_cvd(file, size)) {
      keep(ids[i], TABLES);
      report(message, name, "데이터를 받았습니다.");
    } else {
      report(message, name, "데이터 파일을 읽을 수 없습니다.");
      DmDeleteDatabase(0, ids[i]);
    }
    MemPtrFree(file);
  }

  /* tables which are new: the programs which use them are made again */
  t = sources(TABLES, tables);
  for (j = 0; j < t; j++) {
    cvd[j] = 0;
    file = load(tables[j], &state, &size);
    if (file && size > 24 && state.version != MODULE_VERSION) cvd[j] = file;
    else if (file) MemPtrFree(file);
  }

  n = sources(SOURCE, ids);
  for (i = 0; i < n; i++) app_file(ids[i], 0, cvd, t, runtime, runtime_size, message);
  n = sources(SOURCE_NEW, ids);
  for (i = 0; i < n; i++) app_file(ids[i], 1, cvd, t, runtime, runtime_size, message);

  for (j = 0; j < t; j++) {
    if (!cvd[j]) continue;
    MemPtrFree(cvd[j]);
    if (!state_of(tables[j], &state)) continue;
    state.version = MODULE_VERSION;
    save(tables[j], &state);
  }
  shorten(message);
  tell(message);
  MemPtrFree(message);
  MemHandleUnlock(rh);
  DmReleaseResource(rh);
}

static void line(const char *s, s16 y) { WinDrawChars(s, (s16)StrLen(s), 4, y); }

/* opened from the launcher: what there is */
static void show(void) {
  u32 apps[SOURCES];
  u16 n, i, shown = 0;
  State state;
  char version[] = "버전 00";
  s16 event[12];

  version[StrLen(version) - 2] = (char)('0' + (MODULE_VERSION >= 10 ? MODULE_VERSION / 10 : 0));
  version[StrLen(version) - 1] = (char)('0' + MODULE_VERSION % 10);
  line("셀빅 모듈", 4);
  line(version, 18);
  line(".cvx 파일을 공유하면 설치합니다.", 36);
  n = sources(SOURCE, apps);
  for (i = 0; i < n && shown < 6; i++) {
    if (!state_of(apps[i], &state)) continue;
    if (state.version && DmFindDatabase(0, state.title)) line(state.title, (s16)(54 + 14 * shown++));
  }
  do {
    EvtGetEvent(event, -1);
    SysHandleEvent(event);
  } while (event[0] != 22 /* appStopEvent */);
}

__attribute__((section(".text.start"))) u32 start(void) {
  s16 *info = 0;
  void *prev = 0, *globals = 0;

  if (SysAppStartup(&info, &prev, &globals) || !info) return 0;
  /* 0: opened; 32768: PumpkinOS installed something */
  if (info[0] == 0 || (u16)info[0] == 0x8000) sync();
  if (info[0] == 0) show();
  SysAppExit(info, prev, globals);
  return 0;
}
