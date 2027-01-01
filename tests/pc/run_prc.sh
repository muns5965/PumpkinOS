#!/bin/bash
# Runs a PRC in the desktop build with the phone's screen layout, without a
# display, and saves a screenshot and the log.
#
#   tests/pc/run_prc.sh app.prc [seconds] [x,y ...]
#
# Each x,y is a tap on the 320x544 screen after the app is up. Extra databases:
# EXTRA="a.pdb b.pdb". The phone's language: PALM_LANG=ko_KR.UTF-8. Results: tests/pc/out/<file>.png and <file>.log.
# TYPING=file feeds keyboard and pen events, see typing.c.
# FROM_LAUNCHER=1 starts the Launcher instead of the app, as on a phone.
# Exit code: 0 the app started and kept running, 1 it did not, 2 usage.
set -u
PRC=${1:-}; SECS=${2:-6}; shift; shift
[ -f "$PRC" ] || { echo "usage: $0 app.prc [seconds] [x,y ...]"; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
OUT="$HERE/out"; mkdir -p "$OUT"; ID=$(basename "$PRC" .prc)
# KEEP=dir uses that directory and leaves what is stored in it for the next run
RUN=${KEEP:-$(mktemp -d "${TMPDIR:-/tmp}/pumpkin.XXXXXX")}
mkdir -p "$RUN/vfs/app_storage" "$RUN/script"
if [ ! -e "$RUN/bin" ]; then
  cp -R "$ROOT/vfs/app_install" "$ROOT/vfs/app_card" "$RUN/vfs/"
  ln -s "$ROOT/bin" "$RUN/bin"
fi
# RECEIVE=1 installs the PRC the way a file opened while the app was closed
# arrives on a phone (use with FROM_LAUNCHER=1)
DEST="$RUN/vfs/app_install"
[ -n "${RECEIVE:-}" ] && DEST="$RUN/vfs/app_receive" && mkdir -p "$DEST"
cp "$PRC" "$DEST/"
[ -z "${EXTRA:-}" ] || cp $EXTRA "$RUN/vfs/app_install/"
NAME=$(head -c 32 "$PRC" | tr -d '\000')
sed -e "s/fullscreen = true/fullscreen = false/" -e "s/dia_trim = 12/dia_trim = 0/" \
    -e "s/^  mode     = 1,/  mode     = 1, $([ -n "${FROM_LAUNCHER:-}" ] || echo "launcher = \"$NAME\",")/" \
    "$ROOT/script/pumpkin_android.lua" > "$RUN/script/run.lua"
if [ -n "${TYPING:-}" ] && [ ! "$OUT/typing.so" -nt "$HERE/typing.c" ]; then cc -shared -fPIC -o "$OUT/typing.so" "$HERE/typing.c" -ldl -lSDL2 || exit 2; fi
cat > "$RUN/go.sh" <<EOF
cd "$RUN"
env ${TYPING:+LD_PRELOAD=$OUT/typing.so} ${TYPING:+PUMPKIN_TYPING=$TYPING} LANG=${PALM_LANG:-en_US.UTF-8} LD_LIBRARY_PATH=./bin SDL_AUDIODRIVER=dummy "$ROOT/pumpkin" -d 1 -f "$RUN/run.log" -s libscriptlua ./script/run.lua & P=\$!
sleep $SECS
for t in $*; do xdotool mousemove \$((40+\${t%,*})) \$((28+\${t#*,})) mousedown 1; sleep .2; xdotool mouseup 1; sleep 1; done
import -window root -crop 320x544+40+28 +repage "$OUT/$ID.png"
kill \$P; wait \$P 2>/dev/null
EOF
xvfb-run -a -s "-screen 0 400x600x24" bash "$RUN/go.sh" >/dev/null 2>&1
cp "$RUN/run.log" "$OUT/$ID.log"
echo "run directory: $RUN"
echo "$ID: screenshot tests/pc/out/$ID.png, log tests/pc/out/$ID.log"
echo "not implemented calls:"; grep -o '[A-Za-z0-9]* not implemented' "$OUT/$ID.log" | sort | uniq -c
if grep -q "panic: \|SysFatalAlert" "$OUT/$ID.log"; then echo "FAIL"; grep -o "panic: .*" "$OUT/$ID.log" | sort -u; exit 1; fi
[ -n "${FROM_LAUNCHER:-}" ] || grep -q "launch name \"$NAME\"\|starting \"$NAME\"" "$OUT/$ID.log" || { echo "FAIL: $NAME did not start"; exit 1; }
echo "PASS"
