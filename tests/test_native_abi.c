// Host-only guard for the Runtime Mods native ABI layout that external native mods hard-check.
// Anime Toon 10.0.0-beta.2 (external Win64 render mod) accepts RM_NATIVE_API_VERSION 13 or 17 and checks
// sizeof(RmHostApi) and the inserted v15/v16/v17 pointer positions; keeping these asserts makes an accidental
// field insertion/removal fail CI before it rejects such mods at load time.
#include <stddef.h>
#include <stdio.h>
#include "native_abi.h"

#if defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64)
_Static_assert(RM_V13_SIZE == 944, "v13 size");
_Static_assert(offsetof(RmHostApi, call_next) - 8 == 168, "v13 call_next");
_Static_assert(offsetof(RmHostApi, data_delete) - 40 == 560, "v13 data_delete");
_Static_assert(offsetof(RmHostApi, guest_scan) - 48 == 864, "v13 guest_scan");
_Static_assert(RM_NATIVE_API_VERSION == 17, "native ABI version expected by external mods");
_Static_assert(sizeof(RmHostApi) == 992, "v17 RmHostApi size (v13 944 + 6 pointers)");
_Static_assert(offsetof(RmHostApi, hit_context) == 168, "hit_context inserted before call_next");
_Static_assert(offsetof(RmHostApi, call_next) == 176, "call_next after hit_context");
_Static_assert(offsetof(RmHostApi, shared_set) == 568, "shared_* inserted before data_delete");
_Static_assert(offsetof(RmHostApi, data_delete) == 600, "data_delete after shared_*");
_Static_assert(offsetof(RmHostApi, guest_call_fp) == 904, "guest_call_fp inserted before guest_scan");
_Static_assert(offsetof(RmHostApi, guest_scan) == 912, "guest_scan after guest_call_fp");
#endif

int main(void) {
    RmHostApi src, view;
    // Distinct source bytes detect shifted fields throughout all four spans.
    for (size_t i = 0; i < sizeof src; ++i) ((unsigned char *)&src)[i] = (unsigned char)i;
    src.version = 17;
    src.size = 992;
    src.ctx = &src;
    rm_abi_view(&view, &src, &src, 17);
    if (memcmp(&src, &view, sizeof src) || !RM_HOST_HAS_FIELD(&view, last_error)) return 1;
    rm_abi_view(&view, &src, &view, 13);
    if (view.version != 13 || view.size != 944 || view.ctx != &view || RM_HOST_HAS_FIELD(&view, hit_context)) return 1;
    for (size_t i = 16; i < 944; ++i) {
        size_t offset = i < 168 ? 0 : i < 560 ? 8 : i < 864 ? 40 : 48;
        if (((unsigned char *)&view)[i] != ((unsigned char *)&src)[i + offset]) return 1;
    }
    printf("native-abi: v%d size=%zu hit_context=%zu call_next=%zu shared_set=%zu data_delete=%zu guest_call_fp=%zu guest_scan=%zu OK\n",
           RM_NATIVE_API_VERSION, sizeof(RmHostApi), offsetof(RmHostApi, hit_context), offsetof(RmHostApi, call_next),
           offsetof(RmHostApi, shared_set), offsetof(RmHostApi, data_delete), offsetof(RmHostApi, guest_call_fp),
           offsetof(RmHostApi, guest_scan));
    return 0;
}
