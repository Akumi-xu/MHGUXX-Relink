// Offline travel example. Install with the private archives made by make_terrace.py.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdatomic.h>
#include <string.h>
#include "mod_native.h"
#include "mod_native_content.h"
#include "mod_native_lookup.h"

static RmNativeTownQueryV1 query;
static RmNativeTownRequestV1 request;
static atomic_uint action;
static const char manifest[] =
    "{\"towns\":[{\"key\":\"terrace\",\"name\":\"Azure Terrace\",\"carrier\":1}]}";

static uint32_t find_terrace(const RmHostApi *api) {
    RmTownV1 town = {.size = sizeof town};
    for (uint32_t i = 1; !query(api, i, &town); ++i)
        if (!strcmp(town.key, "relink-town-demo/terrace")) return town.slot;
    return 0;
}

static void travel(const RmHostApi *api, void *user) {
    (void)api;
    atomic_store(&action, 1 + (unsigned)(uintptr_t)user);
}

static void where(const RmHostApi *api, void *user) {
    (void)api;
    (void)user;
    atomic_store(&action, UINT32_MAX);
}

// A settings action can run while simulation is paused. Resolve on the game thread.
static void on_frame(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user;
    (void)event;
    (void)dt;
    unsigned cmd = atomic_exchange(&action, 0);
    if (!cmd) return;
    if (cmd == UINT32_MAX) {
        RmTownV1 town = {.size = sizeof town};
        if (query(api, 0, &town)) api->log(api, 0, "No walkable village.");
        else api->log(api, 0, town.slot ? town.key : "Retail village");
        return;
    }
    uint32_t retail = cmd - 1;
    uint32_t slot = retail ? 0 : find_terrace(api);
    if ((!retail && !slot) || request(api, slot, retail))
        api->log(api, 0, "Travel unavailable. Stand outdoors in an offline village and pick a different destination.");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || !RM_HOST_HAS_FIELD(api, asset_free)) return -1;
    RmNativeRegisterContentFn submit = (RmNativeRegisterContentFn)
        rm_native_lookup(api, "rm_native_register_content_v1");
    query = (RmNativeTownQueryV1)rm_native_lookup(api, "rm_native_town_query_v1");
    request = (RmNativeTownRequestV1)rm_native_lookup(api, "rm_native_town_request_v1");
    if (!submit || !query || !request || submit(api, manifest, sizeof manifest - 1)) return -1;
    const char *page = "mods";
    const char *help = "Use outdoors in an offline village, then close the menu.";
    if (api->setting_action(api, "terrace", page, "Azure Terrace", help, travel, NULL) < 0 ||
        api->setting_action(api, "bherna", page, "Bherna Village", help, travel, (void *)(uintptr_t)1) < 0 ||
        api->setting_action(api, "ranch", page, "Palico Ranch", help, travel, (void *)(uintptr_t)5) < 0 ||
        api->setting_action(api, "where", page, "Log location", "Print the current town key.", where, NULL) < 0)
        return -1;
    int handle;
    return api->event_add(api, "host.frame", 0, on_frame, NULL, &handle);
}
