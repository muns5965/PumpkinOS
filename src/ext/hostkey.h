// Part of the additions to PumpkinOS that are kept apart from the original
// sources, so that changes of the original merge with little work.
#ifndef EXT_HOSTKEY_H
#define EXT_HOSTKEY_H

// The last characters from the host keyboard, newest in the lowest bit: 1 if
// the application has no such character and did not get it. The keyboard
// sends a backspace for each of them that it takes back.
typedef struct {
  UInt32 typedMissing;
  int typedCount;
  Boolean typedNotice;
} host_typing_t;

void hostTypedReset(host_typing_t *t);
// Returns false if the application must not get the key.
Boolean hostTypedKey(host_typing_t *t, int key);
uint8_t hostUnicodeToLatin(uint32_t cp);

#endif
