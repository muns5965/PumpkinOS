// The pictures of ImgLib to RGB565. Android has the decoders in its own
// library (API 30 and later: JPEG, PNG, GIF, WebP, BMP and more). Elsewhere,
// for the PC tests, only an uncompressed 24 bit BMP is read.
#include <stdlib.h>
#include <string.h>

#include "imgdecode.h"

// width and height of the result: not wider than maxWidth (0: as it is), and
// never more than IMG_PIXELS in all
static int fit(int w, int h, int maxWidth, int *outW, int *outH) {
  if (w < 1 || h < 1) return IMG_FORMAT;
  if (maxWidth && w > maxWidth) {
    h = (int)(((long long)h * maxWidth + w / 2) / w);
    w = maxWidth;
    if (h < 1) h = 1;
  }
  if (w > 4096 || h > 32000 || (long long)w * h > IMG_PIXELS) return IMG_TOOBIG;
  *outW = w;
  *outH = h;
  return IMG_OK;
}

#ifdef ANDROID
#include <dlfcn.h>
#include <android/bitmap.h>

typedef struct AImageDecoder AImageDecoder;
typedef struct AImageDecoderHeaderInfo AImageDecoderHeaderInfo;

int img_decode(const uint8_t *data, size_t len, int maxWidth, uint16_t **pixels, int *width, int *height) {
  // looked up here: the application also runs on versions without them
  static void *lib;
  if (!lib) lib = dlopen("libjnigraphics.so", RTLD_NOW);
  if (!lib) return IMG_FORMAT;
  int (*create)(const void *, size_t, AImageDecoder **) = dlsym(lib, "AImageDecoder_createFromBuffer");
  const AImageDecoderHeaderInfo *(*header)(const AImageDecoder *) = dlsym(lib, "AImageDecoder_getHeaderInfo");
  int32_t (*getW)(const AImageDecoderHeaderInfo *) = dlsym(lib, "AImageDecoderHeaderInfo_getWidth");
  int32_t (*getH)(const AImageDecoderHeaderInfo *) = dlsym(lib, "AImageDecoderHeaderInfo_getHeight");
  int (*format)(AImageDecoder *, int32_t) = dlsym(lib, "AImageDecoder_setAndroidBitmapFormat");
  int (*target)(AImageDecoder *, int32_t, int32_t) = dlsym(lib, "AImageDecoder_setTargetSize");
  int (*decode)(AImageDecoder *, void *, size_t, size_t) = dlsym(lib, "AImageDecoder_decodeImage");
  void (*destroy)(AImageDecoder *) = dlsym(lib, "AImageDecoder_delete");
  if (!create || !header || !getW || !getH || !format || !target || !decode || !destroy) return IMG_FORMAT;

  AImageDecoder *decoder = NULL;
  if (create(data, len, &decoder) != 0 || !decoder) return IMG_FORMAT;
  const AImageDecoderHeaderInfo *info = header(decoder);
  int w = getW(info), h = getH(info), outW, outH;
  int result = fit(w, h, maxWidth, &outW, &outH);
  uint32_t *rgba = NULL;
  if (result == IMG_OK) {
    // RGBA, not RGB565: a picture with transparent parts goes on white
    format(decoder, ANDROID_BITMAP_FORMAT_RGBA_8888);
    if (outW != w && target(decoder, outW, outH) != 0) result = IMG_FORMAT;
  }
  if (result == IMG_OK) {
    rgba = malloc((size_t)outW * outH * 4);
    *pixels = malloc((size_t)outW * outH * 2);
    if (!rgba || !*pixels) result = IMG_MEMORY;
    else if (decode(decoder, rgba, (size_t)outW * 4, (size_t)outW * outH * 4) != 0) result = IMG_FORMAT;
  }
  if (result == IMG_OK) {
    for (size_t i = 0; i < (size_t)outW * outH; i++) {
      // premultiplied: white shows through by what alpha leaves
      uint32_t p = rgba[i], a = p >> 24;
      uint32_t r = (p & 0xFF) + 255 - a, g = ((p >> 8) & 0xFF) + 255 - a, b = ((p >> 16) & 0xFF) + 255 - a;
      if (r > 255) r = 255;
      if (g > 255) g = 255;
      if (b > 255) b = 255;
      (*pixels)[i] = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
    }
    *width = outW;
    *height = outH;
  } else {
    free(*pixels);
    *pixels = NULL;
  }
  free(rgba);
  destroy(decoder);
  return result;
}

#else

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int img_decode(const uint8_t *data, size_t len, int maxWidth, uint16_t **pixels, int *width, int *height) {
  if (len < 54 || data[0] != 'B' || data[1] != 'M' || data[28] != 24 || data[29] || le32(data + 30)) return IMG_FORMAT;
  uint32_t offset = le32(data + 10);
  int w = (int32_t)le32(data + 18), h = (int32_t)le32(data + 22), up = h > 0, outW, outH;
  if (h < 0) h = -h;
  if (w < 1 || h < 1 || w > 4096 || h > 32000) return IMG_FORMAT;
  size_t row = ((size_t)w * 3 + 3) & ~(size_t)3;
  if (offset > len || row * h > len - offset) return IMG_FORMAT;
  int result = fit(w, h, maxWidth, &outW, &outH);
  if (result != IMG_OK) return result;
  if (!(*pixels = malloc((size_t)outW * outH * 2))) return IMG_MEMORY;
  for (int y = 0; y < outH; y++) {
    int sy = (int)((long long)y * h / outH);
    const uint8_t *line = data + offset + row * (up ? h - 1 - sy : sy);
    for (int x = 0; x < outW; x++) {
      const uint8_t *p = line + (int)((long long)x * w / outW) * 3;
      (*pixels)[y * outW + x] = (p[2] >> 3) << 11 | (p[1] >> 2) << 5 | p[0] >> 3;
    }
  }
  *width = outW;
  *height = outH;
  return IMG_OK;
}

#endif
