/* CellVic databases (DBM...) on a Palm database per application. */
#ifndef CVDB_H
#define CVDB_H

#define CVDB_SCANS 4            /* NUM_SCANS of the SDK */
/* not a call of any program: a[0] is a CVD file whose table is to be made */
#define CVDB_IMPORT 0x7fff

typedef struct {
  unsigned char used, index, order, pad;
  unsigned short table;
  unsigned short n, max;        /* records of the scan */
  short cur;                    /* the record just given, -1 before the first */
  unsigned long *ids;
} CvScan;

typedef struct {
  void *db;                     /* 0 until used */
  unsigned long app_id;
  CvScan scan[CVDB_SCANS];
  struct Kept *strings;         /* handed out as pointers */
  unsigned char shut;           /* every database call fails */
  unsigned char wrote;          /* the Palm database is to be closed */
} CvDb;

/* 0 when the selector is no database call; 1 when it was carried out and
 * *result is its DBMErr; 2 for a database call that is not there yet */
int cvdb_call(CvDb *d, unsigned short sel, unsigned long *a, unsigned long *result);
void cvdb_close(CvDb *d);

#endif
