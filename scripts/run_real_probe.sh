#!/bin/sh
# Repeatable real-game probe run on a COPY of the save (never touches the user's real save).
# Usage: scripts/run_real_probe.sh OUT_DIR [--mods DIR] [--save SAVE_BASE] [--quest N] [--seconds S]
#                                   [--window WxH] [--env K=V ...] [--no-quickhunt]
# Runs build/mhguxx-relink from build/, with MHGU_SAVE_DIR pointing at a copy of the save under OUT_DIR/save.
# Screenshots go to OUT_DIR/shots (control file `shot`); log.txt and shots are copied to OUT_DIR after the run.
# The game is killed with SIGKILL after the capture window (sdlquit is not reliable mid-quest).
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=""; MODS=""; SAVE="${HOME}/.local/share/MHGUXX-Relink/save"; QUEST=101; SECS=50; WIN=1280x720; QUICK=1
EXTRA_ENV=""
while [ $# -gt 0 ]; do
  case "$1" in
    --mods) MODS=$2; shift 2 ;;
    --save) SAVE=$2; shift 2 ;;
    --quest) QUEST=$2; shift 2 ;;
    --seconds) SECS=$2; shift 2 ;;
    --window) WIN=$2; shift 2 ;;
    --no-quickhunt) QUICK=0; shift ;;
    --env) EXTRA_ENV="$EXTRA_ENV $2"; shift 2 ;;
    -h|--help) sed -n '2,8p' "$0"; exit 0 ;;
    -*) echo "unknown arg $1" >&2; exit 2 ;;
    *) OUT=$1; shift ;;
  esac
done
[ -n "$OUT" ] || { echo "missing OUT_DIR" >&2; exit 2; }
[ -x "$ROOT/build/mhguxx-relink" ] || { echo "missing build/mhguxx-relink (run make first)" >&2; exit 1; }
OUT=$(mkdir -p "$OUT" && cd "$OUT" && pwd)
SAVE=$(cd "$SAVE" 2>/dev/null && pwd) || { echo "save base not found: $SAVE" >&2; exit 1; }
rm -rf "$OUT/save" "$OUT/shots" "$OUT/log.txt"; mkdir -p "$OUT/save"
cp -a "$SAVE/." "$OUT/save/"
CTL="$OUT/ctl.txt"; : > "$CTL"
cd "$ROOT/build" || exit 1
rm -f log.txt
# shellcheck disable=SC2086
MHGU_SAVE_DIR="$OUT/save" MHGU_CONTROL="$CTL" MHGU_WINDOW="$WIN" MHGU_FPS=1 MHGU_NO_PREWARM=1 \
  ${MODS:+MHGU_RUNTIME_MODS_DIR="$MODS"} ${QUICK:+"MHGU_QUICKHUNT=$QUEST"} $EXTRA_ENV \
  ./mhguxx-relink > "$OUT/game.out" 2>&1 &
GPID=$!
sleep $((SECS > 6 ? SECS - 6 : 1))
printf 'shot probe\n' >> "$CTL"
sleep 5
cp log.txt "$OUT/log.txt" 2>/dev/null || true
cp shots/*.png "$OUT/shots" 2>/dev/null || mkdir -p "$OUT/shots" && cp shots/*.png "$OUT/shots" 2>/dev/null || true
kill -9 "$GPID" 2>/dev/null || true
wait "$GPID" 2>/dev/null || true
echo "real probe done: out=$OUT log=$OUT/log.txt shots=$OUT/shots/ (save copy at $OUT/save)"
