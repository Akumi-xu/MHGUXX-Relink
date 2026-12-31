// SPDX-License-Identifier: MulanPSL-2.0
#include <stdio.h>
#include "../../lib/arc_order.h"

static void inspect(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user; (void)event; (void)dt;
    static int done;
    const char *archive = "nativeNX/arc/village/v06/a00.arc";
    if (done || !api->romfs_exists(api, archive)) return;
    done = 1;
    const char *path = "stage\\v06\\v06a00\\v06a00-a01";
    RmArcLink link = {{path, 0x2749c8a8}, {path, 0x58a15856}};
    RmArcOrder result;
    if (rm_arc_check_romfs_v1(api, archive, 64*1024*1024, &link, 1, &result)) {
        api->log(api, 0, "Cannot read the stage ARC directory");
        return;
    }
    const char *states[] = {"early", "late", "missing", "ambiguous"};
    char line[128];
    snprintf(line, sizeof line, "MRL %d before MOD %d: %s", result.required,
             result.consumer, states[result.state]);
    api->log(api, 0, line);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || !RM_HOST_HAS_FIELD(api, romfs_exists) || !api->romfs_exists) return -1;
    int handle;
    return api->event_add(api, "host.frame", 0, inspect, NULL, &handle);
}
