#ifndef IMGDECODE_H
#define IMGDECODE_H
#include <stddef.h>
#include <stdint.h>

#define IMG_OK      0
#define IMG_MEMORY  1
#define IMG_FORMAT  2
#define IMG_TOOBIG  3
#define IMG_PIXELS  (4 * 1000 * 1000)

// *pixels (RGB565, width * height, from malloc) only when the result is IMG_OK
int img_decode(const uint8_t *data, size_t len, int maxWidth, uint16_t **pixels, int *width, int *height);
#endif
