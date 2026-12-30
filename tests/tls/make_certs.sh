#!/bin/sh
# Test certificates: make_certs.sh <directory>. ca.pem is the only trusted root.
set -e
mkdir -p "$1"; cd "$1"
ca() { openssl req -x509 -newkey rsa:2048 -nodes -days 30 -subj "/CN=$2" -keyout $1.key -out $1.pem 2>/dev/null; }
leaf() { # name issuer san days
  openssl req -newkey rsa:2048 -nodes -subj "/CN=$1" -keyout $1.key -out $1.csr 2>/dev/null
  printf 'subjectAltName=%s\nbasicConstraints=CA:FALSE\n' "$3" > $1.ext
  days=${4:-30}
  openssl x509 -req -in $1.csr -CA $2.pem -CAkey $2.key -CAcreateserial -days $days -extfile $1.ext -out $1.pem 2>/dev/null
}
ca ca "PumpkinOS test CA"
ca other "Unknown CA"
leaf good ca DNS:localhost
leaf expired ca DNS:localhost -1
leaf wrongname ca DNS:other.example
leaf untrusted other DNS:localhost
openssl req -x509 -newkey rsa:2048 -nodes -days 30 -subj /CN=localhost -addext subjectAltName=DNS:localhost -keyout selfsigned.key -out selfsigned.pem 2>/dev/null
