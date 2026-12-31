#!/usr/bin/env bash
# UCRT64, from the repository root. A caller may supply an offline ZIP.
set -euo pipefail
py=${PY:-tools/venv/Scripts/python.exe}
root=${1:-.efk}
mkdir "$root"  # clean input and build trees only
sdk="$root/EffekseerForCpp1.80.8"
libs="$root/build"
archive="$root/EffekseerForCpp1.80.8.zip"
if [[ -n "${EFK_ARCHIVE:-}" ]]; then
    cp "$EFK_ARCHIVE" "$archive"
else
    url=$("$py" -c 'import json; print(json.load(open("runtime/effects/sdk.json"))["source_archive"]["url"])')
    curl --fail --location --retry 3 --proto '=https' -o "$archive" "$url"
fi

# Check the official ZIP before extraction, then the raw source tree before CMake.
"$py" -B - "$archive" "$root" <<'PY'
import sys
import zipfile
sys.path.insert(0, "runtime/effects")
import prepare_sdk
prepare_sdk.check_archive(sys.argv[1], prepare_sdk.load_manifest())
with zipfile.ZipFile(sys.argv[1]) as z:
    z.extractall(sys.argv[2])
PY
"$py" -B runtime/effects/prepare_sdk.py "$sdk" "$root/stage" --archive "$archive"
cmake -G Ninja -S "$sdk" -B "$libs" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_FLAGS="-include algorithm -Wno-error=unknown-pragmas" \
  -DBUILD_VULKAN=ON -DBUILD_VULKAN_COMPILER=OFF -DBUILD_EXAMPLES=OFF -DUSE_OPENAL=OFF -DUSE_DSOUND=OFF -DUSE_XAUDIO2=OFF \
  -DBUILD_DX9=OFF -DBUILD_DX11=OFF -DBUILD_DX12=OFF -DBUILD_GL=OFF -DBUILD_SHARED_LIBS=OFF
cmake --build "$libs" --parallel 4 --target Effekseer EffekseerRendererCommon EffekseerRendererLLGI EffekseerRendererVulkan LLGI
# Record the runner-specific library hashes as evidence, never as trusted inputs.
"$py" -B runtime/effects/prepare_sdk.py --print-pins "$sdk" --archive "$archive" \
    --build-dir "$libs" > "$root/pins.json"
