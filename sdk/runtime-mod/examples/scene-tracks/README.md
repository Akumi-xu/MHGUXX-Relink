# Live scene animation keys

[scene_tracks.h](../../lib/scene_tracks.h) exposes `rm_scene_key_v1` to Native v17 mods on GU 1.4.0. Use it on the game thread while your offline scene is loaded and stable.

```c
RmSceneKey key = {"stage\\v06\\v06a00\\sdl\\v06a00-a02", "rotor", RM_SCENE_ANGLE, 1};
RmSceneVector before, after, observed;
if (rm_scene_key_v1(api, &key, &before, NULL, NULL) == 0) {
    after = before;
    after.z *= 2;
    int rc = rm_scene_key_v1(api, &key, &observed, &before, &after);
    if (rc != 0) api->log(api, 0, "Turn unchanged");
}
```

The caller supplies the exact internal scheduler path, unique object name, track and zero-based key index. Supported tracks are direct vector keys on SDL v22 objects, `mPos` in world units or `mAngle` in radians. Each call resolves the current resource. The fourth lane, timing and file on disk stay intact.

Pass two null pointers to read. For a write, supply the exact previous XYZ and the desired XYZ. Zero indicates success. A return of 1 gives the observed value after a comparison mismatch. A negative return indicates an unavailable or unsupported target, invalid input or host failure. Use distinct storage for output and inputs. This checks for intervening edits on the game thread without locking other threads.

Use once per change. Avoid scene transitions. Edits last as long as that resource remains resident and affect every instance using that track. To undo, compare against your replacement and supply the saved original. GU decides when to sample the next key. A position change leaves collision unchanged.

## Example

Build from the repo root in a Windows C11 shell.

```sh
d=sdk/runtime-mod/examples/scene-tracks
clang -std=c11 -Iruntime "$d/test.c" -o test-tracks.exe
./test-tracks.exe
clang -std=c11 -O2 -shared -Iruntime "$d/main.c" -o "$d/example.dll"
```

Install the DLL and mod.ini under `runtime_mods/scene-tracks/`. The sample targets a custom two-key rotor named `KazagurumaRed01` with a single full turn. Adapt the path and name to your own stage. Choose Toggle turn in mod settings and resume. Each request alternates the final Z angle between the initial value and one turn above it. A missing target is logged. No scene assets are included.
