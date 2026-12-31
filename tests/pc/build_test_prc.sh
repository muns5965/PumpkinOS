#!/bin/sh
# Builds the 68K test applications into tests/pc/out. Needs m68k-linux-gnu-gcc
# and tools/prcbuild (made by the desktop build).
set -e
cd "$(dirname "$0")"
mkdir -p out/res
one() { # name creator flags source
  m68k-linux-gnu-gcc -m68000 $3 -c -o out/$1.o prc/${4:-test68k.S}
  m68k-linux-gnu-ld -Ttext=0 -e start --oformat binary -o out/res/code0001.bin out/$1.o
  # above A5 = 0, globals = 16 bytes, empty jump table
  printf '\000\000\000\000\000\000\000\020\000\000\000\000\000\000\000\000' > out/res/code0000.bin
  ../../tools/prcbuild -f out/$1.prc -t appl -c $2 -n $1 out/res/code0000.bin out/res/code0001.bin
}
one Test68K T68K ""
one TestHangul THAN "-DHANGUL"
one TestSonyHR TSHR "-DSONYHR"
python3 make_images.py
one TestImage TIMG "" testimg.S
python3 make_memo.py out/MemoDB.pdb
ls -l out/*.prc out/*.pdb
