#!/bin/sh
# ./build.sh app.cvx [app.prc [data.cvd ...]]   (needs m68k-linux-gnu-gcc; no Palm or CellVic SDK)
set -e
# ./build.sh --runtime out.bin: the runtime alone, for module/build.sh
[ -n "$1" ] || { echo "usage: $0 app.cvx [app.prc [data.cvd ...]]" >&2; exit 2; }
DIR=$(cd "$(dirname "$0")" && pwd)
CVX=$1
if [ "$1" = --runtime ]; then RUNTIME=$2; fi
OUT=${2:-$(basename "${1%.*}").prc}
shift
[ $# -eq 0 ] || shift
W=$(mktemp -d)
CC="m68k-linux-gnu-gcc -m68000 -mshort -mpcrel -Os -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-jump-tables -fno-tree-loop-distribute-patterns -fno-tree-slsr -fomit-frame-pointer -fno-ivopts -fno-store-merging -ffunction-sections -fexec-charset=CP949 -Wall"
$CC -c -o "$W/runtime.o" "$DIR/runtime.c"
$CC -fno-merge-constants -c -o "$W/cvdb.o" "$DIR/cvdb.c"
m68k-linux-gnu-as -m68000 -o "$W/glue.o" "$DIR/glue.S"
m68k-linux-gnu-ld -T "$DIR/runtime.ld" --emit-relocs -e start -o "$W/runtime.elf" "$W/runtime.o" "$W/cvdb.o" "$W/glue.o"
if m68k-linux-gnu-readelf -r "$W/runtime.elf" | grep -E 'R_68K_(32|16|8) '; then echo "absolute addresses in the code" >&2; exit 1; fi
m68k-linux-gnu-objcopy -O binary -j .text "$W/runtime.elf" "$W/runtime.bin"
if [ -n "${RUNTIME:-}" ]; then cp "$W/runtime.bin" "$RUNTIME"; rm -rf "$W"; exit 0; fi
python3 "$DIR/cvx2prc.py" "$W/runtime.bin" "$CVX" "$OUT" "$@"
rm -rf "$W"
