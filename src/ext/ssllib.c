// Palm OS SslLib on top of ptls. Replaces the stubs of libpumpkin/SslLib.c.
#include <PalmOS.h>
#include <SslLib.h>

#include "sys.h"
#include "ptls.h"
#include "ssllib_ext.h"
#include "debug.h"

struct SslLib_st {
  Int32 appInt32;
};

struct SslContext_st {
  ptls_t *tls;
  Int32 socket, timeout, mode, error, appInt32;
  int open;
};

// timeouts in system ticks, evtWaitForever (-1) = no limit
static int32_t to_ms(Int32 ticks) {
  if (ticks < 0) return -1;
  int64_t ms = (int64_t)ticks * 1000 / SysTicksPerSecond();
  return ms > 0x7fffffff ? 0x7fffffff : (int32_t)ms;
}

static Err to_err(int e) {
  switch (e) {
    case PTLS_OK:         return errNone;
    case PTLS_ENOTBUILT:  return sslErrNotImplemented;
    case PTLS_EARG:       return sslErrBadArgument;
    case PTLS_ENOMEM:     return sslErrOutOfMemory;
    case PTLS_ENOCA:      return sslErrVerifyNoTrustedRoot;
    case PTLS_ENONAME:    return sslErrCert;
    case PTLS_ENAME:      return sslErrVerifyConstraintViolation;
    case PTLS_EUNTRUSTED: return sslErrVerifyNoTrustedRoot;
    case PTLS_EEXPIRED:   return sslErrVerifyNotAfter;
    case PTLS_ENOTYET:    return sslErrVerifyNotBefore;
    case PTLS_ECERT:      return sslErrCert;
    case PTLS_ETIMEOUT:   return netErrTimeout;
    case PTLS_EEOF:       return sslErrEof;
    case PTLS_EIO:        return sslErrIo;
    default:              return sslErrHandshakeProtocol;
  }
}

static Err set_error(SslContext *ctx, int e) {
  ctx->error = to_err(e);
  if (e != PTLS_OK) debug(DEBUG_ERROR, "SSL", "error %d (0x%04X)", e, ctx->error);
  return ctx->error;
}

Err SslLibName(UInt16 refnum) { return errNone; }
Err SslLibOpen(UInt16 refnum) { return errNone; }
Err SslLibClose(UInt16 refnum) { return errNone; }
Err SslLibSleep(UInt16 refnum) { return errNone; }
Err SslLibWake(UInt16 refnum) { return errNone; }

Err SslLibCreate(UInt16 refnum, SslLib **lib) {
  if (!lib) return sslErrNullArg;
  *lib = sys_calloc(1, sizeof(SslLib));
  return *lib ? errNone : sslErrOutOfMemory;
}

Err SslLibDestroy(UInt16 refnum, SslLib *lib) {
  if (lib) sys_free(lib);
  return errNone;
}

// certificate and server name checks cannot be turned off, so there is nothing to set
Err SslLibSetLong(UInt16 refnum, SslLib *lib, SslAttribute attr, Int32 value) {
  if (!lib) return sslErrNullArg;
  if (attr == sslAttrLibAppInt32) { lib->appInt32 = value; return errNone; }
  return sslErrNotImplemented;
}

Err SslLibSetPtr(UInt16 refnum, SslLib *lib, SslAttribute attr, void *value) { return sslErrNotImplemented; }

Int32 SslLibGetLong(UInt16 refnum, SslLib *lib, SslAttribute attr) {
  return (lib && attr == sslAttrLibAppInt32) ? lib->appInt32 : 0;
}

Err SslLibGetPtr(UInt16 refnum, SslLib *lib, SslAttribute attr, void **value) { return sslErrNotImplemented; }

Err SslContextCreate(UInt16 refnum, SslLib *lib, SslContext **ctx) {
  SslContext *c;

  if (!lib || !ctx) return sslErrNullArg;
  *ctx = NULL;
  if ((c = sys_calloc(1, sizeof(SslContext))) == NULL) return sslErrOutOfMemory;
  c->socket = -1;
  c->timeout = 10 * SysTicksPerSecond();
  c->mode = sslModeSsl;
  if ((c->tls = ptls_new()) == NULL) {
    sys_free(c);
    return sslErrNotImplemented;
  }
  *ctx = c;
  return errNone;
}

Err SslContextDestroy(UInt16 refnum, SslContext *ctx) {
  if (!ctx) return sslErrNullArg;
  ptls_free(ctx->tls);
  sys_free(ctx);
  return errNone;
}

Err SslContextSetLong(UInt16 refnum, SslContext *ctx, SslAttribute attr, Int32 v) {
  if (!ctx) return sslErrNullArg;
  switch (attr) {
    case sslAttrIoSocket:
      if (ptls_set_fd(ctx->tls, v) != PTLS_OK) return sslErrBadArgument;
      ctx->socket = v;
      return errNone;
    case sslAttrIoTimeout: ctx->timeout = v; return errNone;
    case sslAttrAppInt32:  ctx->appInt32 = v; return errNone;
    case sslAttrMode:
      // clear text mode is not offered, data would leave unencrypted
      if (!(v & sslModeSsl)) return sslErrNotImplemented;
      ctx->mode = v;
      return errNone;
  }
  return sslErrNotImplemented;
}

Err SslContextSetPtr(UInt16 refnum, SslContext *ctx, SslAttribute attr, void *v) {
  if (!ctx) return sslErrNullArg;
  if (attr == sslAttrPumpkinHostName) {
    return ptls_set_host(ctx->tls, v) == PTLS_OK ? errNone : sslErrBadArgument;
  }
  return sslErrNotImplemented;
}

Int32 SslContextGetLong(UInt16 refnum, SslContext *ctx, SslAttribute attr) {
  if (!ctx) return 0;
  switch (attr) {
    case sslAttrIoSocket:  return ctx->socket;
    case sslAttrIoTimeout: return ctx->timeout;
    case sslAttrAppInt32:  return ctx->appInt32;
    case sslAttrMode:      return ctx->mode;
    case sslAttrError:     return ctx->error;
  }
  return 0;
}

Err SslContextGetPtr(UInt16 refnum, SslContext *ctx, SslAttribute attr, void **v) { return sslErrNotImplemented; }

Err SslOpen(UInt16 refnum, SslContext *ctx, UInt16 mode, UInt32 timeout) {
  if (!ctx) return sslErrNullArg;
  if (mode & sslOpenModeClear) return sslErrNotImplemented;
  Int32 t = (mode & sslOpenUseDefaultTimeout) ? ctx->timeout : (Int32)timeout;
  Err err = set_error(ctx, ptls_handshake(ctx->tls, to_ms(t)));
  if (err == errNone) ctx->open = 1;
  return err;
}

Err SslClose(UInt16 refnum, SslContext *ctx, UInt16 mode, UInt32 timeout) {
  if (!ctx) return sslErrNullArg;
  Int32 t = (mode & sslCloseUseDefaultTimeout) ? ctx->timeout : (Int32)timeout;
  if (ctx->open && !(mode & sslCloseDontSendShutdown)) ptls_close(ctx->tls, to_ms(t));
  ctx->open = 0;
  return errNone;
}

static Int32 transfer(SslContext *ctx, void *buf, Int32 len, Int32 timeout, Err *errRet, int writing) {
  int e = PTLS_EARG, r = -1;

  if (ctx && ctx->open && buf && len >= 0) {
    r = writing ? ptls_write(ctx->tls, buf, len, to_ms(timeout), &e)
                : ptls_read(ctx->tls, buf, len, to_ms(timeout), &e);
  }
  Err err = ctx ? set_error(ctx, e) : sslErrNullArg;
  if (errRet) *errRet = err;
  return r;
}

Int32 SslRead(UInt16 refnum, SslContext *ctx, void *buffer, Int32 bufferLen, Err *errRet) {
  return transfer(ctx, buffer, bufferLen, ctx ? ctx->timeout : 0, errRet, 0);
}

Int32 SslWrite(UInt16 refnum, SslContext *ctx, void *buffer, Int32 bufferLen, Err *errRet) {
  return transfer(ctx, buffer, bufferLen, ctx ? ctx->timeout : 0, errRet, 1);
}

Int16 SslSend(UInt16 refnum, SslContext *ctx, void *buffer, UInt16 bufferLen, UInt16 flags, void *toAddr, UInt16 toLen, Int32 timeout, Err *errRet) {
  // the result is 16 bits
  return transfer(ctx, buffer, bufferLen > 0x7fff ? 0x7fff : bufferLen, timeout, errRet, 1);
}

Int16 SslReceive(UInt16 refnum, SslContext *ctx, void *buffer, UInt16 bufferLen, UInt16 flags, void *fromAddr, UInt16 fromLen, Int32 timeout, Err *errRet) {
  return transfer(ctx, buffer, bufferLen > 0x7fff ? 0x7fff : bufferLen, timeout, errRet, 0);
}

Err SslPeek(UInt16 refnum, SslContext *ctx, void **buffer_ptr, Int32 *availableBytes, Int32 readSize) {
  return sslErrNotImplemented;
}

void SslConsume(UInt16 refnum, SslContext *ctx, Int32 number) {
}

// writes are not buffered
Err SslFlush(UInt16 refnum, SslContext *ctx, Int32 *outstanding) {
  if (outstanding) *outstanding = 0;
  return errNone;
}
