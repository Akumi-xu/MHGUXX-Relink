// Graphics Accelerate Kit frame generation (超帧, Vulkan interpolation mode): runtime/nvn/vulkan/ohos_framegen.c.
// HarmonyOS only, off by default ([Graphics] FrameGen / MHGU_FRAMEGEN=1). See ohos_framegen.c for details.
#pragma once

#ifdef MHGU_OHOS

#ifdef __cplusplus
extern "C" {
#endif

// One shot, from backend_init once the device exists: resolves libframegeneration.so. The context itself is
// created on the first frame that has the real colour buffer, the scene depth and the camera, configured
// once and activated (the official order). Safe to call unconditionally: nothing at all while the feature
// is off, so a build without MHGU_FRAMEGEN=1 behaves exactly as before.
void vk_framegen_probe(void);

// From backend_present (device.c) with the frame that would be shown. Returns the texture to show at this
// present - the kit's interpolated frame when generation is running, or t itself otherwise - and owns its
// own pacing and kit dispatches. Inactive (returns t) until the probe succeeded and the frame inputs
// (depth, camera) are available.
NvnTexture *vk_framegen_present(NvnTexture *t);

// From device.c's frame_end, BETWEEN the game's submit and the game's present: shows the kit's predicted
// frame as its own present (own acquire, draw, submit, present). The official frame loop shows the predicted
// frame first and the real frame second. No-op unless the kit produced a predicted frame for this frame.
void vk_framegen_predicted_present(void);

// vi.c's frame-rate write (runtime/hle/vi.c): 1 while the generated frame is being shown - the caller then
// halves the game's render rate (two presents land one per vsync) and keeps the display rate hint at the
// full rate. 0 on any other frame: full render rate, one present.
int vk_framegen_pacing(void);

// True when frame generation's second present is asked for (MHGU_FRAMEGEN=1 and MHGU_FRAMEGEN_PRESENT=1).
// device.c's present_mode() then forces FIFO: MAILBOX does not keep the order of the two presents one game
// frame makes (the display keeps only the newest, so real/generated alternate being dropped -> flicker, seen
// on device in final5). FIFO shows them in queue order, one per vsync - exactly the 30 rendered + 30
// generated cadence vi.c's vk_framegen_pacing() sets up.
int vk_framegen_wants_fifo(void);

// The two env gates framegen.c reads (MHGU_FRAMEGEN / MHGU_FRAMEGEN_PRESENT=1). Exposed for device.c and
// for framegen.c's own per-frame checks - all live getenv reads, never cached (the OHOS app process's
// first backend_init can run before the launcher's beginPlay setenv).
int vk_framegen_wants_fg(void);

// From device.c's backend_present, after the frame's draws and vk_ms_resolve (the colour buffer is final) and
// before the window pass that shows the real frame: records the depth resample and the kit's dispatch into
// the MAIN command buffer, so they ride the game's own submit.
void vk_framegen_record(VkCommandBuffer cb, TexBackend *b);
int vk_framegen_wants_present(void);

// The predicted frames that have reached the screen so far (0 while frame generation is off). The overlay's
// FPS readout adds them to the game's own presents: the screen shows real + predicted frames.
uint64_t vk_framegen_presented(void);
// The frames that actually reached the screen (real presents + predicted presents); the overlay's FPS
// readout is the delta of this counter per second.
uint64_t vk_framegen_shown(void);

#ifdef __cplusplus
}
#endif

#endif  // MHGU_OHOS
