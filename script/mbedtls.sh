#!/bin/sh
# Downloads Mbed TLS and builds its static libraries.
#   script/mbedtls.sh <work directory> <install directory> [cmake options]
set -e
VERSION=4.1.2
SHA256=392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126
WORK=$1; OUT=$2; shift 2
mkdir -p "$WORK"
WORK=$(cd "$WORK" && pwd)
TAR="$WORK/mbedtls-$VERSION.tar.bz2"
SRC="$WORK/mbedtls-$VERSION"
if [ ! -d "$SRC" ]; then
  curl -fL -o "$TAR" "https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$VERSION/mbedtls-$VERSION.tar.bz2"
  echo "$SHA256  $TAR" | sha256sum -c - 2>/dev/null || echo "$SHA256  $TAR" | shasum -a 256 -c -
  tar -xjf "$TAR" -C "$WORK"
  # applications run in threads
  python3 "$SRC/scripts/config.py" set MBEDTLS_THREADING_C
  python3 "$SRC/scripts/config.py" set MBEDTLS_THREADING_PTHREAD
fi
CMAKE=${CMAKE:-cmake}
"$CMAKE" -S "$SRC" -B "$OUT/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$OUT" -DCMAKE_INSTALL_LIBDIR=lib "$@"
"$CMAKE" --build "$OUT/build" -j4
"$CMAKE" --install "$OUT/build" >/dev/null
