#!/bin/bash
# Signs a built APK with the permanent key.
#
#   android/sign.sh in.apk out.apk next.apk old.keystore
#   android/sign.sh --check     only looks at the key
#
# out.apk: the old debug key is replaced by the permanent one (APK signature
#   scheme v3.1), so that it installs over the builds made before, with their data.
# next.apk: the permanent key alone, as builds are when the old key is gone. The
#   emulator test installs it over out.apk.
# If old.keystore does not exist, out.apk has the permanent key alone too.
#
# KEYSTORE_BASE64 and KEYSTORE_PASSWORD come from the repository's secrets.
set -euo pipefail
IN=$1; OUT=${2:-}; NEXT=${3:-}; OLD=${4:-}
ALIAS=${KEY_ALIAS:-pumpkinos}
TOOLS="$ANDROID_HOME/build-tools/34.0.0"; HERE=$(cd "$(dirname "$0")" && pwd)
OLD_SHA=6ac3646a2d5f0d2af0364ee7660370037bc376ef7d33df7bfb38c97d226de6b0
LINEAGE="$HERE/signing.lineage" # certificates and signatures, nothing secret
fail() { echo "::error::$1"; exit 1; }
sha() { keytool -exportcert -keystore "$1" -storepass:env "$2" -alias "$3" 2>/dev/null | sha256sum | cut -c1-64; }

[ -n "${KEYSTORE_BASE64:-}" ] || fail "The secret KEYSTORE_BASE64 is not set"
[ -n "${KEYSTORE_PASSWORD:-}" ] || fail "The secret KEYSTORE_PASSWORD is not set"
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT; umask 077
# What often gets copied with it is left out: BEGIN and END lines of certutil,
# quotes, a byte order mark, a data: prefix, a file name before "=". The log is public, so of a
# wrong value only its kind is told.
python3 - "$TMP/new" <<'PY' || exit 1
import base64, os, re, sys
v = os.environ["KEYSTORE_BASE64"]
t = re.sub(r"-----[^-]*-----", "", v)
t = re.sub(r"^\s*data:[^,]*,", "", t)
t = re.sub(r"^\s*KEYSTORE_BASE64\s*[=:]", "", t)
t = re.sub(r"\\[rn]", "", t)
t = re.sub(r"[\s\ufeff\u200b\u00a0\"'`]", "", t).replace("-", "+").replace("_", "/").rstrip("=")
why = None
if "\u2026" in t or "..." in t: why = "it was shortened: there is a ... in it"
elif re.search(r"[^A-Za-z0-9+/]", t): why = "it has characters that Base64 does not have"
elif len(t) < 1000: why = "it is much too short for a keystore"
elif len(t) % 4 == 1: why = "its length is wrong, a part is missing"
else:
    def dec(x): return base64.b64decode(x + "=" * (-len(x) % 4)) if len(x) % 4 != 1 else b""
    def store(x): return x[:1] == b"\x30" or x[:4] == b"\xfe\xed\xfe\xed"
    d = dec(t)
    at = t.find("MII", 1, 300)
    if not store(d) and re.fullmatch(rb"[A-Za-z0-9+/=\s]+", d) and store(dec(re.sub(rb"[\s=]", b"", d).decode())):
        print("KEYSTORE_BASE64 was encoded twice"); d = dec(re.sub(rb"[\s=]", b"", d).decode())
    elif not store(d) and at > 0 and store(dec(t[at:])):
        print("KEYSTORE_BASE64 has text before the keystore"); d = dec(t[at:])
    if d[:1] != b"\x30" and d[:4] != b"\xfe\xed\xfe\xed": why = "it is Base64 of something that is not a keystore: " + (
        "a ZIP file" if d[:2] == b"PK" else "an APK or JAR signature" if b"META-INF" in d[:200] else "a picture" if d[:4] in (b"\x89PNG", b"\xff\xd8\xff\xe0") else
        "a text file" if re.fullmatch(rb"[\x09\x0a\x0d\x20-\x7e]+", d[:200]) else "UTF-16 text" if d[:2] in (b"\xff\xfe", b"\xfe\xff") else
        "a keystore whose beginning is missing" if b"\x2a\x86\x48\x86\xf7\x0d\x01" in d else "unknown or encrypted data")
    elif d[:2] == b"\x30\x82" and len(d) < 4 + int.from_bytes(d[2:4], "big"): why = "the end of the keystore is missing"
if why:
    print("::error::KEYSTORE_BASE64: " + why)
    sys.exit(1)
if d[:2] == b"\x30\x82" and len(d) > 4 + int.from_bytes(d[2:4], "big"):
    print("KEYSTORE_BASE64 has text after the keystore"); d = d[:4 + int.from_bytes(d[2:4], "big")]
open(sys.argv[1], "wb").write(d)
PY
opens() { keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD >/dev/null 2>&1; }
if ! opens; then
  # a line end or the name copied with the password
  KEYSTORE_PASSWORD=$(printf %s "$KEYSTORE_PASSWORD" | tr -d '\r\n' | sed -E 's/^[[:space:]]*(KEYSTORE_PASSWORD[[:space:]]*[=:])?[[:space:]]*//; s/[[:space:]]+$//'); export KEYSTORE_PASSWORD
  echo "::add-mask::$KEYSTORE_PASSWORD"
  if ! opens; then
    case "$(openssl pkcs12 -in "$TMP/new" -noout -passin env:KEYSTORE_PASSWORD 2>&1)" in
      *"invalid password"*) fail "KEYSTORE_PASSWORD is not the password of this keystore (the keystore itself is readable)";;
      *) fail "KEYSTORE_BASE64 is damaged: characters are missing or were added inside it";;
    esac
  fi
fi
keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD -alias "$ALIAS" >/dev/null 2>&1 ||
  fail "No key with the alias $ALIAS; there is: $(keytool -list -keystore "$TMP/new" -storepass:env KEYSTORE_PASSWORD 2>/dev/null | grep -o '^[^,]*, .*Entry' | cut -d, -f1 | tr '\n' ' ')"
echo "permanent key: SHA-256 $(sha "$TMP/new" KEYSTORE_PASSWORD "$ALIAS")"
[ "$IN" != --check ] || exit 0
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
