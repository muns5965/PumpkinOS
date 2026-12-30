// 68K calls of SslLib. The pointers an application holds are small chunks of its
// own memory, looked up here, so a wrong value cannot reach host memory.
#include <PalmOS.h>
#include <VFSMgr.h>
#include <INetMgr.h>
#include <SslLib.h>
#include <pthread.h>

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
#include "ssllibtrap.h"
#include "debug.h"

#define SLOTS 32

static struct { void *owner; uint32_t handle; void *object; int isContext; } slots[SLOTS];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t add(void *object, int isContext) {
  uint32_t handle = 0;
  void *chunk = MemPtrNew(4);
  if (chunk) {
    pthread_mutex_lock(&lock);
    for (int i = 0; i < SLOTS; i++) {
      if (!slots[i].object) {
        handle = emupalmos_trap_out(chunk);
        slots[i].owner = m68k_get_emu_state();
        slots[i].handle = handle;
        slots[i].object = object;
        slots[i].isContext = isContext;
        break;
      }
    }
    pthread_mutex_unlock(&lock);
    if (!handle) MemPtrFree(chunk);
  }
  return handle;
}

static void *find(uint32_t handle, int isContext, int remove) {
  void *object = NULL, *owner = m68k_get_emu_state();
  pthread_mutex_lock(&lock);
  for (int i = 0; i < SLOTS; i++) {
    if (slots[i].object && slots[i].owner == owner && slots[i].handle == handle && slots[i].isContext == isContext) {
      object = slots[i].object;
      if (remove) slots[i].object = NULL;
      break;
    }
  }
  pthread_mutex_unlock(&lock);
  return object;
}

// the application ended without destroying what it created
void ssllibtrap_cleanup(void *owner) {
  pthread_mutex_lock(&lock);
  for (int i = 0; i < SLOTS; i++) {
    if (slots[i].object && slots[i].owner == owner) {
      if (slots[i].isContext) SslContextDestroy(SslLibRefNum, slots[i].object);
      else SslLibDestroy(SslLibRefNum, slots[i].object);
      slots[i].object = NULL;
    }
  }
  pthread_mutex_unlock(&lock);
}

#define D0(v) m68k_set_reg(M68K_REG_D0, (v))
#define HOST(a) ((a) ? emupalmos_trap_in((a), trap, 0) : NULL)

void palmos_ssllibtrap(uint16_t trap) {
  uint32_t sp = m68k_get_reg(NULL, M68K_REG_SP);
  uint16_t idx = 0;
  uint16_t refNum = ARG16;
  Err err = errNone;
  char buf[64];

  switch (trap) {
    case sysLibTrapName:  D0(SslLibName(refNum)); break;
    case sysLibTrapOpen:  D0(SslLibOpen(refNum)); break;
    case sysLibTrapClose: D0(SslLibClose(refNum)); break;
    case sysLibTrapSleep: D0(SslLibSleep(refNum)); break;
    case sysLibTrapWake:  D0(SslLibWake(refNum)); break;
    case kSslLibCreate: {
      uint32_t libP = ARG32;
      SslLib *lib = NULL;
      uint32_t handle = 0;
      err = libP ? SslLibCreate(refNum, &lib) : sslErrNullArg;
      if (err == errNone && !(handle = add(lib, 0))) { SslLibDestroy(refNum, lib); err = sslErrOutOfMemory; }
      if (libP) m68k_write_memory_32(libP, handle);
      D0(err);
    } break;
    case kSslLibDestroy: {
      uint32_t h = ARG32;
      SslLib *lib = find(h, 0, 1);
      if (lib) { SslLibDestroy(refNum, lib); MemPtrFree(HOST(h)); }
      D0(lib ? errNone : sslErrBadArgument);
    } break;
    case kSslLibSetLong: {
      uint32_t h = ARG32; uint32_t attr = ARG32; uint32_t v = ARG32;
      D0(SslLibSetLong(refNum, find(h, 0, 0), attr, v));
    } break;
    case kSslLibGetLong: {
      uint32_t h = ARG32; uint32_t attr = ARG32;
      D0(SslLibGetLong(refNum, find(h, 0, 0), attr));
    } break;
    case kSslLibSetPtr:
    case kSslLibGetPtr:
    case kSslContextGetPtr:
    case kSslPeek:
      D0(sslErrNotImplemented);
      break;
    case kSslContextCreate: {
      uint32_t h = ARG32; uint32_t ctxP = ARG32;
      SslContext *ctx = NULL;
      uint32_t handle = 0;
      err = ctxP ? SslContextCreate(refNum, find(h, 0, 0), &ctx) : sslErrNullArg;
      if (err == errNone && !(handle = add(ctx, 1))) { SslContextDestroy(refNum, ctx); err = sslErrOutOfMemory; }
      if (ctxP) m68k_write_memory_32(ctxP, handle);
      D0(err);
    } break;
    case kSslContextDestroy: {
      uint32_t h = ARG32;
      SslContext *ctx = find(h, 1, 1);
      if (ctx) { SslContextDestroy(refNum, ctx); MemPtrFree(HOST(h)); }
      D0(ctx ? errNone : sslErrBadArgument);
    } break;
    case kSslContextSetLong: {
      uint32_t h = ARG32; uint32_t attr = ARG32; uint32_t v = ARG32;
      D0(SslContextSetLong(refNum, find(h, 1, 0), attr, v));
    } break;
    case kSslContextGetLong: {
      uint32_t h = ARG32; uint32_t attr = ARG32;
      D0(SslContextGetLong(refNum, find(h, 1, 0), attr));
    } break;
    case kSslContextSetPtr: {
      uint32_t h = ARG32; uint32_t attr = ARG32; uint32_t v = ARG32;
      D0(SslContextSetPtr(refNum, find(h, 1, 0), attr, HOST(v)));
    } break;
    case kSslOpen: {
      uint32_t h = ARG32; uint16_t mode = ARG16; uint32_t timeout = ARG32;
      D0(SslOpen(refNum, find(h, 1, 0), mode, timeout));
    } break;
    case kSslClose: {
      uint32_t h = ARG32; uint16_t mode = ARG16; uint32_t timeout = ARG32;
      D0(SslClose(refNum, find(h, 1, 0), mode, timeout));
    } break;
    case kSslRead:
    case kSslWrite: {
      uint32_t h = ARG32; uint32_t bufP = ARG32; uint32_t len = ARG32; uint32_t errP = ARG32;
      SslContext *ctx = find(h, 1, 0);
      Int32 r = trap == kSslRead ? SslRead(refNum, ctx, HOST(bufP), len, &err)
                                 : SslWrite(refNum, ctx, HOST(bufP), len, &err);
      if (errP) m68k_write_memory_16(errP, err);
      D0(r);
    } break;
    case kSslSend:
    case kSslReceive: {
      uint32_t h = ARG32; uint32_t bufP = ARG32; uint16_t len = ARG16; uint16_t flags = ARG16;
      idx += 4; // address
      idx += 2; // its length
      uint32_t timeout = ARG32; uint32_t errP = ARG32;
      SslContext *ctx = find(h, 1, 0);
      Int16 r = trap == kSslSend ? SslSend(refNum, ctx, HOST(bufP), len, flags, NULL, 0, timeout, &err)
                                 : SslReceive(refNum, ctx, HOST(bufP), len, flags, NULL, 0, timeout, &err);
      if (errP) m68k_write_memory_16(errP, err);
      D0(r);
    } break;
    case kSslConsume:
      break;
    case kSslFlush: {
      uint32_t h = ARG32; uint32_t outP = ARG32;
      (void)h;
      if (outP) m68k_write_memory_32(outP, 0);
      D0(errNone);
    } break;
    default:
      sys_snprintf(buf, sizeof(buf)-1, "SslLib trap 0x%04X not mapped", trap);
      emupalmos_panic(buf, EMUPALMOS_INVALID_TRAP);
      break;
  }
}
