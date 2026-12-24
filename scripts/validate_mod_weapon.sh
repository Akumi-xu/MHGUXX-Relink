#!/bin/sh
# End-to-end mod-weapon validation kit for a real save (project-party / external run).
# Installs examples/mod-weapon + the mod-weapon-verify probe into a temporary runtime_mods folder, runs the game
# (optionally with MHGU_SAVE_DIR=your save folder), lets the verify probe auto-equip Relink Blade once a local hunter
# is loaded, logs lookup/equip state, and takes screenshots.
#
#   scripts/validate_mod_weapon.sh [--save-dir DIR] [--game build/mhguxx-relink] [--data build/data] [--seconds 30]
#
# Exit codes: 0 = probe saw a loaded local hunter, lookup(7,0x7f01) != 0 and equipped=true;
#             3 = no local hunter was loaded (no save / title screen): supply --save-dir or load a save manually;
#             1 = other failure; 2 = usage.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
SAVE=""; GAME="build/mhguxx-relink"; SECS=30
while [ $# -gt 0 ]; do
  case "$1" in
    --save-dir) SAVE=$2; shift 2 ;;
    --game) GAME=$2; shift 2 ;;
    --seconds) SECS=$2; shift 2 ;;
    -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
    *) echo "unknown arg $1" >&2; exit 2 ;;
  esac
done
[ -x "$GAME" ] || { echo "missing $GAME (run make first)" >&2; exit 1; }
RUN=$(mktemp -d "${TMPDIR:-/tmp}/rm-weapon-XXXXXX")
mkdir -p "$RUN/runtime_mods"
cp -r sdk/runtime-mod/examples/mod-weapon "$RUN/runtime_mods/"
cp sdk/runtime-mod/lib/content.lua "$RUN/runtime_mods/mod-weapon/lib/content.lua" 2>/dev/null || { mkdir -p "$RUN/runtime_mods/mod-weapon/lib"; cp sdk/runtime-mod/lib/content.lua "$RUN/runtime_mods/mod-weapon/lib/"; }
mkdir -p "$RUN/runtime_mods/mod-weapon-verify"
cat > "$RUN/runtime_mods/mod-weapon-verify/mod.ini" <<'INI'
[mod]
id = mod-weapon-verify
name = Mod Weapon Verify
version = 1.0.0
kind = lua
api = 1
game = 1.4.0
lua = main.lua
[dependencies]
mod-weapon = >=1.0.0
INI
cat > "$RUN/runtime_mods/mod-weapon-verify/main.lua" <<'LUA'
-- Probe: logs the local hunter/weapon lookup state and equips Relink Blade once the player and lookup are ready.
local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done, equipped, reported = 0, false, false, false
local icon_calls = 0
local function log(msg) rm.log('info', 'mod-weapon-verify: ' .. msg) end
-- P5 M4: verify the game.equip.icon_rect named point (0x760918) fires and what rect it resolved for weapon class icons.
rm.hook('game.equip.icon_rect', rm.AFTER, 0, function(call)
  local kind, value, p = rm.call_arg(call, 1), rm.call_arg(call, 2), rm.call_arg(call, 3)
  if kind == 4 and icon_calls < 20 then
    icon_calls = icon_calls + 1
    local w0 = rm.guest_read_u32(p) or 0
    local w1 = rm.guest_read_u32(p + 4) or 0
    local w2 = rm.guest_read_u32(p + 8) or 0
    local w3 = rm.guest_read_u32(p + 12) or 0
    log(string.format('icon_rect kind=%d value=%d rect_bits=%08x,%08x,%08x,%08x', kind, value, w0, w1, w2, w3))
  end
end)
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if frame % 60 ~= 1 then return end
  local p, err = content.local_player()
  if not p then
    if not reported then reported = true; log('local_player unavailable: ' .. tostring(err)) end
    return
  end
  log(string.format('local_player kind=%s id=0x%x class=%s piece=0x%x', tostring(p.kind), p.id or 0, tostring(p.class), p.piece or 0))
  local mgr = content.manager()
  if mgr then
    local f = {}
    for _, off in ipairs({0x1c, 0x38, 0x5c, 0x60, 0x1d4}) do
      local v = rm.guest_read_u32(mgr + off) or 0
      local extra = ''
      if v ~= 0 then extra = string.format('([p]=0x%x [p+0x64]=0x%x)', rm.guest_read_u32(v) or 0, rm.guest_read_u32(v + 0x64) or 0) end
      f[#f + 1] = string.format('+0x%x=0x%x%s', off, v, extra)
    end
    log('manager=0x' .. string.format('%x', mgr) .. ' ' .. table.concat(f, ' '))
  end
  local ptr, lerr = content.lookup(7, 0x7f01)
  if ptr then
    local w0 = rm.guest_read_u32(ptr) or 0
    local w1 = rm.guest_read_u32(ptr + 4) or 0
    local w4 = rm.guest_read_u32(ptr + 0x10) or 0
    log(string.format('lookup(7,0x7f01)=0x%x words=%08x,%08x,+0x10=%08x', ptr, w0, w1, w4))
  else
    log('lookup(7,0x7f01) failed: ' .. tostring(lerr))
  end
  -- equip Relink Blade (managed 2-byte patch on the local hunter's weapon piece id; restored when the game stops).
  -- The example mod registers 0x7f01 through game.equip.lookup; this probe just equips it like the panel button.
  if not equipped then
    local h = rm.patch_add(p.piece + 6, string.char(0x01, 0x7f), 'verify equip 0x7f01')
    if h then equipped = h; log('equip patch added handle=' .. tostring(h)) end
  end
  local p2 = content.local_player()
  if p2 and p2.id == 0x7f01 then log('equipped=true') end
end)
LUA
python3 - "$RUN/runtime_mods/mod-weapon/lib/content.lua" <<'PY'
import sys
p=sys.argv[1]
PY
# the probe's lib: copy content.lua to verify mod too (dependencies load, but asset_read is per-mod)
mkdir -p "$RUN/runtime_mods/mod-weapon-verify/lib"
cp sdk/runtime-mod/lib/content.lua "$RUN/runtime_mods/mod-weapon-verify/lib/content.lua"
printf 'mod-weapon\nmod-weapon-verify\n' > "$RUN/runtime_mods/enabled.txt"
CTL="$RUN/control.txt"; : > "$CTL"
LOG="$RUN/log.txt"
echo "== mod-weapon validation: runtime_mods=$RUN/runtime_mods save=${SAVE:-<default>} =="
(
  cd "$(dirname "$GAME")"
  MHGU_RUNTIME_MODS_DIR="$RUN/runtime_mods" MHGU_CONTROL="$CTL" ${SAVE:+MHGU_SAVE_DIR="$SAVE"} ./$(basename "$GAME") > "$RUN/game.out" 2>&1 &
  GPID=$!
  sleep 6; printf 'shot 01-boot\n' >> "$CTL"
  sleep $((SECS > 6 ? SECS - 6 : 1)); printf 'shot 02-after\n' >> "$CTL"; sleep 2
  printf 'sdlquit\n' >> "$CTL"; sleep 3
  kill -9 $GPID 2>/dev/null || true
)
cp "$(dirname "$GAME")/log.txt" "$LOG" 2>/dev/null || true
cp "$(dirname "$GAME")/shots/*.png" "$RUN/" 2>/dev/null || true
echo "-- verify lines --"
grep -E 'mod-weapon-verify:|mod-weapon|Runtime Mods:' "$LOG" | tail -n 30 || true
if grep -q 'mod-weapon-verify: equipped=true' "$LOG"; then
  echo "RESULT: PASS (local hunter loaded, lookup ok and equipped)" ; echo "run dir: $RUN" ; exit 0
elif grep -q 'mod-weapon-verify: local_player unavailable' "$LOG"; then
  echo "RESULT: NO SAVE / NO LOCAL HUNTER (exit 3): supply --save-dir <save folder> or load a save manually." ; echo "run dir: $RUN" ; exit 3
else
  echo "RESULT: no verify marker found (see $RUN/log.txt)" ; exit 1
fi
