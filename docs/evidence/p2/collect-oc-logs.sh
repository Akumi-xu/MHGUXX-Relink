#!/usr/bin/env bash
# Copy OpenCore/panic logs from the ESP into the workspace so the agent can read them; needs root to read the ESP.
# Usage: sudo bash collect-oc-logs.sh
set -euo pipefail
BASE=/home/elite/Documents/deepseek-harness/default-workspace/.work/OSX-KVM/hackintosh
OUT="$BASE/logs/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$OUT"
# OpenCore (Target 65) and ApplePanic write next to OpenCore / on the ESP root; grab everything matching.
find /boot/efi -maxdepth 4 -type f \( -iname 'opencore-*.txt' -o -iname 'panic-*.txt' -o -iname '*.panic' \) -print0 2>/dev/null \
  | while IFS= read -r -d '' f; do cp -a "$f" "$OUT/$(echo "$f" | sed 's#^/boot/efi/##; s#/#__#g')"; done
# OpenCore UEFI-variable log (Target bit 0x10): GUID 4D1FDA02-38C7-4A6A-9CC6-4BCCA8B38C14, usually readable from Linux
for v in /sys/firmware/efi/efivars/4d1fda02-* /sys/firmware/efi/efivars/*boot-log*; do
    [[ -f "$v" ]] || continue
    cp -a "$v" "$OUT/$(basename "$v").efivar" 2>/dev/null || true
done
ls -la /boot/efi > "$OUT/esp-root-listing.txt" 2>&1 || true
ls -la /boot/efi/EFI/OC > "$OUT/efi-oc-listing.txt" 2>&1 || true
chown -R "${SUDO_UID:-0}:${SUDO_GID:-0}" "$OUT" 2>/dev/null || true
echo "logs copied to: $OUT"
find "$OUT" -maxdepth 1 -type f -printf '  %f (%s bytes)\n'
for f in "$OUT"/*opencore* "$OUT"/*panic*; do
    [[ -f "$f" ]] || continue
    echo "===== $f (last 80 lines) ====="
    tail -n 80 "$f"
done
