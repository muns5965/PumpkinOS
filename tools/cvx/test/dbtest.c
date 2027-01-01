/* A CellVic program made for testing the database calls: build.sh turns it
 * into a .cvx. It checks the calls and says what failed through the memo the
 * compatibility layer writes for calls it does not have: trap 7, number
 * 100 + check. Trap 7 number 90 says the first run passed through, 91 the
 * second. No globals: everything is on the stack. */
typedef unsigned char u8;
typedef unsigned long u32;

typedef struct { u8 id, pad; char name[21]; u8 pad2[-1 + 1 + 0]; } Unused;
typedef struct __attribute__((packed)) { u8 id; char name[21]; u32 type; } FieldInfo;        /* 26 */
typedef struct __attribute__((packed)) { u8 id, pad; u32 type, len, value; } FieldData;      /* 14 */
typedef struct __attribute__((packed)) { u8 id, pad; u32 type, len; } FieldDataInfo;         /* 10 */

#define STUB(name, trap, n) \
  long name(); \
  __asm__("    .text\n    .even\n" #name ":\n    .word 0x7000+" #n "\n    .word 0x4e40+" #trap "\n    rts\n    nop\n");

void stubs_begin(void);

#define DB(name, n) STUB(name, 6, n)
int AppMain(u32 code, u32 param);

/* the program starts at offset 0 */
__asm__("    .section .text.start,\"ax\"\n    .globl start\nstart:\n    bra.w AppMain\n    .text\n");

DB(DBMDeleteFieldContent, 17)
DB(DBMDeleteRecord, 18)
DB(DBMGetFieldLength, 19)
DB(DBMGetRecordField, 20)
DB(DBMInsertRecord, 21)
DB(DBMSetFieldContent, 22)
DB(DBMCreateCategory, 23)
DB(DBMGetCategoryId, 25)
DB(DBMSetCategoryName, 28)
DB(DBMGetCategoryOfRecord, 26)
DB(DBMSetCategoryOfRecord, 29)
DB(DBMCloseScan, 30)
DB(DBMGetNextRecordId, 31)
STUB(DBMGetNextRecordIdWithJump, 6, 88)
DB(DBMGetNumResultsOfScan, 32)
DB(DBMOpenSearchScanTable, 37)
DB(DBMOpenSeqScanCategory, 38)
DB(DBMOpenSeqScanTable, 39)
DB(DBMCreateTable, 6)
DB(DBMDropTable, 8)
DB(DBMGetNumRecordsTable, 11)
DB(DBMGetTableId, 13)
DB(DBMAddFieldToTableSchema, 5)
STUB(DBMDropCategory, 6, 24)
STUB(EventGet, 6, 1)

#define F(n, v) STUB(F##n, 7, v)
F(1, 101) F(2, 102) F(3, 103) F(4, 104) F(5, 105) F(6, 106) F(7, 107) F(8, 108)
F(9, 109) F(10, 110) F(11, 111) F(12, 112) F(13, 113) F(14, 114) F(15, 115)
F(16, 116) F(17, 117) F(18, 118) F(19, 119) F(20, 120) F(21, 121) F(22, 122)
F(23, 123) F(24, 124) F(25, 125) F(26, 126)
STUB(Passed1, 7, 90)
STUB(Passed2, 7, 91)
#define CHECK(n, cond) do { if (!(cond)) F##n(); } while (0)

static int equal(const char *a, const char *b) {
  while (*a && *a == *b) a++, b++;
  return *a == *b;
}

static void set(FieldData *f, u8 id, u32 type, u32 len, u32 value) {
  f->id = id;
  f->pad = 0;
  f->type = type;
  f->len = len;
  f->value = value;
}

static void name_field(FieldInfo *f, u8 id, const char *name, u32 type) {
  int i;
  for (i = 0; i < 21; i++) f->name[i] = 0;
  for (i = 0; name[i]; i++) f->name[i] = name[i];
  f->id = id;
  f->type = type;
}

/* the record's title and price, as the second run must find them too */
static void expect(u32 scan, u32 rec, const char *title, long price) {
  char text[40];
  u32 type = 9, value = 0, len = 0;
  CHECK(1, DBMGetRecordField(scan, rec, 1L, 40L, &type, text) == 0 && type == 2 && equal(text, title));
  CHECK(2, DBMGetRecordField(scan, rec, 2L, 4L, &type, &value) == 0 && type == 1 && (long)value == price);
  CHECK(3, DBMGetFieldLength(scan, rec, 1L, &len) == 0 && len > 0);
}

static void first_run(void) {
  FieldInfo info[2];
  FieldData data[2];
  u32 table = 0, scan = 0, other[4], n = 0, id[3], got = 0, count = 0;
  u8 cat = 0;
  int i;
  name_field(&info[0], 1, "title", 2);
  name_field(&info[1], 2, "price", 1);
  CHECK(4, DBMCreateTable("test table", 2L, info, 2L, (unsigned short *)&table) == 0);
  CHECK(5, DBMCreateTable("test table", 2L, info, 2L, (unsigned short *)&table) == -1020);
  table >>= 16; /* a 16 bit TableId was written */
  CHECK(6, DBMCreateCategory(table, 1L, "분류 하나") == 0);
  CHECK(6, DBMSetCategoryName(table, 1L, "새 이름") == 0);
  CHECK(6, DBMGetCategoryId(table, "새 이름", &cat) == 0 && cat == 1);
  CHECK(6, DBMSetCategoryName(table, 1L, "분류 하나") == 0);
  cat = 0;
  CHECK(7, DBMOpenSeqScanTable(table, 0L, 0L, 0L, &scan) == 0);
  /* three new records */
  for (i = 0; i < 3; i++) {
    const char *title = i == 0 ? "어린 왕자" : i == 1 ? "데미안" : "a";
    u32 len = 0;
    while (title[len]) len++;
    set(&data[0], 1, 2, len, (u32)title);
    set(&data[1], 2, 1, 4, i == 0 ? 7000 : i == 1 ? 100000 : 3);
    CHECK(8, DBMInsertRecord(scan, &id[i]) == 0);
    CHECK(9, DBMSetFieldContent(scan, id[i], &data[0]) == 0);
    CHECK(9, DBMSetFieldContent(scan, id[i], &data[1]) == 0);
  }
  /* change one, delete another: the third stays as it is */
  set(&data[0], 1, 2, 16, (u32)"데미안 (개정판)");
  CHECK(10, DBMSetFieldContent(scan, id[1], &data[0]) == 0);
  CHECK(11, DBMSetCategoryOfRecord(scan, id[1], 1L) == 0);
  CHECK(12, DBMDeleteRecord(scan, id[2], 1L) == 0);
  CHECK(13, DBMGetNumRecordsTable(table, &count) == 0 && count == 2);
  expect(scan, id[0], "어린 왕자", 7000);
  expect(scan, id[1], "데미안 (개정판)", 100000);
  /* failures are said to be failures */
  set(&data[0], 1, 2, 20000, (u32)"x");
  CHECK(14, DBMSetFieldContent(scan, id[0], &data[0]) != 0);
  CHECK(15, DBMGetRecordField(scan, id[2], 1L, 4L, &n, other) == -1001);
  CHECK(16, DBMAddFieldToTableSchema(table, info) != 0);
  CHECK(17, DBMGetRecordField(99L, id[0], 1L, 4L, &n, other) == -1004);
  expect(scan, id[0], "어린 왕자", 7000);
  CHECK(18, DBMCloseScan(scan) == 0);
  for (i = 0; i < 4; i++) CHECK(19, DBMOpenSeqScanTable(table, 0L, 0L, 0L, &other[i]) == 0);
  CHECK(19, DBMOpenSeqScanTable(table, 0L, 0L, 0L, &got) == -1031);
  for (i = 0; i < 4; i++) DBMCloseScan(other[i]);
  Passed1();
}

static void second_run(u32 table) {
  u32 scan = 0, rec = 0, n = 0, count = 0;
  u8 cat = 0;
  CHECK(13, DBMGetNumRecordsTable(table, &count) == 0 && count == 2);
  CHECK(20, DBMGetCategoryId(table, "분류 하나", &cat) == 0 && cat == 1);
  /* in the order of the price */
  CHECK(7, DBMOpenSeqScanTable(table, 1L, 0L, 0L, &scan) == 0);
  CHECK(21, DBMGetNextRecordId(scan, &rec, &n, 0L) == 0 && n == 2);
  expect(scan, rec, "어린 왕자", 7000);
  CHECK(21, DBMGetNextRecordId(scan, &rec, &n, 0L) == 0);
  expect(scan, rec, "데미안 (개정판)", 100000);
  cat = 0;
  CHECK(22, DBMGetCategoryOfRecord(scan, rec, &cat) == 0 && cat == 1);
  CHECK(21, DBMGetNextRecordId(scan, &rec, &n, 0L) == -1053);
  /* a jump of one from the start is the first record; clearing a field
   * that is not there succeeds */
  {
    u32 jump = 0;
    FieldDataInfo list[4];
    CHECK(26, DBMOpenSeqScanTable(table, 1L, 0L, 0L, &jump) == 0);
    CHECK(26, DBMGetNextRecordIdWithJump(jump, 1L, &rec, &n, list) == 0 && n == 2 &&
                  list[0].id == 1 && list[1].id == 2);
    expect(jump, rec, "어린 왕자", 7000);
    CHECK(26, DBMDeleteFieldContent(jump, rec, 9L) == 0);
    DBMCloseScan(jump);
  }
  /* without its category a record stays, and so does the other one */
  CHECK(23, DBMDropCategory(table, 1L) == 0);
  CHECK(23, DBMGetNumRecordsTable(table, &count) == 0 && count == 2);
  cat = 9;
  CHECK(23, DBMGetCategoryOfRecord(scan, rec, &cat) == -1053 || cat != 1);
  DBMCloseScan(scan);
  CHECK(24, DBMOpenSeqScanTable(table, 1L, 0L, 0L, &scan) == 0);
  while (DBMGetNextRecordId(scan, &rec, &n, 0L) == 0) {
    cat = 9;
    CHECK(24, DBMGetCategoryOfRecord(scan, rec, &cat) == 0 && cat == 0);
  }
  DBMCloseScan(scan);
  CHECK(25, DBMDropTable(table) == 0);
  CHECK(25, DBMGetNumRecordsTable(table, &count) != 0);
  Passed2();
}

int AppMain(u32 code, u32 param) {
  u32 table = 0;
  char event[32];
  (void)param;
  if (code) return 0;
  if (DBMGetTableId("test table", (unsigned short *)&table) == 0)
    second_run(table >> 16);
  else
    first_run();
  for (;;) EventGet(event); /* it is closed from outside, with the database open */
}
