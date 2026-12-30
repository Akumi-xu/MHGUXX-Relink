# Optional Effekseer Vulkan backend

This is an experimental build of the Windows x64 host for trusted local Native Runtime Mods.
The normal build has no Effekseer dependency. The playback API is resolved by name and
leaves the existing `RmHostApi` layout unchanged. No effect pack, gameplay hook or
automatic effect replacement is installed.

## Build in UCRT64

Start with a working Windows build environment for Relink, plus CMake, Ninja, Git,
Python 3, GNU make, g++ and nm. Extract the official **EffekseerForCpp 1.80.8**
[release](https://github.com/effekseer/Effekseer/releases/tag/1808) outside this repository.
Use short paths without spaces in make variables. From the repository root, adjust the
first two paths to point at your SDK and a fresh directory for its static libraries.

```sh
sdk=../EffekseerForCpp1.80.8
libs=../efk-vulkan-1808
cmake -G Ninja -S "$sdk" -B "$libs" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_FLAGS="-include algorithm" \
  -DBUILD_VULKAN=ON -DBUILD_VULKAN_COMPILER=OFF -DBUILD_EXAMPLES=OFF \
  -DBUILD_DX11=OFF -DBUILD_DX12=OFF -DBUILD_GL=OFF -DBUILD_SHARED_LIBS=OFF
cmake --build "$libs" --target Effekseer EffekseerRendererCommon EffekseerRendererLLGI EffekseerRendererVulkan LLGI
make -j4 EFFEKSEER=1 EFK_SDK="$sdk" EFK_BUILD="$libs" effects-objects
make -j4 EFFEKSEER=1 EFK_SDK="$sdk" EFK_BUILD="$libs" build-efk/mhguxx-relink.exe
```

The optional build defaults to `obj-efk/` and `build-efk/`. Keep these separate from
`obj/` and `build/`, including when overriding the output directories. Rebuild in new
directories when changing the SDK or toolchain. The last command builds the host only.
The usual Relink requirements still apply to building the game library and running the game.
Omit `EFFEKSEER=1` to return to the regular build.

## Review and test

Run `make test-effects test-license-bundle` in the default configuration. The first target
tests the playback state machine without any game files, SDK or graphics device. It uses
a synthetic container, a test material validator and a simulated ready transition. It checks
bank ownership, camera time, pause, resume, tail, stop, client isolation and drain requests.
The second checks that the OHOS license mirror matches the repository notices.

The paired [SDK patch](../runtime/effects/sdk.patch) contains **local modifications** to
Effekseer and its bundled LLGI backend for MSAA coverage, GPU particle pool accounting and
fractional emission, sound requests, mip generation and descriptor reuse. The build helper
checks the input and output hashes in [sdk.json](../runtime/effects/sdk.json) and applies
the patch to scratch files. It never writes into the SDK. The replacement objects must be
linked before the original archives. The texture upload and descriptor fixes are specific
to these SDK sources. The SDK, compiled shaders, effect assets and binaries are not vendored.
See [THIRD_PARTY_NOTICES](../THIRD_PARTY_NOTICES) for the Effekseer MIT license, Vulkan
runtime notices and LLGI attribution.

## Who owns what

- The internal [scene interface](../runtime/effects/scene_effects.h) runs synchronously on
  the Vulkan render owner at the end of an eligible full-size scene pass. Attachment views,
  sources and the resolve callback may only be used during that call. Mods do not receive
  device, queue or image handles. A continuation loads the scene attachments and invalidates
  cached host drawing state when necessary.
- The effect graph requests background color for distortion and depth for soft particles.
  Only supported base images can supply copies. Under 4× MSAA the renderer resolves the
  requested planes and uses sample zero for depth. There is no automatic fallback for
  unsupported views. Regular depth testing uses the scene attachment.
- The render owner also polls retirement after submission, including in menus with no 3D
  scene. A bank remains live until its last GPU use completes. The final teardown hook runs
  only after a successful device idle wait.
- The native [playback declarations](../runtime/effects/api.h) are experimental. Look up
  the required `fxlab*` functions on the executable and disable the feature when they are
  absent. Owner handles distinguish cooperating clients inside one process. Use only trusted
  assets validated before import. SDK parsing and custom shaders are not sandboxed.

## Playback outline

1. A bank provider submits `F8Asset` entries with `fxlab8_bank`. Groups start at zero and
   each has one root `.efkefc`. Paths are relative to that group. Keep source materials
   paired with matching Vulkan caches. The bank copies inputs synchronously. Initial limits
   are eight groups, 256 files, 4 MiB per file and 16 MiB total.
2. Call `fxlab8_tick` with a valid camera during loading and priming. `age` is cumulative
   effect time in 60 Hz frames. Keep it constant while paused. Supply orthonormal forward/up,
   near and far distances and the projection scales. Wait for `F8_READY` before playing.
3. Use `fxlab8_play` and keep the nonzero instance ID. Use `fxlab8_edit` for movement,
   pause, resume, stopping emission or stopping playback. `fxlab30_transform` accepts an
   oriented pose. A mod provides its own transforms and trigger timing. Playback does not
   create an attack or a native game effect object.
4. Cooperating clients may request the versioned table with `fxlab21_get`, then open a
   client, bind ports and close the client before the bank provider requests release.
   A successful release request enters `F8_DRAIN`. Wait for `F8_EMPTY` before replacing
   the bank. `F8_FAIL` indicates a failed render-side operation.

The tested rendering scope is Windows x64, single-player SDR, 1× and 4× MSAA.
Other platforms, HDR output and multiplayer are outside this experiment. First load
and shader preparation can still cause a visible stall.
