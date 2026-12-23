#!/bin/sh
# Cross-build the native Mods probes (and the C content library) for Android ABIs with the NDK:
# proves kind=native mods and the native ABI (v12) compile for arm64-v8a / x86_64. Runtime loading on a device is
# verified externally (dlopen of runtime_mods/<id>/<lib>.so from the app's folder).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
NDK=${NDK:-${ANDROID_NDK_HOME:-/opt/android-ndk}}
LLVM=$(ls -d "$NDK"/toolchains/llvm/prebuilt/*/bin 2>/dev/null | head -n 1)
[ -n "$LLVM" ] || { echo "cross_rm_native: no NDK toolchain (set NDK=/path/to/ndk)" >&2; exit 2; }
OUT=${OUT:-/tmp/rm-android-native}
mkdir -p "$OUT"
for abi in arm64-v8a x86_64; do
    case "$abi" in arm64-v8a) triple=aarch64-linux-android29 ;; *) triple=x86_64-linux-android29 ;; esac
    CC="$LLVM/clang --target=$triple"
    for m in native_test_mod native_p4_mod native_weapon_mod; do
        $CC -O2 -fPIC -shared -Iruntime -Isdk/runtime-mod/lib "$ROOT/tests/$m.c" -o "$OUT/$abi-$m.so"
        file "$OUT/$abi-$m.so" | grep -q "ARM aarch64\|x86-64" || { echo "unexpected ELF for $abi-$m" >&2; exit 1; }
        echo "built $OUT/$abi-$m.so"
    done
done
echo "cross_rm_native: OK"
