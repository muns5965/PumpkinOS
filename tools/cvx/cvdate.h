/* A CellVic date in a U32. Programs subtract one from another to count days,
 * so it is a day number: 1900-01-01 is 1, 0 is no date. Runtime versions up to
 * 20 packed year, month and day in bytes, and such values are still read. */
#ifndef CVDATE_H
#define CVDATE_H

__attribute__((always_inline)) static inline unsigned short cv_month_days(unsigned short y, unsigned short m) {
  if (m < 1 || m > 12) return 0;
  if (m == 2) return !(y & 3) && (y % 100 || !(y % 400)) ? 29 : 28;
  return (unsigned short)(30 + ((m + (m >> 3)) & 1));
}

__attribute__((section(".tail.code.encode"), unused))
static unsigned long cv_day_number(unsigned short y, unsigned short m, unsigned short d) {
  unsigned long n = 0;
  unsigned short k;
  if (y < 1900 || y > 2099 || m < 1 || m > 12) return 0;
  for (k = 1900; k < y; k++) n += !(k & 3) && k != 1900 ? 366 : 365;
  for (k = 1; k < m; k++) n += cv_month_days(y, k);
  return n + d;
}

/* the byte-packed form of the older runtime, turned into a day number */
__attribute__((section(".tail.code.normal"), unused))
static unsigned long cv_date_value(unsigned long v) {
  unsigned short y = (unsigned short)(v >> 16), m = (unsigned short)(v >> 8) & 255;
  unsigned short d = (unsigned short)v & 255;
  if (y < 1900 || y > 2099 || d < 1 || d > cv_month_days(y, m)) return v;
  return cv_day_number(y, m, d);
}

__attribute__((section(".tail.code.decode"), unused))
static void cv_date_parts(unsigned long v, unsigned short *y, unsigned short *m,
                          unsigned short *d) {
  unsigned short year = 1900, month = 1, len;
  v = cv_date_value(v);
  *y = *m = *d = 0;
  if (!v || v > 73049) return;  /* 2099-12-31 */
  while (v > (len = !(year & 3) && year != 1900 ? 366 : 365)) { v -= len; year++; }
  while (v > (len = cv_month_days(year, month))) { v -= len; month++; }
  *y = year;
  *m = month;
  *d = (unsigned short)v;
}
#endif
