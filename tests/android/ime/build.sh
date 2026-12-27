#!/bin/sh
# Builds the test keyboard with the SDK's own tools: build.sh out.apk
set -e
OUT=$(realpath -m "$1"); cd "$(dirname "$0")"
BT="$ANDROID_HOME/build-tools/34.0.0"; JAR="$ANDROID_HOME/platforms/android-34/android.jar"
T=$(mktemp -d); mkdir -p "$T/c" "$(dirname "$OUT")"
"$BT/aapt" package -f -M AndroidManifest.xml -S resources -I "$JAR" -F "$T/a.apk"
javac -nowarn -source 8 -target 8 -cp "$JAR" -d "$T/c" src/test/ime/Keyboard.java
"$BT/d8" --lib "$JAR" --min-api 26 --output "$T" $(find "$T/c" -name '*.class')
(cd "$T" && zip -q a.apk classes.dex)
"$BT/zipalign" -f 4 "$T/a.apk" "$T/b.apk"
"$BT/apksigner" sign --ks ~/.android/debug.keystore --ks-pass pass:android --key-pass pass:android --out "$OUT" "$T/b.apk"
