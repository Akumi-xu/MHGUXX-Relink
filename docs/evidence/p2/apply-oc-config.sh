#!/usr/bin/env bash
# Apply a prepared OpenCore config variant to the ESP (needs root) and keep a backup of what was there.
# Usage: sudo bash apply-oc-config.sh [debug1|debug2-nomat|debug3-bare|restore]
set -euo pipefail
BASE=/home/elite/Documents/deepseek-harness/default-workspace/.work/OSX-KVM/hackintosh
ESP=/boot/efi/EFI/OC
VARIANT="${1:-debug1}"
mkdir -p "$BASE/backup" "$BASE/logs"
if [[ "$VARIANT" == "restore" ]]; then
    LAST=$(ls -1t "$BASE/backup"/config.before-*.plist 2>/dev/null | head -n 1 || true)
    if [[ -z "$LAST" ]]; then echo "no backup found in $BASE/backup"; exit 1; fi
    SRC="$LAST"
else
    SRC="$BASE/efi-baremetal/EFI/OC/config-${VARIANT}.plist"
    if [[ ! -f "$SRC" ]]; then echo "no such variant: $SRC"; ls -1 "$BASE"/efi-baremetal/EFI/OC/config-*.plist; exit 1; fi
fi
TS=$(date +%Y%m%d-%H%M%S)
if [[ -f "$ESP/config.plist" ]]; then
    cp -f "$ESP/config.plist" "$BASE/backup/config.before-${VARIANT}-${TS}.plist"
    echo "backup: $BASE/backup/config.before-${VARIANT}-${TS}.plist"
fi
cp -f "$SRC" "$ESP/config.plist"
# NVMeFix is the only extra kext not present in the original ESP; keep it staged in the ESP for debug4 variants.
if [[ -d "$BASE/efi-baremetal/EFI/OC/Kexts/NVMeFix.kext" && -d "$ESP/Kexts" ]]; then
    rm -rf "$ESP/Kexts/NVMeFix.kext"
    # ESP is FAT32: never use cp -a/-p here (ownership/permissions cannot be preserved; cp exits nonzero under set -e).
    cp -r "$BASE/efi-baremetal/EFI/OC/Kexts/NVMeFix.kext" "$ESP/Kexts/NVMeFix.kext"
    echo "kext: NVMeFix.kext -> $ESP/Kexts/NVMeFix.kext"
    ls -l "$ESP/Kexts/NVMeFix.kext/Contents/MacOS/NVMeFix" "$ESP/Kexts/NVMeFix.kext/Contents/Info.plist"
fi
sync
chown "${SUDO_UID:-0}:${SUDO_GID:-0}" "$BASE/backup/config.before-${VARIANT}-${TS}.plist" 2>/dev/null || true
echo "applied: $VARIANT ($SRC) -> $ESP/config.plist"
ls -l "$ESP/config.plist"
