# Native stage services for GU 1.4.0

Build a Native v17 mod with the runtime include directory. Include [rmod_stage.h](../../rmod_stage.h) and resolve the functions once in `rmod_init`. Each field is optional on older clients. The sample needs all four. The host API table stays at v17.

```c
RmodStageV1 stage = rmod_stage_v1(api);
if (stage.translate) {
    RmStageGeometry geometry = {{mod, mod_size}, {floor, floor_size}, {wall, wall_size}};
    const float offset[3] = {0, -24, 0};
    int rc = stage.translate(&geometry, offset);
    if (rc == 0) publish_stage(&geometry);
}
```

Here `publish_stage` stands for your own packer. The client retains no pointers. [main.c](main.c) previews the result in memory and releases it without writing any files.

| SDK member | Optional client export | When to call |
|---|---|---|
| `translate` | `rm_native_stage_translate_v1` | Before packaging the resources |
| `check_arc` | `rm_native_arc_check_v1` | Once the target archive is mounted |
| `scene_key` | `rm_native_scene_key_v1` | On demand in a stable offline scene |
| `arrive` | `rm_native_town_arrival_v1` | Every frame from before travel |

Use your mod's own API pointer from the game thread in `host.frame` for the last three calls. A negative result signals an invalid request, unavailable service or failed operation.

## Translate a rigid stage

Pass three separate writable decoded buffers in model, ground, wall order. Supply a matched set in one coordinate system. The client checks the supported layouts and finite translated coordinates before moving any of the three. It returns 0 on success or −1 with all three unchanged on rejection.

- Rigid MOD D4 with 24-byte vertices (format `0x207d603b`), a single stream and one envelope per mesh.
- Ground and wall SBCs with signature `0x781aca20`, one part, a single BVHC node and a grco grid.

The translation covers vertices, model and mesh bounds, collision bounds, acceleration bounds and grid origins. Other resources, including spawn points, cameras and animated objects, stay in place. This operation neither validates every index nor checks that the three files came from the same map. Package the result and mount it before entering the area. It cannot change an already loaded floor.

## Run the example

1. Build from the repository root on Windows with `clang -std=c11 -O2 -shared -Iruntime sdk/runtime-mod/examples/stage-native/main.c -o example.dll`. Place it beside `mod.ini` in a test mod. Optional input files are `assets/stage.mod`, `assets/ground.sbc` and `assets/wall.sbc`.
2. Start offline. The sample reports [material and model order](../arc-order/) in the mounted v06 ARC. A successful call returns 0 even for missing, late or ambiguous dependencies. Inspect each result.
3. With the matching v06 [scene track](../scene-tracks/) loaded, use **Toggle turn** in F1. A key read or conditional write returns 0. A stale expected value returns 1 and reports the current value without writing.
4. Enter the [demo terrace](../town/) to exercise [arrival](../town-arrival/). Keep one zero-initialized state per full town key. The client queries the active town. It returns 1 after applying the pose and 0 while inactive or already processed. A failed write consumes this visit.

Run the standalone checks from the repository root with `clang -std=c11 -Iruntime sdk/runtime-mod/examples/stage-native/test.c -o stage-test.exe` and `./stage-test.exe`. The three linked examples retain their standalone tests and source-compatible helpers.
