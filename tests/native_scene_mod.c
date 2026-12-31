// A real native consumer. Stack data must remain usable after frame() returns.
#include "mod_native.h"
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static RmSceneSubmitFnV1 submit;
static RmSceneAtlasFnV1 atlas;
static int loaded;

// Copy only the host view actually passed (v17 = 992 B, v18 = 1016 B); never read past api->size.
static RmHostApi copy_api_view(const RmHostApi *api) {
    RmHostApi copy;
    memset(&copy, 0, sizeof copy);
    size_t n = api && api->size < sizeof copy ? (size_t)api->size : sizeof copy;
    if (api && n) memcpy(&copy, api, n);
    return copy;
}

static void frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)name;
    (void)dt;
    RmSceneVertexV1 v[3] = {
        {{-.1f, -.1f, .5f, 1}, {0, 0}, 0x00ffffffu},
        {{ .1f, -.1f, .5f, 1}, {1, 0}, 0xffffff00u},
        {{   0,  .1f, .5f, 1}, {0, 1}, 0xffffffffu}};
    RmSceneBatchV1 b = {sizeof b, RM_SCENE_VERSION_V1, RM_SCENE_ADDITIVE_V1, 3, v};
    RmHostApi impostor = copy_api_view(api);
    if (submit(&impostor, &b) >= 0 || submit(api, NULL) >= 0) return;
    int rc = submit(api, &b);
    if (!rc) {
        uint8_t pixel[4] = {21, 64, 128, 255};
        RmSceneAtlasV1 a = {sizeof a, RM_SCENE_VERSION_V1, 1, 1, sizeof pixel, pixel};
        if (atlas(&impostor, &a) >= 0) return;
        if (!loaded && atlas(api, &a) < 0) return;
        loaded = 1;
        if (atlas(api, &a) >= 0) return;
        pixel[0] = 0;
        b.flags |= RM_SCENE_TEXTURED_V1;
        if (submit(api, &b) < 0) return;
    }
    v[0].rgba = 0;
    api->notify(api, "scene", rc == 0 ? "accepted" : "rejected");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
#ifdef _WIN32
    atlas = (RmSceneAtlasFnV1)GetProcAddress(GetModuleHandleW(NULL), "rm_native_scene_atlas_v1");
    submit = (RmSceneSubmitFnV1)GetProcAddress(GetModuleHandleW(NULL), "rm_native_scene_submit_v1");
#else
    atlas = (RmSceneAtlasFnV1)dlsym(RTLD_DEFAULT, "rm_native_scene_atlas_v1");
    submit = (RmSceneSubmitFnV1)dlsym(RTLD_DEFAULT, "rm_native_scene_submit_v1");
#endif
    loaded = 0;
    // Declared native_abi_min=17 -> v17 view (992); accept v18 (1016) too (v17 prefix only).
    if (!atlas || !submit || !((api->version == 17 && api->size == RM_NATIVE_ABI_V17_SIZE) ||
                               (api->version == 18 && api->size == sizeof(RmHostApi)))) return -1;
    int h;
    return api->event_add(api, "host.frame", 0, frame, NULL, &h);
}
