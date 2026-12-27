#!/bin/bash
# The change of the signing key on a device: a build with the old key, with a
# memo; over it one with the key replaced; over that one with the new key alone.
#   tests/android/sign.sh old.apk rotated.apk next.apk memo.pdb
set -u
P=org.pumpkinos.android; RC=0
as() { adb shell "run-as $P sh -c '$1'"; }
memos() { as "cat files/pumpkin/vfs/app_storage/MemoDB_*/*.00" | sha256sum; }
start() { adb shell am start -W -n $P/.PumpkinActivity >/dev/null; sleep 15; adb shell pidof $P >/dev/null || { echo "FAIL: $1 does not run"; RC=1; }; adb shell am force-stop $P; }
adb install --abi arm64-v8a "$1" || exit 1
start "the old build"
adb push "$4" /data/local/tmp/memo.pdb >/dev/null; adb shell chmod 644 /data/local/tmp/memo.pdb
as "cp /data/local/tmp/memo.pdb files/pumpkin/vfs/app_install/"
start "the old build with a memo"
BEFORE=$(memos); as "ls files/pumpkin/vfs/app_storage" | grep Memo
[ "$BEFORE" != "$(printf '' | sha256sum)" ] || { echo "FAIL: no memo to test with"; RC=1; }
for f in "$2" "$3"; do
  if adb install -r --abi arm64-v8a "$f"; then echo "PASS: $(basename "$f") installs over the one before"; else echo "FAIL: $(basename "$f") does not install"; RC=1; break; fi
  start "$(basename "$f")"
  [ "$(memos)" = "$BEFORE" ] && echo "PASS: the memos are unchanged" || { echo "FAIL: the memos changed"; RC=1; }
done
adb uninstall $P >/dev/null
exit $RC
