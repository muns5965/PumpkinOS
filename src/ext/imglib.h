#ifndef IMGLIB_H
#define IMGLIB_H
#include <stdint.h>

// ImgLib: pictures for Palm applications. The file and the decoded pixels stay
// outside the Palm heap: an application appends the bytes as they arrive, has
// them decoded to a width and draws the part it wants. A 68K application finds
// it with SysLibFind("ImgLib") and calls these traps (the reference number
// first, as in every library call):
//
//   0xA805 Err ImgLibCreate(UInt16 ref, UInt16 *handle)
//   0xA806 Err ImgLibAppend(UInt16 ref, UInt16 handle, const void *data, UInt16 len)
//   0xA807 Err ImgLibDecode(UInt16 ref, UInt16 handle, UInt16 maxWidth, UInt16 *width, UInt16 *height)
//   0xA808 Err ImgLibDraw(UInt16 ref, UInt16 handle, Int16 x, Int16 y, UInt16 srcX, UInt16 srcY, UInt16 width, UInt16 height)
//   0xA809 Err ImgLibDestroy(UInt16 ref, UInt16 handle)
//
// maxWidth, width, height, srcX and srcY are pixels of the picture, which are
// drawn as double density pixels; x and y are window coordinates. maxWidth 0
// keeps the size of the file. A picture wider than maxWidth is made smaller.

#define imgLibErrParam    0x6001
#define imgLibErrMemory   0x6002
#define imgLibErrFormat   0x6003 // not a picture this system can read
#define imgLibErrTooBig   0x6004

void palmos_imglibtrap(uint16_t trap);
void imglib_cleanup(void *owner);
#endif
