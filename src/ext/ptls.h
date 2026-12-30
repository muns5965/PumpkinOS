// TLS client on an already connected socket, for the Palm SslLib.
// Nothing here depends on Palm headers, so it can be tested on the PC.
#ifndef PTLS_H
#define PTLS_H

#include <stdint.h>

typedef struct ptls_t ptls_t;

enum {
  PTLS_OK = 0,
  PTLS_ENOTBUILT,   // built without Mbed TLS
  PTLS_EARG,
  PTLS_ENOMEM,
  PTLS_ENOCA,       // no trusted certificates on this system
  PTLS_ENONAME,     // server name unknown: nothing to check the certificate against
  PTLS_ENAME,       // certificate is for another name
  PTLS_EUNTRUSTED,  // unknown issuer or self signed
  PTLS_EEXPIRED,
  PTLS_ENOTYET,
  PTLS_ECERT,       // other certificate problem
  PTLS_ETIMEOUT,
  PTLS_EEOF,
  PTLS_EIO,
  PTLS_EPROTO
};

// remember which name an IPv4 address (s_addr) was looked up as
void ptls_note_host(uint32_t addr, const char *name);
// trusted certificates, a PEM file or a directory; NULL = those of the system
void ptls_set_ca_path(const char *path);

ptls_t *ptls_new(void);
void ptls_free(ptls_t *t);
int ptls_set_fd(ptls_t *t, int fd);
int ptls_set_host(ptls_t *t, const char *name);
// timeouts in milliseconds, negative = no limit
int ptls_handshake(ptls_t *t, int32_t ms);
// return the number of bytes, 0 at the end of the stream, -1 with *err set
int ptls_read(ptls_t *t, void *buf, int len, int32_t ms, int *err);
int ptls_write(ptls_t *t, const void *buf, int len, int32_t ms, int *err);
// sends close_notify; the socket stays open, it belongs to the caller
int ptls_close(ptls_t *t, int32_t ms);

#endif
