// SPDX-License-Identifier: MulanPSL-2.0
#include "precise_roll.h"
#include <inttypes.h>
#include <stdio.h>

static RmRollObserver observer;

static void success(const RmPreciseRoll *r, void *user) {
    (void)user;
    char msg[256];
    snprintf(msg, sizeof msg, "precise_roll start=%" PRIu64 " first=%" PRIu64
             " last=%" PRIu64 " end=%" PRIu64 " covered=%u attacks=%u area=%u",
             r->start, r->first, r->last, r->end, r->covered, r->count, r->area);
    observer.api->log(observer.api, 1, msg);
    for (unsigned i = 0; i < r->count; ++i) {
        const RmRollAttack *a = &r->attacks[i];
        snprintf(msg, sizeof msg, "source slot=%u species=%u set=%u rev=%u"
                 " channel=%u serial=%u reaction=%u samples=%u",
                 a->slot, a->species, a->set_id, a->revision, a->channel,
                 a->serial, a->reaction, a->samples);
        observer.api->log(observer.api, 1, msg);
    }
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    return rm_precise_roll_start(&observer, api, success, NULL);
}
