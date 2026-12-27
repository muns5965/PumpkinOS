#!/bin/bash
# Signs a built APK with the permanent key.
#
#   android/sign.sh in.apk out.apk next.apk old.keystore
#
# out.apk: the old debug key is replaced by the permanent one (APK signature
#   scheme v3.1), so that it installs over the builds made before, with their data.
# next.apk: the permanent key alone, as builds are when the old key is gone. The
#   emulator test installs it over out.apk.
# If old.keystore does not exist, out.apk has the permanent key alone too.
#
# KEYSTORE_BASE64 and KEYSTORE_PASSWORD come from the repository's secrets.
set -euo pipefail
IN=$1; OUT=$2; NEXT=$3; OLD=$4
ALIAS=${KEY_ALIAS:-pumpkinos}
TOOLS="$ANDROID_HOME/build-tools/34.0.0"; HERE=$(cd "$(dirname "$0")" && pwd)
OLD_SHA=6ac3646a2d5f0d2af0364ee7660370037bc376ef7d33df7bfb38c97d226de6b0
LINEAGE="$HERE/signing.lineage" # certificates and signatures, nothing secret
fail() { echo "::error::$1"; exit 1; }
sha() { keytool -exportcert -keystore "$1" -storepass:env "$2" -alias "$3" 2>/dev/null | sha256sum | cut -c1-64; }

[ -n "${KEYSTORE_BASE64:-}" ] || fail "The secret KEYSTORE_BASE64 is not set"
[ -n "${KEYSTORE_PASSWORD:-}" ] || fail "The secret KEYSTORE_PASSWORD is not set"
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT; umask 077
printf %s "$KEYSTORE_BASE64" | tr -d ' \r\n' | base64 -d > "$TMP/new" 2>/dev/null || fail "KEYSTORE_BASE64 is not Base64"
keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD >/dev/null 2>&1 || fail "The keystore does not open: wrong KEYSTORE_PASSWORD, or KEYSTORE_BASE64 is not a keystore"
keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD -alias "$ALIAS" >/dev/null 2>&1 ||
  fail "No key with the alias $ALIAS; there is: $(keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD 2>/dev/null | grep -o '^[^,]*, .*Entry' | cut -d, -f1 | tr '\n' ' ')"
echo "permanent key: SHA-256 $(sha "$TMP/new" KEYSTORE_PASSWORD "$ALIAS")"
export DEBUG_PASSWORD=android
new=(--ks "$TMP/new" --ks-key-alias "$ALIAS" --ks-pass env:KEYSTORE_PASSWORD --key-pass env:KEYSTORE_PASSWORD)
old=(--ks "$OLD" --ks-key-alias androiddebugkey --ks-pass env:DEBUG_PASSWORD --key-pass env:DEBUG_PASSWORD)

"$TOOLS/apksigner" sign "${new[@]}" --out "$NEXT" "$IN"
if [ -f "$OLD" ]; then
  [ "$(sha "$OLD" DEBUG_PASSWORD androiddebugkey)" = $OLD_SHA ] || fail "The old key is not the one of the earlier builds"
  if [ ! -f "$LINEAGE" ]; then
    "$TOOLS/apksigner" rotate --out "$LINEAGE" --old-signer "${old[@]}" --new-signer "${new[@]}"
    echo "signing.lineage, to be added to the repository:"; base64 -w0 "$LINEAGE"; echo
  fi
  "$TOOLS/apksigner" sign "${old[@]}" --next-signer "${new[@]}" --lineage "$LINEAGE" --out "$OUT" "$IN"
else
  echo "::warning::The old key is gone: this APK installs only over builds that have the permanent key"
  cp "$NEXT" "$OUT"
fi
for f in "$OUT" "$NEXT"; do echo "$f"; "$TOOLS/apksigner" verify --verbose --print-certs "$f" | grep -E "Verified|SHA-256 digest" | grep -v "public key"; done
