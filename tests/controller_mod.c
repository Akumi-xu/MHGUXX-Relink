// Build the same RM client twice, with independent state and host identity.
#include "mod_native_content.h"
static unsigned frames, draws, registered;
static const char batch[] = "{\"resources\":[{\"kind\":\"arc\",\"path\":\"fixture\"}]}";
static RmCatalogV1 row = {.size = sizeof row, .op = RM_CONTENT_CLAIM, .id = 22, .kind = "custom"};
static RmMonsterOpV1 probe = {.size=sizeof probe, .version=1, .op=RM_MOP_PROGRAM, .slot=2,
                               .args={0xffffffffu}, .values={-1.25f}};
static RmMonsterOpV1 material = {.size=sizeof material, .version=1, .op=RM_MOP_MATERIAL, .slot=3};
static int reply(RmMonsterHookV1 *e) {
    if (e->size != sizeof *e) return 0;
    if (e->event == RM_HOOK_BATCH_RESULT && e->args[0] == 3)
        registered = !e->species && e->args[1] == 1 && !e->args[2] && e->args[3] == 1;
    if (e->event == RM_HOOK_DRIVE && (material.result[0] != 77 || probe.result[0] != 0x87654321 || probe.data[1] != 0.125f)) return 0;
    if (e->event >= RM_HOOK_HUNTER_HIT) {
        e->result[0] = e->event;
        e->result[1] = e->args[0];
        e->result[2] = e->args[3];
        return 1;
    }
    if (!registered || e->event != RM_HOOK_REQUEST || e->args[2] != 42) return 0;
    e->result[0] = frames;
    e->result[1] = draws;
    e->result[2] = e->species;
    e->species = 0;
    return 1;
}
#ifdef __wasm__
#include "rmod_wasm.h"
static RmMonsterHookV1 msg;
RM_EXPORT("rmod_update_v1") void tick(float dt) { frames += dt == .25f; }
RM_EXPORT("rmod_hud_v1") void draw(float w, float h, int menu) {
    if (w == 960 && h == 540 && menu && !rm_hud_rect(1, 2, 3, 4, 0x55667788, 2)) draws++;
}
RM_EXPORT("rmod_monster_hook_v1") int handle(RmMonsterHookV1 *e) {
    if (e->event == RM_HOOK_DRIVE && (rm_monster_op_v1(&probe, "{}", 2) ||
        rm_monster_op_v1(&material, "glow", 4) ||
        rm_monster_op_v1((void *)1, 0, 0) != -1 || rm_monster_op_v1(&probe, (void *)-1, 2) != -1)) return 0;
    e->result[3] = 3;
    return e == &msg && reply(e);
}
RM_EXPORT("rmod_init") int rmod_init(void) {
    if (rm_monster_op_v1(&probe, 0, 0) != -1) return -1;
    if (rm_catalog_v1(&row) != -1) return -1; // Native already owns 22.
    row.op = RM_CONTENT_ALLOC;
    row.first = 22;
    row.last = 24;
    if (rm_catalog_v1(&row) || row.id != 24) return -1; // Lua owns 23.
    if (rm_register_controller_v1(4, 0) != -1 || rm_register_controller_v1(8, &msg) != -1 ||
        rm_register_controller_v1(7, &msg) || rm_register_controller_v1(1, 0) != -1) return -1;
    return rm_register_content(batch, sizeof batch - 1);
}
#else
#include "mod_native.h"
#include "mod_native_lookup.h"
#include <string.h>
// Copy only the host view actually passed (v17 = 992 B, v18 = 1016 B); never read past api->size.
static RmHostApi copy_api_view(const RmHostApi *api) {
    RmHostApi copy;
    memset(&copy, 0, sizeof copy);
    size_t n = api && api->size < sizeof copy ? (size_t)api->size : sizeof copy;
    if (api && n) memcpy(&copy, api, n);
    return copy;
}
static void tick(const RmHostApi *api, void *user, float dt) { frames += api == user && dt == .25f; }
static void draw(const RmHostApi *api, void *user, const RmHudFrame *f) {
    if (api == user && f->width == 960 && f->height == 540 && f->menu_open) {
        f->rect(1, 2, 3, 4, 0x55667788, 2);
        draws++;
    }
}
static int handle(const RmHostApi *api, void *user, RmMonsterHookV1 *e) {
    if (e->event == RM_HOOK_DRIVE) {
        RmNativeMonsterOpV1 op = (RmNativeMonsterOpV1)rm_native_lookup(api, "rm_native_monster_op_v1");
        RmHostApi copy = copy_api_view(api);
        if (!op || !op(&copy, &probe, "{}", 2) || op(api, &probe, "{}", 2)) return 0;
        if (op(api, &material, "glow", 4)) return 0;
        probe.version = 2;
        if (!op(api, &probe, NULL, 0)) return 0;
        probe.version = 1;
    }
    e->result[3] = 1;
    return api == user && reply(e);
}
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    RmNativeRegisterControllerV1 reg = (RmNativeRegisterControllerV1)rm_native_lookup(api, "rm_native_register_controller_v1");
    RmNativeRegisterContentFn send = (RmNativeRegisterContentFn)rm_native_lookup(api, "rm_native_register_content_v1");
    RmNativeCatalogFnV1 catalog = (RmNativeCatalogFnV1)rm_native_lookup(api, "rm_native_catalog_v1");
    if (!catalog || catalog(api, &row)) return -1;
    RmControllerV1 spec = {sizeof spec, 2, (void *)api, tick, draw, handle};
    if (!reg || !send || reg(api, &spec) != -1) return -1;
    spec.version = 1;
    RmHostApi copy = copy_api_view(api);
    if (reg(&copy, &spec) != -1 || reg(api, &spec) || reg(api, &spec) != -1) return -1;
    return send(api, batch, sizeof batch - 1);
}
#endif
