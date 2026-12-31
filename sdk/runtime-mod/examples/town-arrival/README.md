# Offline custom town arrivals

Include [town_arrival.h](../../lib/town_arrival.h) in a GU 1.4.0 Native v17 mod. Resolve `rm_native_town_query_v1` once. Keep a zero-initialized `RmArrivalState` per full town key and call `rm_town_arrival_v1(api, query, &state, &pose)` from host.frame from startup.

The first matching walkable outdoor frame in each slot and generation applies one pose. It returns 1 on success, 0 when inactive or already processed, and −1 on invalid input or a failed edit. A failed edit consumes this arrival to avoid repeated writes. The helper checks the current full key, rejects stock slots and skips network play. Start it before travel. Enabling it in an already occupied slot applies the pose there.

- Use world XYZ on walkable ground. GU still adjusts position for terrain and nearby obstacles. Yaw uses 65536 units per turn and changes both current and target facing.
- Choose a zero-based camera row covering that location. Supply the field of view in degrees (20–100) plus the eye and target vectors for that row. GU still selects camera regions.
- Use a private village archive. The camera row stays changed while resident. A full reload of the stock carrier restores the stock camera. No archive or save writes.

This depends on the Relink resource table, the GU 1.4.0 player layout and supported village camera rows. It is a one-shot placement on arrival. It does not alter the pre-load spawn table or quest starts.

## Example

Install [Azure Terrace](../town/README.md) and build from the repository root on Windows.

```sh
d=sdk/runtime-mod/examples/town-arrival
clang -std=c11 -Iruntime "$d/test.c" -o test-arrival.exe
./test-arrival.exe
clang -std=c11 -O2 -shared -Iruntime "$d/main.c" -o "$d/example.dll"
```

Copy mod.ini and example.dll to `runtime_mods/town-arrival/` and enable it. Visit Azure Terrace, walk away, return to Bherna and re-enter. The example applies a quarter-turn heading and a 43° field of view to row 0 once per visit. Only the custom slot should log an arrival.
