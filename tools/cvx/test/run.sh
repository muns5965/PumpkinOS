#!/bin/bash
# The database test on the desktop build: one program run twice over the same
# storage, then the same program under another id, which must see none of it.
set -eu
DIR=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$DIR/../../.." && pwd)
CC="m68k-linux-gnu-gcc"; W=$(mktemp -d)
$CC -m68000 -mshort -mpcrel -Os -ffreestanding -fno-jump-tables -fexec-charset=CP949 \
    -fno-builtin -fno-ivopts -c -o "$W/dbtest.o" "$DIR/dbtest.c"
printf 'SECTIONS {\n .text 0 : { *(.text.start) *(.text .text.*) *(.rodata .rodata.*) }\n /DISCARD/ : { *(.note .note.*) }\n}\n' > "$W/t.ld"
$CC -nostdlib -Wl,--build-id=none -T "$W/t.ld" -o "$W/dbtest.elf" "$W/dbtest.o"
m68k-linux-gnu-objcopy -O binary "$W/dbtest.elf" "$W/dbtest.bin"
store="$W/store"
for id in DBT1 DBT2; do
  python3 "$DIR/mkcvx.py" "$W/dbtest.bin" "$W/$id.cvx" $id "$id"
  "$DIR/../build.sh" "$W/$id.cvx" "$W/$id.prc" >/dev/null 2>&1
done
run() { KEEP="$store" "$ROOT/tests/pc/run_prc.sh" "$W/$1.prc" 8 >/dev/null 2>&1 || true
  ! grep -aq "panic: " "$ROOT/tests/pc/out/$1.log" || { echo "FAIL: crash in $1"; exit 1; }
  python3 -I "$DIR/memo.py" "$store"; }
for step in "DBT1 first" "DBT1 again" "DBT2 other"; do
  set -- $step; echo "== $step"; run $1
done
