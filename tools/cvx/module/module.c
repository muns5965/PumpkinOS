/* The CellVic module: a Palm application which makes Palm applications out of
 * the CellVic files PumpkinOS received. It carries the runtime, so a newer
 * module is all it takes to bring a newer runtime: the applications are made
 * again from the files, which are kept.
 *
 * PumpkinOS (deploy.c) stores each .cvx and .cvd as a database of creator
 * 'CvMd', type 'CVXa' or 'CVDa': record 0 is ours (State), the rest is the file.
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
u16 DmGetNextDatabaseByTypeCreator(u16 first, void *state, u32 type, u32 creator, u16 latest, u16 *card, u32 *id);
u16 SysAppStartup(s16 **info, void **prev, void **globals);
u16 SysAppExit(s16 *info, void *prev, void *globals);
u16 SysHandleEvent(void *event);
void EvtGetEvent(void *event, s32 timeout);
void WinDrawChars(const char *s, s16 len, s16 x, s16 y);
u16 StrLen(const char *s);

typedef struct { u32 version; char title[32]; } State; /* record 0 of a source */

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
  if (!h) return 0;
  p = MemHandleLock(h);
  if (size) DmWrite(p, 0, data, size);
  MemHandleUnlock(h);
  DmReleaseResource(h);
  return 1;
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

/* .cvx file -> the Palm application; its name goes into title */
static int convert(const u8 *d, u32 len, char *title, const u8 *runtime, u32 runtime_size) {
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

  if (!program(d, len, &start, sizes)) return 0;
  res_at = be32(d + 0x14);
  name_at = be32(d + 4) - 0x70000;
  if (name_at >= len) return 0;
  name = at(d, name_at);

  /* "Cv " and the name, 31 bytes; creator: "Cv" and two letters of the name,
   * one '?' for each letter which is not ASCII */
  title[0] = 'C'; title[1] = 'v'; title[2] = ' ';
  for (k = 3; k < 31 && name_at + (k - 3) < len && name[k - 3]; k++) title[k] = (char)name[k - 3];
  for (; k < 32; k++) title[k] = 0;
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

  old = DmFindDatabase(0, title);
  if (old && DmDeleteDatabase(0, old)) return 0;
  if (DmCreateDatabase(0, title, be32((const u8 *)creator), 0x6170706cUL /* appl */, TRUE_BYTE)) return 0;
  old = DmFindDatabase(0, title);
  db = old ? DmOpenDatabase(0, old, 3) : 0;
  if (!db) return 0;

  meta[0] = sizes[0]; meta[1] = sizes[1]; meta[2] = sizes[2];
  meta[3] = sizes[3]; meta[4] = sizes[4]; meta[5] = be32(d);
  relocs = sizes[3] + sizes[4];
  ok &= put(db, 0x636f6465UL /* code */, 0, code0, 16);
  ok &= put(db, 0x636f6465UL, 1, runtime, runtime_size);
  ok &= put(db, 0x7441494eUL /* tAIN */, 1000, title, (u32)StrLen(title) + 1);
  ok &= put(db, 0x4356586dUL /* CVXm */, 1000, meta, 24);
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
  if (!ok || !forms) {
    old = DmFindDatabase(0, title);
    if (old) DmDeleteDatabase(0, old);
    return 0;
  }
  return 1;
}

/* Brings the applications up to date with the files and with this module.
 * The runtime is read before any other database is opened. */
static void sync(void) {
  u32 apps[SOURCES], tables[SOURCES], runtime_size, size;
  u16 n, t, i, j, fresh = 0;
  void *rh = DmGet1Resource(0x43565852UL /* CVXR */, 1000);
  const u8 *runtime;
  State state;
  u8 *file, *cvd[SOURCES];

  if (!rh) return;
  runtime_size = MemHandleSize(rh);
  runtime = MemHandleLock(rh);
  n = sources(SOURCE, apps);
  t = sources(TABLES, tables);
  /* tables which are new: the programs which use them are made again */
  for (j = 0; j < t; j++) {
    cvd[j] = 0;
    file = load(tables[j], &state, &size);
    if (file && size > 24 && state.version != MODULE_VERSION) {
      cvd[j] = file;
      fresh++;
    } else if (file) {
      MemPtrFree(file);
    }
  }
  for (i = 0; i < n; i++) {
    int due;
    if (!fresh && state_of(apps[i], &state) && state.version == MODULE_VERSION) continue;
    file = load(apps[i], &state, &size);
    if (!file) continue;
    due = state.version != MODULE_VERSION;
    for (j = 0; j < t && !due && fresh; j++)
      if (cvd[j] && uses_table(file, size, cvd[j])) due = 1;
    if (!due) {
      MemPtrFree(file);
      continue;
    }
    if (state.version && state.version != MODULE_VERSION && !DmFindDatabase(0, state.title)) {
      DmDeleteDatabase(0, apps[i]);       /* the user deleted the application */
    } else {
      char title[32];
      if (convert(file, size, title, runtime, runtime_size)) {
        state.version = MODULE_VERSION;
        copy_name(state.title, title, 32);
        save(apps[i], &state);
      }
    }
    MemPtrFree(file);
  }
  for (j = 0; j < t; j++) {
    if (!cvd[j]) continue;
    MemPtrFree(cvd[j]);
    file = load(tables[j], &state, &size);
    if (!file) continue;
    state.version = MODULE_VERSION;
    save(tables[j], &state);
    MemPtrFree(file);
  }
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
