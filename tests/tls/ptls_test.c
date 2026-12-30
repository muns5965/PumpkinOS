// The TLS layer against local servers: ptls_test <ca.pem> <good port> ...
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "ptls.h"

static int fails;

static int dial(int port) {
  struct sockaddr_in a = {0};
  int s = socket(AF_INET, SOCK_STREAM, 0);
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = inet_addr("127.0.0.1");
  if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) { perror("connect"); exit(1); }
  fcntl(s, F_SETFL, O_NONBLOCK); // as PumpkinOS leaves it
  return s;
}

static void run(const char *what, int port, const char *name, int expect) {
  const char *req = "GET / HTTP/1.0\r\nHost: localhost\r\n\r\n";
  char page[2048];
  int s = dial(port), total = 0, n, err = 0, r, ok;
  ptls_t *t = ptls_new();
  ptls_set_fd(t, s);
  if (name) ptls_set_host(t, name);
  r = ptls_handshake(t, 5000);
  ok = r == expect;
  if (r == PTLS_OK) {
    ok = ok && ptls_write(t, req, strlen(req), 5000, &err) == (int)strlen(req);
    while (total < (int)sizeof(page)-1 && (n = ptls_read(t, page+total, sizeof(page)-1-total, 5000, &err)) > 0) total += n;
    page[total] = 0;
    ok = ok && strstr(page, "HTTPS OK") != NULL;
  } else {
    // nothing may be sent or read after a failed handshake
    ok = ok && ptls_write(t, req, strlen(req), 1000, &err) == -1 && ptls_read(t, page, 1, 1000, &err) == -1;
  }
  printf("%s %s: result %d, expected %d\n", ok ? "PASS" : "FAIL", what, r, expect);
  fails += !ok;
  ptls_close(t, 1000);
  ptls_free(t);
  close(s);
}

int main(int argc, char **argv) {
  int p[8];
  for (int i = 0; i < 6 && i+2 < argc; i++) p[i] = atoi(argv[i+2]);
  ptls_set_ca_path(argv[1]);
  run("no server name", p[0], NULL, PTLS_ENONAME);
  run("trusted certificate", p[0], "localhost", PTLS_OK);
  run("expired", p[1], "localhost", PTLS_EEXPIRED);
  run("other name", p[2], "localhost", PTLS_ENAME);
  run("unknown issuer", p[3], "localhost", PTLS_EUNTRUSTED);
  run("self signed", p[4], "localhost", PTLS_EUNTRUSTED);
  run("TLS 1.2 server", p[5], "localhost", PTLS_OK);
  ptls_note_host(inet_addr("127.0.0.1"), "localhost");
  run("name from the DNS lookup", p[0], NULL, PTLS_OK);
  ptls_set_ca_path("/nonexistent");
  run("no trusted certificates", p[0], "localhost", PTLS_ENOCA);
  printf("fails=%d\n", fails);
  return fails != 0;
}
