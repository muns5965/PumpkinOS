#!/bin/bash
# Types Korean into Memo Pad through a real Android input connection, then
# reads the memo's bytes from PumpkinOS's storage, also after a restart.
set -u
P=org.pumpkinos.android; RC=0
as() { adb shell "run-as $P sh -c '$1'"; }
hex() { python3 -c "import sys; print(sys.argv[1].encode('utf-16-be').hex())" "$1"; }
ime() { adb shell am broadcast -a test.ime -e do "'$1'" >/dev/null; sleep 0.4; }
compose() { for t in "$@"; do ime "c=$(hex "$t")"; done; }
memos() { as "cat files/pumpkin/vfs/app_storage/MemoDB_*/*.00" | python3 -c "
import sys; print([m.decode('cp949','replace').lower() for m in sys.stdin.buffer.read().split(b'\0') if m])"; }
check() { local got; got=$(memos); case "$got" in *"'${2,,}'"*) echo "PASS: $1";; *) echo "FAIL: $1: want $2, got $got"; RC=1;; esac; }
W=1080; read -r W H < <(adb shell wm size | grep -oE '[0-9]+x[0-9]+' | tail -1 | tr x ' ')
UP=0
tap() { # Palm coordinates on the 320x532 screen, moved up by UP host pixels
  local y0=$(( (H - W * 532 / 320) / 2 - UP ))
  echo "tap $1,$2 at $(( $1 * W / 320 )),$(( y0 + $2 * W / 320 ))"
  adb shell input tap $(( $1 * W / 320 )) $(( y0 + $2 * W / 320 )); sleep 1; }

adb install -r "$1"
# the system finds a new keyboard a little after it is installed
for n in $(seq 20); do adb shell ime enable test.ime/.Keyboard 2>&1 | grep -q "Unknown" || break; sleep 2; done
adb shell ime set test.ime/.Keyboard; sleep 2
adb shell ime list -s
adb shell am force-stop $P
as "sed -i \"s/ launcher = .*//\" files/pumpkin/script/pumpkin_android.lua"
adb logcat -c
adb shell am start -W -n $P/.PumpkinActivity >/dev/null; sleep 15
tap 294 506; sleep 3                       # Memo Pad from the Launcher's dock, as a person does
tap 37 305; adb exec-out screencap -p > shots/memo_new.png
tap 101 465; sleep 3
adb exec-out screencap -p > shots/memo_keyboard.png
UP=$(adb logcat -d | grep -oE "screen moved up by [0-9]+" | tail -1 | grep -oE "[0-9]+$"); UP=${UP:-0}
echo "keyboard open, screen moved up by $UP pixels"
[ "$UP" -gt 100 ] && echo "PASS: screen moves up for the keyboard" || { echo "FAIL: screen did not move"; RC=1; }

ime "t=$(hex guest)"
compose ㅎ 하 한; adb exec-out screencap -p > shots/memo_composing.png
compose 한ㄱ 한그 한글; ime f
ime "t=$(hex '😀')"; ime "d=2"          # an emoji the Palm does not have, and back
ime "t=$(hex ' ab가')"; ime "d=1"; ime "k=67"   # both ways to delete
compose ㄴ 나                              # still composing when tapped
tap 28 40                                  # on the "e", away from the edge gestures
adb exec-out screencap -p > shots/memo_tapped.png
ime "m=-1"                                 # the arrow of a keyboard
compose ㄱ 가; ime f
ime "k=22"; ime "t=$(hex X)"               # right arrow
ime "m=1"; ime "p=$(hex A한B글C)"
adb exec-out screencap -p > shots/memo_typed.png
adb shell input keyevent 4; sleep 2; UP=0
for n in 1 2 3; do  # Done; Android's note about the clipboard can be in the way
  tap 28 305; sleep 2; [ "$(memos)" != "[]" ] && break; echo "Done: try $n had no effect"; adb exec-out screencap -p > shots/memo_done$n.png; sleep 5
done
adb exec-out screencap -p > shots/memo_list.png
check "typed through Android" "g가uXeA한B글Cst한글 a나"
adb shell "input keyevent 4; input keyevent 4"; sleep 7
adb shell am start -W -n $P/.PumpkinActivity >/dev/null; sleep 12
check "the memo is there after a restart" "g가uXeA한B글Cst한글 a나"
adb shell ime reset >/dev/null
adb logcat -d | grep -E "TestIme|no character for|notice:|screen moved|new keyboard text|PumpkinOS: touch" | cut -c1-140 | tail -50
exit $RC
