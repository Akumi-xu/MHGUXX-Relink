#!/bin/sh
# CI entry point: mod tooling + LuaJIT/Lua 5.4 runtime-mod suites (+ optional valgrind leak summary).
# Local: ./scripts/ci.sh   (LEAK=1 to run the valgrind target too)
set -eu
cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
make test-rmod-sdk
make test-effects
make test-runtime-mod
make RM_LUA=lua54 test-runtime-mod
make test-mod-shaders
make test-touch-buttons
if [ "${LEAK:-0}" = 1 ]; then make leak-runtime-mod; fi
echo "ci: OK"
