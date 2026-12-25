// Read one rebuilt mono MCA and drive the production audren voice path without guest code, SDL or a device.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define G2H(off) (mca + (off))
static uint8_t *mca;
static size_t GUEST_SPACE;
#include <stdbool.h>
#include <pthread.h>
typedef void KEvent;
typedef void SDL_AudioStream;
typedef uint32_t SDL_AudioDeviceID;
#define LOG(...) ((void)0)
#define RM_AUDIO_REPLAY
#include "../runtime/services/audio.c"

static uint32_t field(size_t off) {
    uint32_t v;
    memcpy(&v, mca + off, sizeof v);
    return v;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *src = fopen(argv[1], "rb");
    if (!src || fseek(src, 0, SEEK_END)) return 2;
    long size = ftell(src);
    if (size < 0xd8 || size > 16 * 1024 * 1024) return 2;
    rewind(src);
    GUEST_SPACE = size;
    mca = malloc(size);
    if (!mca || fread(mca, 1, size, src) != (size_t)size) return 2;
    fclose(src);
    uint32_t bytes = field(8), n = field(0x60);
    if (!n || !bytes || field(0x64) != 48000 || bytes != (uint32_t)size - 0xd8 || bytes % 8 ||
        n > bytes / 8 * 14 || n <= (bytes / 8 - 1) * 14) return 2;
    Voice v = {.in_use=1, .is_new=1, .wb_count=1, .fmt=6, .chans=1, .rate=48000,
               .pitch=1, .volume=1, .ds_addr=0x18,
               .wb={{.addr=0xd8, .size=bytes, .end=n, .eos=1}}};
    for (int i = 1; i < WB_COUNT; i++) v.wb[i].sent = 1;
    ChanState state = {0};
    ChanRes res = {.used=1, .mix={1}, .prev={1}};
    float buf[240], sink[240 * 6], stereo[240 * 2];
    Mix mix = {.used=1, .volume=1, .bufs=1, .buf=buf};
    Renderer r = {.voices=1, .sample_rate=48000, .sample_count=240, .voice=&v, .chres=&res,
                  .chst=&state, .mix=&mix, .nmix=1, .sink_used=1, .sink_inputs=2, .sink_input={0,0}};
    FILE *dst = fopen(argv[2], "wbx");
    if (!dst) return 2;
    // At unity rate the mixer reads hist[i + 1]. Verify the delay and a silent frame after EOS.
    const uint32_t delay = HIST - 1;
    for (uint32_t t = 0; t < delay + n + 240; t += 240) {
        render_frame(&r, sink);
        to_device(sink, stereo, 240, 2);
        for (int i = 0; i < 240; i++) {
            float sample = stereo[2*i];
            if (sample != stereo[2*i + 1]) return 1;
            if (t + i < delay || t + i >= delay + n) {
                if (sample != 0) return 1;
                continue;
            }
            int16_t pcm = (int16_t)(sample * 32768.f);
            if (fwrite(&pcm, 2, 1, dst) != 1) return 1;
        }
    }
    free(mca);
    return fclose(dst) || state.consumed != 1 || state.valid[0];
}
