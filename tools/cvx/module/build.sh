#!/bin/sh
# ./build.sh [CellVic.prc]: the CellVic module (needs m68k-linux-gnu-gcc).
# A release of the module has a higher number than the one before.
set -e
VERSION=${CELLVIC_VERSION:-16}
DIR=$(cd "$(dirname "$0")" && pwd)
CVX=$DIR/..
OUT=${1:-CellVic.prc}
W=$(mktemp -d)
"$CVX/build.sh" --runtime "$W/runtime.bin"
CC="m68k-linux-gnu-gcc -m68000 -mshort -mpcrel -Os -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-jump-tables -fno-tree-loop-distribute-patterns -fno-tree-slsr -fomit-frame-pointer -fno-ivopts -fno-store-merging -ffunction-sections -fexec-charset=CP949 -Wall"
$CC -DMODULE_VERSION=$VERSION ${CELLVIC_CFLAGS:-} -c -o "$W/module.o" "$DIR/module.c"
m68k-linux-gnu-as -m68000 -o "$W/traps.o" "$DIR/traps.S"
printf 'SECTIONS {\n  .text 0 : { *(.text.start) *(.text*) *(.rodata*) }\n  .data : { *(.data*) *(.bss*) *(COMMON) }\n  ASSERT(SIZEOF(.data) == 0, "globals are not possible here")\n  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }\n}\n' > "$W/m.ld"
m68k-linux-gnu-ld -T "$W/m.ld" --emit-relocs -e start -o "$W/module.elf" "$W/module.o" "$W/traps.o"
if m68k-linux-gnu-readelf -r "$W/module.elf" | grep -E 'R_68K_(32|16|8) '; then echo "absolute addresses in the code" >&2; exit 1; fi
m68k-linux-gnu-objcopy -O binary -j .text "$W/module.elf" "$W/module.bin"
python3 "$DIR/mkmodule.py" $VERSION "$W/module.bin" "$W/runtime.bin" "$OUT" "$CVX"/colors/*.colors
rm -rf "$W"
echo "$OUT: CellVic module version $VERSION"
