#!/bin/bash
# Installs the APK on the connected device or emulator, starts it, then starts
# the 68K test app in it. Screenshots and logs go to shots/.
set -u
APK=$1; PRC=$2; P=org.pumpkinos.android; mkdir -p shots; RC=0
PIDS=
alive() { PIDS="$PIDS $(adb shell pidof $P)"; adb shell pidof $P >/dev/null && echo "PASS: $1" || { echo "FAIL: $1"; RC=1; }; }
as() { adb shell "run-as $P sh -c '$1'"; }
# the emulator's language stays English: Korean must work whatever it is
echo "locale: $(adb shell getprop ro.product.locale)"
adb shell settings put secure immersive_mode_confirmations confirmed
# what is on top of the app, for reading a failure in the log
top() { adb shell dumpsys window | grep -E "mCurrentFocus|mFocusedApp" | sort -u
  adb shell uiautomator dump /data/local/tmp/ui.xml >/dev/null; adb shell cat /data/local/tmp/ui.xml | grep -o 'text="[^"]\+"' | head; }
if [ -f signing/old.apk ]; then bash tests/android/sign.sh signing/old.apk "$APK" signing/next.apk signing/memo.pdb || RC=1; fi
# over an earlier build that has already run, as on a phone
if [ -f old/app-debug.apk ]; then
  adb install -r --abi arm64-v8a old/app-debug.apk && adb shell am start -W -n $P/.PumpkinActivity >/dev/null; sleep 15
  adb shell am force-stop $P; echo "updating from $(adb shell dumpsys package $P | grep -m1 versionName)"
fi
adb install -r --abi arm64-v8a "$APK" || exit 1
adb shell dumpsys package $P | grep -m1 versionName
adb logcat -c
adb shell am start -W -n $P/.PumpkinActivity; sleep 25
for n in 1 2 3 4 5 6; do adb exec-out screencap -p > shots/strip$n.png; sleep 0.7; done
adb exec-out screencap -p > shots/launcher.png; top; alive "launcher is running"
adb shell am force-stop $P
# starts a test app in place of the Launcher
run() {
  adb push "$(dirname "$PRC")/$1.prc" /data/local/tmp/$1.prc
  adb shell chmod 644 /data/local/tmp/$1.prc
  as "cp /data/local/tmp/$1.prc files/pumpkin/vfs/app_install/"
  as "sed -i \"s/^  mode     = 1,.*/  mode     = 1, launcher = \\\"$1\\\",/\" files/pumpkin/script/pumpkin_android.lua"
  as "grep launcher files/pumpkin/script/pumpkin_android.lua"
  adb shell am start -W -n $P/.PumpkinActivity; sleep 25
  adb exec-out screencap -p > shots/$1.png; top; alive "$1 is running"
}
run TestHangul
adb shell am force-stop $P
run Test68K
adb shell am force-stop $P
run TestImage
python3 tests/pc/check_image.py shots/TestImage.png android || RC=1
adb shell am force-stop $P
run Test68K
# Back twice closes the app after saving, once does not; then it starts again
adb shell input keyevent 4; sleep 4; alive "still running after one Back"
adb shell "input keyevent 4; input keyevent 4"; sleep 7
if adb shell pidof $P >/dev/null; then echo "FAIL: Back twice did not close the app"; RC=1; else echo "PASS: Back twice closes the app"; fi
adb logcat -d | grep -E "saving system preferences|PumpkinOS: closing" | tail -2
adb logcat -d | grep -q "saving system preferences" && echo "PASS: preferences saved" || { echo "FAIL: preferences not saved"; RC=1; }
adb shell am start -W -n $P/.PumpkinActivity >/dev/null; sleep 12; alive "starts again after closing"
adb logcat -d > shots/logcat.txt
# a slow emulator may reach the time limit first: the frame must still be told
grep -E "start cover removed|first app frame after" shots/logcat.txt | tail -4
grep -q "first app frame after" shots/logcat.txt && echo "PASS: the first app frame was told" || { echo "FAIL: the first app frame was not told"; RC=1; }
as "ls files/pumpkin files/pumpkin/vfs/app_storage"
# lines of our own processes only: the emulator's Google apps crash by themselves
for pid in $PIDS; do awk -v p=$pid '$3==p' shots/logcat.txt; done > shots/app.log
grep -hoE "host language.*|LanguageSet.*|built in.*|installed \"Korean\"|module [0-9]+ .*" shots/app.log | sort | uniq -c
echo "app processes:$PIDS, $(wc -l < shots/app.log) log lines"
[ -s shots/app.log ] || { echo "FAIL: no log lines from the app"; RC=1; }
if grep -E "Fatal signal|FATAL EXCEPTION|panic:|UnsatisfiedLink" shots/app.log || grep "$P" shots/logcat.txt | grep -E "Fatal signal|ANR in"; then echo "FAIL: crash in the log"; RC=1; else echo "PASS: no crash in the log"; fi
grep -iE "SDL|pumpkin" shots/logcat.txt | grep -E " [WE] " | head -20
as "cat files/pumpkin/crash.log"
python3 tests/android/check_screens.py shots "$(dirname "$PRC")" Test68K TestHangul || RC=1
bash tests/android/typing.sh "$(dirname "$APK")/test-keyboard.apk" || RC=1
exit $RC
