#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>

#include "ptls.h"

#ifndef HAVE_MBEDTLS

void ptls_note_host(uint32_t addr, const char *name) { (void)addr; (void)name; }
void ptls_set_ca_path(const char *path) { (void)path; }
ptls_t *ptls_new(void) { return NULL; }
void ptls_free(ptls_t *t) { (void)t; }
int ptls_set_fd(ptls_t *t, int fd) { (void)t; (void)fd; return PTLS_ENOTBUILT; }
int ptls_set_host(ptls_t *t, const char *name) { (void)t; (void)name; return PTLS_ENOTBUILT; }
int ptls_handshake(ptls_t *t, int32_t ms) { (void)t; (void)ms; return PTLS_ENOTBUILT; }
int ptls_read(ptls_t *t, void *buf, int len, int32_t ms, int *err) { (void)t; (void)buf; (void)len; (void)ms; *err = PTLS_ENOTBUILT; return -1; }
int ptls_write(ptls_t *t, const void *buf, int len, int32_t ms, int *err) { (void)t; (void)buf; (void)len; (void)ms; *err = PTLS_ENOTBUILT; return -1; }
int ptls_close(ptls_t *t, int32_t ms) { (void)t; (void)ms; return PTLS_ENOTBUILT; }

#else

#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <psa/crypto.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

#define HOSTS 64
#define NAME_LEN 256

struct ptls_t {
  mbedtls_ssl_context ssl;
  mbedtls_ssl_config conf;
  int fd, ready, broken;
  char name[NAME_LEN];
};

static struct { uint32_t addr; char name[NAME_LEN]; } hosts[HOSTS];
static int next_host;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static mbedtls_x509_crt ca;
static int ca_loaded;
static char ca_path[512];

void ptls_note_host(uint32_t addr, const char *name) {
  struct in_addr a;
  int i;

  if (!name || strlen(name) >= NAME_LEN || inet_pton(AF_INET, name, &a) == 1) return;
  pthread_mutex_lock(&lock);
  for (i = 0; i < HOSTS && hosts[i].addr != addr; i++);
  if (i == HOSTS) i = next_host++ % HOSTS;
  hosts[i].addr = addr;
  strcpy(hosts[i].name, name);
  pthread_mutex_unlock(&lock);
}

void ptls_set_ca_path(const char *path) {
  pthread_mutex_lock(&lock);
  if (ca_loaded) mbedtls_x509_crt_free(&ca);
  ca_loaded = 0;
  ca_path[0] = 0;
  if (path) strncat(ca_path, path, sizeof(ca_path)-1);
  pthread_mutex_unlock(&lock);
}

static int load_path(const char *path) {
  struct stat st;
  if (stat(path, &st) != 0) return 0;
  // positive results count the certificates which could not be parsed
  if (S_ISDIR(st.st_mode)) mbedtls_x509_crt_parse_path(&ca, path);
  else mbedtls_x509_crt_parse_file(&ca, path);
  return ca.version != 0;
}

// called with the lock held
static int load_ca(void) {
  static const char *system_paths[] = {
#ifdef ANDROID
    "/apex/com.android.conscrypt/cacerts", "/system/etc/security/cacerts",
#else
    "/etc/ssl/certs/ca-certificates.crt",
#endif
    NULL
  };
  int i;

  if (ca_loaded) return 1;
  mbedtls_x509_crt_init(&ca);
  if (ca_path[0]) ca_loaded = load_path(ca_path);
#ifndef ANDROID
  else if (getenv("SSL_CERT_FILE")) ca_loaded = load_path(getenv("SSL_CERT_FILE"));
#endif
  else for (i = 0; system_paths[i] && !ca_loaded; i++) ca_loaded = load_path(system_paths[i]);
  if (!ca_loaded) mbedtls_x509_crt_free(&ca);
  return ca_loaded;
}

static int64_t now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int bio_send(void *p, const unsigned char *buf, size_t len) {
  ssize_t r = send(((ptls_t *)p)->fd, buf, len, MSG_NOSIGNAL);
  if (r >= 0) return (int)r;
  return (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? MBEDTLS_ERR_SSL_WANT_WRITE : -0x004E;
}

static int bio_recv(void *p, unsigned char *buf, size_t len) {
  ssize_t r = recv(((ptls_t *)p)->fd, buf, len, MSG_DONTWAIT);
  if (r >= 0) return (int)r;
  return (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? MBEDTLS_ERR_SSL_WANT_READ : -0x004C;
}

// waits for what the last call asked for; 0 = ready, else a PTLS error
static int wait_io(ptls_t *t, int want, int64_t end) {
  struct pollfd p = { t->fd, want == MBEDTLS_ERR_SSL_WANT_READ ? POLLIN : POLLOUT, 0 };
  int64_t left;
  int r;

  do {
    left = end < 0 ? -1 : end - now_ms();
    if (end >= 0 && left < 0) left = 0;
    r = poll(&p, 1, (int)left);
  } while (r < 0 && errno == EINTR);
  return r > 0 ? PTLS_OK : r == 0 ? PTLS_ETIMEOUT : PTLS_EIO;
}

static int again(int r) {
  return r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE;
}

ptls_t *ptls_new(void) {
  ptls_t *t = calloc(1, sizeof(ptls_t));
  if (t) {
    mbedtls_ssl_init(&t->ssl);
    mbedtls_ssl_config_init(&t->conf);
    t->fd = -1;
  }
  return t;
}

void ptls_free(ptls_t *t) {
  if (t) {
    mbedtls_ssl_free(&t->ssl);
    mbedtls_ssl_config_free(&t->conf);
    free(t);
  }
}

int ptls_set_fd(ptls_t *t, int fd) {
  if (!t || fd < 0 || t->ready || t->broken) return PTLS_EARG;
  t->fd = fd;
  return PTLS_OK;
}

int ptls_set_host(ptls_t *t, const char *name) {
  if (!t || !name || !name[0] || strlen(name) >= NAME_LEN || t->ready || t->broken) return PTLS_EARG;
  strcpy(t->name, name);
  return PTLS_OK;
}

static int lookup_name(ptls_t *t) {
  struct sockaddr_in a;
  socklen_t len = sizeof(a);
  int i;

  if (getpeername(t->fd, (struct sockaddr *)&a, &len) != 0 || a.sin_family != AF_INET) return 0;
  pthread_mutex_lock(&lock);
  for (i = 0; i < HOSTS; i++) {
    if (hosts[i].name[0] && hosts[i].addr == a.sin_addr.s_addr) {
      strcpy(t->name, hosts[i].name);
      break;
    }
  }
  pthread_mutex_unlock(&lock);
  return t->name[0] != 0;
}

static int cert_error(uint32_t flags) {
  if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return PTLS_ENAME;
  if (flags & MBEDTLS_X509_BADCERT_EXPIRED) return PTLS_EEXPIRED;
  if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) return PTLS_EUNTRUSTED;
  if (flags & MBEDTLS_X509_BADCERT_FUTURE) return PTLS_ENOTYET;
  return PTLS_ECERT;
}

int ptls_handshake(ptls_t *t, int32_t ms) {
  int64_t end = ms < 0 ? -1 : now_ms() + ms;
  int r, ok;

  if (!t || t->fd < 0 || t->ready || t->broken) return PTLS_EARG;
  if (!t->name[0] && !lookup_name(t)) return PTLS_ENONAME;

  pthread_mutex_lock(&lock);
  ok = psa_crypto_init() == PSA_SUCCESS;
  r = ok && load_ca();
  pthread_mutex_unlock(&lock);
  if (!ok) return PTLS_EPROTO;
  if (!r) return PTLS_ENOCA;

  // a context which failed once cannot be used again
  t->broken = 1;
  if (mbedtls_ssl_config_defaults(&t->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0) return PTLS_ENOMEM;
  mbedtls_ssl_conf_min_tls_version(&t->conf, MBEDTLS_SSL_VERSION_TLS1_2);
  mbedtls_ssl_conf_authmode(&t->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
  mbedtls_ssl_conf_ca_chain(&t->conf, &ca, NULL);
  if (mbedtls_ssl_setup(&t->ssl, &t->conf) != 0) return PTLS_ENOMEM;
  if (mbedtls_ssl_set_hostname(&t->ssl, t->name) != 0) return PTLS_ENOMEM;
  mbedtls_ssl_set_bio(&t->ssl, t, bio_send, bio_recv, NULL);

  for (;;) {
    r = mbedtls_ssl_handshake(&t->ssl);
    if (r == 0) break;
    if (again(r)) {
      if ((r = wait_io(t, r, end)) != PTLS_OK) return r;
    } else if (r == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) {
      return cert_error(mbedtls_ssl_get_verify_result(&t->ssl));
    } else {
      return (r == MBEDTLS_ERR_SSL_CONN_EOF) ? PTLS_EEOF : PTLS_EPROTO;
    }
  }

  t->broken = 0;
  t->ready = 1;
  return PTLS_OK;
}

int ptls_read(ptls_t *t, void *buf, int len, int32_t ms, int *err) {
  int64_t end = ms < 0 ? -1 : now_ms() + ms;
  int r, w;

  *err = PTLS_EARG;
  if (!t || !t->ready || !buf || len < 0) return -1;
  *err = PTLS_OK;
  if (len == 0) return 0;

  for (;;) {
    r = mbedtls_ssl_read(&t->ssl, buf, len);
    if (r > 0) return r;
    if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    if (r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) continue;
    if (again(r)) {
      if ((w = wait_io(t, r, end)) == PTLS_OK) continue;
      *err = w; // a time out leaves the connection usable
      return -1;
    }
    // includes the connection closed without close_notify: the data may be cut
    *err = (r == 0 || r == MBEDTLS_ERR_SSL_CONN_EOF) ? PTLS_EEOF : PTLS_EPROTO;
    t->ready = 0;
    t->broken = 1;
    return -1;
  }
}

int ptls_write(ptls_t *t, const void *buf, int len, int32_t ms, int *err) {
  int64_t end = ms < 0 ? -1 : now_ms() + ms;
  int r, w, done = 0;

  *err = PTLS_EARG;
  if (!t || !t->ready || !buf || len < 0) return -1;
  *err = PTLS_OK;

  while (done < len) {
    r = mbedtls_ssl_write(&t->ssl, (const unsigned char *)buf + done, len - done);
    if (r > 0) { done += r; continue; }
    if (again(r)) {
      if ((w = wait_io(t, r, end)) == PTLS_OK) continue;
      *err = w;
    } else {
      *err = PTLS_EIO;
    }
    // an unfinished record must not be followed by other data
    t->ready = 0;
    t->broken = 1;
    return done ? done : -1;
  }
  return done;
}

int ptls_close(ptls_t *t, int32_t ms) {
  int64_t end = ms < 0 ? -1 : now_ms() + ms;
  int r;

  if (!t) return PTLS_EARG;
  if (t->ready) {
    while (again(r = mbedtls_ssl_close_notify(&t->ssl))) {
      if (wait_io(t, r, end) != PTLS_OK) break;
    }
    t->ready = 0;
    t->broken = 1;
  }
  return PTLS_OK;
}

#endif
