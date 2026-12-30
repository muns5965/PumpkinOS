#!/bin/sh
# run.sh <mbedtls install directory>: the TLS layer against local servers
set -e
cd "$(dirname "$0")"
M=$(cd "$1" && pwd); W=$(mktemp -d)
sh make_certs.sh "$W"
cc -Wall -DHAVE_MBEDTLS -I../../src/ext -I"$M/include" -o "$W/ptls_test" ptls_test.c ../../src/ext/ptls.c -L"$M/lib" -lmbedtls -lmbedx509 -ltfpsacrypto -lpthread
PIDS=""; trap 'kill $PIDS 2>/dev/null' EXIT
serve() { python3 server.py "$W" "$@" & PIDS="$PIDS $!"; }
serve good 14431; serve expired 14432; serve wrongname 14433; serve untrusted 14434; serve selfsigned 14435; serve good 14436 TLSv1_2
sleep 1
"$W/ptls_test" "$W/ca.pem" 14431 14432 14433 14434 14435 14436
