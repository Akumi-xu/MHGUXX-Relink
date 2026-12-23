// WASM test: managed data patch from guest (headless test maps 0x10000030 on a fake guest page).
#include "rmod_wasm.h"
RM_EXPORT("rmod_init") int rmod_init(void) {
    unsigned char b = 0x5A;
    int h = rm_patch_add(0x10000030, &b, 1, RM_STR("wasm-patch"));
    return h >= 1 ? 0 : 1;
}
