// 68K calls of ImgLib, see imglib.h. A handle is the number of a slot, which
// belongs to the application that made it.
#include <PalmOS.h>
#include <VFSMgr.h>
#include <INetMgr.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "sys.h"
#ifdef ARMEMU
#include "armemu.h"
#include "armp.h"
#endif
#include "pumpkin.h"
#include "logtrap.h"
#include "m68k/m68k.h"
#include "m68k/m68kcpu.h"
#include "emupalmos.h"
#include "imglib.h"
#include "imgdecode.h"
#include "debug.h"

#define SLOTS      16
#define FILE_LIMIT (8 * 1024 * 1024)
#define STRIP      64 // rows of one bitmap of a draw

typedef struct {
  void *owner;
  uint8_t *file;
  size_t len, cap;
  uint16_t *pixels;
  int width, height;
} image_t;

static image_t slots[SLOTS];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void release(image_t *image) {
  free(image->file);
  free(image->pixels);
  memset(image, 0, sizeof(image_t));
}

// only the owner uses a slot after it was found, so the lock ends here
static image_t *find(uint16_t handle) {
  void *owner = m68k_get_emu_state();
  return handle >= 1 && handle <= SLOTS && slots[handle - 1].owner == owner ? &slots[handle - 1] : NULL;
}

// the application ended without destroying what it created
void imglib_cleanup(void *owner) {
  pthread_mutex_lock(&lock);
  for (int i = 0; i < SLOTS; i++) {
    if (slots[i].owner == owner) release(&slots[i]);
  }
  pthread_mutex_unlock(&lock);
}

static Err append(image_t *image, const uint8_t *data, uint16_t len) {
  if (!image || !data || image->pixels) return imgLibErrParam;
  if (image->len + len > FILE_LIMIT) return imgLibErrTooBig;
  if (image->len + len > image->cap) {
    size_t cap = image->cap ? image->cap * 2 : 65536;
    while (cap < image->len + len) cap *= 2;
    uint8_t *file = realloc(image->file, cap);
    if (!file) return imgLibErrMemory;
    image->file = file;
    image->cap = cap;
  }
  memcpy(image->file + image->len, data, len);
  image->len += len;
  return errNone;
}

static Err decode(image_t *image, int maxWidth) {
  if (!image || !image->len || image->pixels) return imgLibErrParam;
  int result = img_decode(image->file, image->len, maxWidth, &image->pixels, &image->width, &image->height);
  debug(DEBUG_INFO, "ImgLib", "decode %u bytes: %d, %dx%d", (unsigned)image->len, result, image->width, image->height);
  free(image->file);
  image->file = NULL;
  image->len = image->cap = 0;
  switch (result) {
    case IMG_OK: return errNone;
    case IMG_MEMORY: return imgLibErrMemory;
    case IMG_TOOBIG: return imgLibErrTooBig;
  }
  return imgLibErrFormat;
}

// the asked part, in strips: a whole screen would be a big chunk of the heap
static Err draw(image_t *image, Coord x, Coord y, int srcX, int srcY, int width, int height) {
  if (!image || !image->pixels) return imgLibErrParam;
  if (srcX >= image->width || srcY >= image->height) return errNone;
  if (width > image->width - srcX) width = image->width - srcX;
  if (height > image->height - srcY) height = image->height - srcY;
  if (width > 640) width = 640;
  if (height > 1280) height = 1280;
  if (width < 1 || height < 1) return errNone;

  UInt16 coord = WinSetCoordinateSystem(kCoordinatesDouble);
  Coord dx = x * 2, dy = y * 2; // x and y were given in standard coordinates
  Err result = errNone;
  for (int top = 0; top < height; top += STRIP) {
    int rows = height - top < STRIP ? height - top : STRIP;
    Err err = errNone;
    BitmapType *bitmap = BmpCreate3(width, rows, 0, kDensityDouble, 16, false, 0, NULL, &err);
    if (!bitmap) { result = imgLibErrMemory; break; }
    uint8_t *bits = BmpGetBits(bitmap);
    Boolean le = BmpLittleEndian(bitmap);
    UInt16 rowBytes;
    BmpGetDimensions(bitmap, NULL, NULL, &rowBytes);
    for (int row = 0; row < rows; row++) {
      const uint16_t *from = image->pixels + (size_t)(srcY + top + row) * image->width + srcX;
      uint8_t *to = bits + (size_t)row * rowBytes;
      for (int i = 0; i < width; i++) {
        to[i * 2 + (le ? 0 : 1)] = from[i] & 0xFF;
        to[i * 2 + (le ? 1 : 0)] = from[i] >> 8;
      }
    }
    WinDrawBitmap(bitmap, dx, dy + top);
    BmpDelete(bitmap);
  }
  WinSetCoordinateSystem(coord);
  return result;
}

#define D0(v) m68k_set_reg(M68K_REG_D0, (v))
#define HOST(a) ((a) ? emupalmos_trap_in((a), trap, 0) : NULL)

void palmos_imglibtrap(uint16_t trap) {
  uint32_t sp = m68k_get_reg(NULL, M68K_REG_SP);
  uint16_t idx = 0;
  uint16_t refNum = ARG16;
  char buf[64];
  (void)refNum;

  switch (trap) {
    case sysLibTrapOpen:
    case sysLibTrapClose:
      D0(errNone);
      break;
    case sysLibTrapCustom: {
      uint32_t handleP = ARG32;
      uint16_t handle = 0;
      pthread_mutex_lock(&lock);
      for (int i = 0; i < SLOTS && handleP; i++) {
        if (!slots[i].owner) {
          slots[i].owner = m68k_get_emu_state();
          handle = i + 1;
          break;
        }
      }
      pthread_mutex_unlock(&lock);
      if (handleP) m68k_write_memory_16(handleP, handle);
      D0(handle ? errNone : handleP ? imgLibErrMemory : imgLibErrParam);
    } break;
    case sysLibTrapCustom + 1: {
      uint16_t handle = ARG16; uint32_t dataP = ARG32; uint16_t len = ARG16;
      D0(append(find(handle), HOST(dataP), len));
    } break;
    case sysLibTrapCustom + 2: {
      uint16_t handle = ARG16; uint16_t maxWidth = ARG16; uint32_t wP = ARG32; uint32_t hP = ARG32;
      image_t *image = find(handle);
      Err err = decode(image, maxWidth);
      if (wP) m68k_write_memory_16(wP, err ? 0 : image->width);
      if (hP) m68k_write_memory_16(hP, err ? 0 : image->height);
      D0(err);
    } break;
    case sysLibTrapCustom + 3: {
      uint16_t handle = ARG16; int16_t x = ARG16; int16_t y = ARG16;
      uint16_t srcX = ARG16; uint16_t srcY = ARG16; uint16_t w = ARG16; uint16_t h = ARG16;
      D0(draw(find(handle), x, y, srcX, srcY, w, h));
    } break;
    case sysLibTrapCustom + 4: {
      uint16_t handle = ARG16;
      pthread_mutex_lock(&lock);
      image_t *image = find(handle);
      if (image) release(image);
      pthread_mutex_unlock(&lock);
      D0(image ? errNone : imgLibErrParam);
    } break;
    default:
      sys_snprintf(buf, sizeof(buf)-1, "ImgLib trap 0x%04X not mapped", trap);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      break;
  }
}
