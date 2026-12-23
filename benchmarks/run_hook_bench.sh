#!/bin/sh
# Real-game hook-latency benchmark: RM (Lua/native/WASM Fast-JIT/AOT) vs Forge (plugin_hook.nro) at the same point
# (game.reaction.rank), measured from an identical native harness calling api->guest_call in a loop.
# Needs: built game (build/mhguxx-relink + data), a C compiler, clang wasm32, wamrc (.work/phase0/wamrc/wamrc) and
# the Forge hook fixture (.work/phase0/forge-bench/hookbench.nro; see poc/forge-bench/).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
B="$ROOT/build"; MODS="$B/runtime_mods"; BENCH="$ROOT/benchmarks"
WAMRC=${WAMRC:-"$ROOT/../.work/phase0/wamrc/wamrc"}
HBNRO=${HBNRO:-"$ROOT/../.work/phase0/forge-bench/hookbench.nro"}
N=${RM_BENCH_N:-1000000}
[ -x "$B/mhguxx-relink" ] || { echo "build/mhguxx-relink missing (run make)"; exit 2; }
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
cc -O2 -fPIC -shared -I"$ROOT/runtime" "$BENCH/native_bench/bench.c" -o "$TMP/rm-bench.so"
clang --target=wasm32 -O2 -nostdlib -I"$ROOT/sdk/runtime-mod/wasm" -Wl,--no-entry -Wl,--export=rmod_init -Wl,--export=on_rank \
      "$BENCH/wasm_hook/main.c" -o "$TMP/bench-wasm.wasm"
AOT=0
if [ -x "$WAMRC" ]; then "$WAMRC" -o "$TMP/bench-wasm.aot" "$TMP/bench-wasm.wasm" >/dev/null 2>&1 && AOT=1; fi

prepare() {  # prepare ENABLED_LINES  FORGE(0|1)  AOT(0|1)
    rm -rf "$MODS" "$B/mods/HookBench"
    mkdir -p "$MODS/rm-bench"
    cp "$TMP/rm-bench.so" "$MODS/rm-bench/rm-bench.so"
    printf '[mod]\nid = rm-bench\nname = RM Hook Bench\nversion = 1.0.0\nkind = native\nnative = rm-bench.so\napi = 1\ngame = 1.4.0\n' > "$MODS/rm-bench/mod.ini"
    printf '%s\n' "$1" | while IFS= read -r line; do [ -n "$line" ] && printf '%s\n' "$line"; done > "$MODS/enabled.txt"
    printf '%s' "$1" > "$MODS/enabled.txt"
    if [ "$2" = 1 ]; then
        mkdir -p "$B/mods/HookBench/romfs/nativeNX/plugins"
        cp "$HBNRO" "$B/mods/HookBench/romfs/nativeNX/plugins/hookbench.nro"
    fi
    if [ "$3" = 1 ]; then
        mkdir -p "$MODS/bench-wasm"
        cp "$TMP/bench-wasm.wasm" "$MODS/bench-wasm/"
        printf '[mod]\nid = bench-wasm\nname = WASM Hook Bench\nversion = 1.0.0\nkind = wasm\nwasm = bench-wasm.wasm\napi = 1\ngame = 1.4.0\n' > "$MODS/bench-wasm/mod.ini"
    fi
    if [ "$3" = 2 ]; then
        mkdir -p "$MODS/bench-wasm"
        cp "$TMP/bench-wasm.wasm" "$TMP/bench-wasm.aot" "$MODS/bench-wasm/"
        printf '[mod]\nid = bench-wasm\nname = WASM Hook Bench\nversion = 1.0.0\nkind = wasm\nwasm = bench-wasm.wasm\naot_x86_64 = bench-wasm.aot\napi = 1\ngame = 1.4.0\n' > "$MODS/bench-wasm/mod.ini"
    fi
    mkdir -p "$MODS/bench-lua"
    cp "$BENCH/lua_hook/main.lua" "$MODS/bench-lua/main.lua"
    printf '[mod]\nid = bench-lua\nname = Lua Hook Bench\nversion = 1.0.0\nkind = lua\nlua = main.lua\napi = 1\ngame = 1.4.0\n' > "$MODS/bench-lua/mod.ini"
}

run_one() {  # NAME  ENABLED  FORGE  AOT  RM_NATIVE
    prepare "$2" "$3" "$4"
    : > "$B/log.txt"
    ( cd "$B" && RM_BENCH_TAG="$1" RM_BENCH_N="$N" RM_BENCH_RM_NATIVE="$5" timeout -s KILL 12s ./mhguxx-relink >/dev/null 2>&1 || true )
    line=$(grep -E '\[rm:rm-bench\] bench ' "$B/log.txt" | tail -n 1 | sed 's/.*bench //')
    printf '%-18s %s\n' "$1" "${line:-FAILED}"
}

echo "N=$N (guest_call loop from a native game.update hook; ns/call includes guest_call + harness)"
run_one base            "rm-bench"                                  0 0 0
if [ -f "$HBNRO" ]; then run_one forge           "rm-bench"                                  1 0 0; fi
run_one rm-lua          "rm-bench
bench-lua"    0 0 0
run_one rm-native       "rm-bench"                                  0 0 1
run_one rm-wasm-fastjit "rm-bench
bench-wasm"   0 1 0
if [ "$AOT" = 1 ]; then run_one rm-wasm-aot     "rm-bench
bench-wasm"   0 2 0; fi
if [ -f "$HBNRO" ]; then
    run_one forge+rm-lua    "rm-bench
bench-lua" 1 0 0
    run_one forge+rm-native "rm-bench"                                  1 0 1
fi
rm -rf "$MODS" "$B/mods/HookBench"
