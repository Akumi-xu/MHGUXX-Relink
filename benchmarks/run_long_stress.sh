#!/bin/sh
# Long-run RSS / stability stress: compare "8 mods + ForgeBench" vs "ForgeBench only" in the real game.
# Samples VmRSS every 5s, counts host.frame callbacks and errors/conflicts. Usage: run_long_stress.sh [SECONDS=60]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
B="$ROOT/build"; MODS="$B/runtime_mods"; DUR=${1:-60}
[ -x "$B/mhguxx-relink" ] || { echo "build/mhguxx-relink missing (run make)"; exit 2; }
HBNRO=${HBNRO:-"$ROOT/../.work/phase0/forge-bench/forgebench.nro"}
prepare_mods() {  # 1=8 mods, 0=no runtime mods
    rm -rf "$MODS" "$B/mods/ForgeBench"
    mkdir -p "$B/mods/ForgeBench/romfs/nativeNX/plugins"
    [ -f "$HBNRO" ] && cp "$HBNRO" "$B/mods/ForgeBench/romfs/nativeNX/plugins/" || true
    if [ "$1" = 1 ]; then
        mkdir -p "$MODS"
        cp -r "$ROOT/sdk/runtime-mod/examples/hello-f1" "$ROOT/sdk/runtime-mod/examples/dep-lib" "$ROOT/sdk/runtime-mod/examples/dep-user" \
              "$ROOT/sdk/runtime-mod/examples/native-hello" "$ROOT/sdk/runtime-mod/examples/ui-panel" \
              "$ROOT/sdk/runtime-mod/examples/game-events" "$ROOT/sdk/runtime-mod/examples/wasm-rust" "$MODS/"
        ( cd "$MODS/native-hello" && cc -O2 -fPIC -shared -I"$ROOT/runtime" native.c -o native-hello.so )
        if [ -f "$ROOT/obj/runtime-mod-test/mods/wasm-aot/mod.aot" ]; then
            mkdir -p "$MODS/wasm-aot"
            cp "$ROOT/obj/runtime-mod-test/mods/wasm-aot/mod.wasm" "$ROOT/obj/runtime-mod-test/mods/wasm-aot/mod.aot" "$MODS/wasm-aot/"
            printf '[mod]\nid = wasm-aot\nname = WASM AOT Test\nversion = 1.0.0\nkind = wasm\nwasm = mod.wasm\naot_x86_64 = mod.aot\napi = 1\ngame = 1.4.0\n' > "$MODS/wasm-aot/mod.ini"
        fi
        printf 'dep-user\ndep-lib\nnative-hello\nhello-f1\nwasm-rust\nwasm-aot\nui-panel\ngame-events\n' > "$MODS/enabled.txt"
    fi
}
run_mode() {  # NAME  MODS(0|1)
    prepare_mods "$2"
    : > "$B/log.txt"
    ( cd "$B" || exit 1; exec ./mhguxx-relink >/dev/null 2>&1 ) &
    PID=$!
    sleep 1
    first=""; last=""; samples=0
    t=0
    while [ "$t" -lt "$DUR" ]; do
        sleep 5; t=$((t + 5))
        rss=$(grep VmRSS "/proc/$PID/status" 2>/dev/null | awk '{print $2}' || true)
        [ -z "$rss" ] && break
        [ -z "$first" ] && first=$rss
        last=$rss; samples=$((samples + 1))
        printf '%s\t%s\t%s\n' "$1" "$t" "$rss" >> /tmp/rm-long-samples.tsv
    done
    kill -9 "$PID" 2>/dev/null || true
    sleep 1
    loaded=$(grep -o 'Runtime Mods: [0-9]* loaded, [0-9]* failed' "$B/log.txt" | tail -n 1 || true)
    frames=$(grep -c 'host.frame' "$B/log.txt" || true)
    errs=$(grep -cE 'load error|disabled hooks|SIGSEGV|FATAL|conflict:' "$B/log.txt" || true)
    [ -z "$loaded" ] && loaded="(no mods loaded)"
    awk -v n="$1" -v f="$first" -v l="$last" -v s="$samples" -v fr="$frames" -v er="$errs" -v ld="$loaded" \
        'BEGIN { printf "%-10s loaded=[%s] samples=%d rss_first=%dMB rss_last=%dMB delta=%+dMB frames=%d errors/conflicts=%d\n", n, ld, s, f/1024, l/1024, (l-f)/1024, fr, er }'
}
rm -f /tmp/rm-long-samples.tsv
echo "duration=${DUR}s per mode (RSS sampled every 5s; ForgeBench loaded in both modes)"
run_mode forge-only 0
run_mode mods-8 1
rm -rf "$MODS" "$B/mods/ForgeBench"
