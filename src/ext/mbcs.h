// Part of the additions to PumpkinOS that are kept apart from the original
// sources, so that changes of the original merge with little work.
#ifndef EXT_MBCS_H
#define EXT_MBCS_H

UInt16 mbTxtDecode(const Char *text, UInt32 offset, WChar *ch);
UInt32 mbTxtCharStart(const Char *text, UInt32 offset);
Boolean mbTxtIsDouble(WChar ch);

#endif
