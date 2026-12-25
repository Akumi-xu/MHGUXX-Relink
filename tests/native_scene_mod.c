// A real native consumer. Stack data must remain usable after frame() returns.
#include "mod_native.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static RmSceneSubmitFnV1 submit;

static void frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)name;
    (void)dt;
    RmSceneVertexV1 v[3] = {
        {{-.1f, -.1f, .5f, 1}, {0, 0}, 0x00ffffffu},
        {{ .1f, -.1f, .5f, 1}, {1, 0}, 0xffffff00u},
        {{   0,  .1f, .5f, 1}, {0, 1}, 0xffffffffu}};
    RmSceneBatchV1 b = {sizeof b, RM_SCENE_VERSION_V1, RM_SCENE_ADDITIVE_V1, 3, v};
    RmHostApi impostor = *api;
    if (submit(&impostor, &b) >= 0 || submit(api, NULL) >= 0) return;
    int rc = submit(api, &b);
    v[0].rgba = 0;
    api->notify(api, "scene", rc == 0 ? "accepted" : "rejected");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
#ifdef _WIN32
    submit = (RmSceneSubmitFnV1)GetProcAddress(GetModuleHandleW(NULL), "rm_native_scene_submit_v1");
#else
    submit = (RmSceneSubmitFnV1)dlsym(RTLD_DEFAULT, "rm_native_scene_submit_v1");
#endif
    if (!submit || api->version != 17 || api->size != sizeof *api) return -1;
    int h;
    return api->event_add(api, "host.frame", 0, frame, NULL, &h);
}
