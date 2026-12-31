# ARC dependency order for Native mods

Use [arc_order.h](../../lib/arc_order.h) to check dependencies in the mounted GU 1.4.0 archive after RomFS startup. Each edge pairs two internal paths with their 32-bit resource types. Paths match exactly, including case and backslashes. A model and material may share a path.

- `rm_arc_check_romfs_v1(api, archive, limit, links, count, results)` reads the current RomFS overlay once and releases it before returning. Run on demand on the game thread. The host caps reads at 64 MiB.
- `rm_arc_order_v1(bytes, size, links, count, results)` accepts a caller-owned ARC v17 buffer. Supply one output per edge. Cost scales with directory size times edge count.
- Return 0 means the check ran. Each endpoint gives a zero-based directory index, −1 for missing or −2 for duplicates. State is EARLY, LATE, MISSING or AMBIGUOUS, with ambiguity taking precedence. A bad request, malformed directory or read error returns −1 without writing results.

The caller declares which resources must precede others. Cross-archive dependencies, payload integrity and actual renderer readiness are outside this check. No resources are reordered or written.

## Windows example

From the repository root with a C11 compiler, run

```sh
d=sdk/runtime-mod/examples/arc-order
clang -std=c11 -Iruntime "$d/test.c" -o test-order.exe
./test-order.exe
clang -std=c11 -O2 -shared -Iruntime "$d/main.c" -o "$d/example.dll"
```

Copy only `mod.ini` and `example.dll` into `runtime_mods/arc-order/` and enable the example. It logs the order of one material and model in the village archive once per launch. An unmodified GU 1.4.0 archive gave `MRL 70 before MOD 71: early`. Overlays can change those indices.
