#!/bin/sh
# Fetch the WAMR 2.3.0 prebuilt wamrc (x86_64 Linux host) used to compile .wasm -> .aot for kind=wasm.
# The binary is not committed (78 MB); desktop Fast-JIT does not need it; AOT (.aot) and Android AOT packs do.
# Usage: sdk/runtime-mod/fetch_wamrc.sh [DEST_DIR]   (default: <repo>/.work/phase0/wamrc)
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
DEST=${1:-"$ROOT/.work/phase0/wamrc"}
VER=2.3.0
URL="https://github.com/bytecodealliance/wasm-micro-runtime/releases/download/WAMR-${VER}/wamrc-${VER}-x86_64-ubuntu-22.04.zip"
SHA_ZIP=3bd43eedd5b13f0e52c4e296ee0ad1c08766d3d9ad6ef78690804d702cc49c66
SHA_BIN=7665b20576ba87baa37d22a96a9bc4261e7e6ebc6242ea0ea546496d9e1f35b3
mkdir -p "$DEST"
cd "$DEST"
if [ -x ./wamrc ] && [ "$(sha256sum ./wamrc | cut -d' ' -f1)" = "$SHA_BIN" ]; then
    echo "wamrc already fetched: $DEST/wamrc"
    exit 0
fi
curl -fsSL -A 'Mozilla/5.0' "$URL" -o wamrc.zip
echo "$SHA_ZIP  wamrc.zip" | sha256sum -c -
unzip -o wamrc.zip >/dev/null
chmod +x wamrc
echo "$SHA_BIN  wamrc" | sha256sum -c -
"$DEST/wamrc" --version
