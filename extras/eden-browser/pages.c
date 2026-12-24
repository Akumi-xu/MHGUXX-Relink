#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "pages.h"
#include "bridge.h"

// GU 1.4.0. Never extend the fixed indices at sNetwork+0x5bc in place.
// Extra rows live in guest memory, including the object used by Connect.
enum {
    FILTER = 0x430010, SEARCH = 0x430d6c, JOIN = 0x431020,
    COUNT = 0x4319dc, HUB_COUNT = 0x431abc, IS_HUB = 0x431b28,
    HUB_INDEX = 0x431b84, ROW = 0x431c08,
    RESULTS = 0xda84f0, INIT_NETWORK = 0x155287c, LOAD_NETWORK = 0x1552e74,
    ROW_SIZE = 0x21c, NETWORK_SIZE = 0xb58, INFO_SIZE = 0x480,
    MAX_FOUND = 128, NATIVE_HUBS = 18
};
static uint32_t owner, records[MAX_FOUND];
static int native_count, extra_count;

static uint32_t read32(const RmHostApi *api, uint32_t address) {
    uint32_t value = 0;
    api->guest_read_bytes(api,address,&value,sizeof value);
    return value;
}

static uint16_t word(const uint8_t *data) {
    return data[0] | (data[1] << 8);
}

static void put32(uint8_t *row, int offset, uint32_t value) {
    memcpy(row+offset,&value,sizeof value);
}

// Same local hub restrictions as 0x430010 (hunter rank and search target).
static bool matches(const RmHostApi *api, const uint8_t *payload, const uint8_t *filter) {
    if (!filter[7] && word(payload+0xa4) != 0xffff) return false;
    if (!payload[0x43] || (filter[0x11] & 2)) return true;
    uint32_t player = 0, manager = read32(api,read32(api,0x430128+0x1608c58));
    if (!manager || api->guest_call(api,0x475a30,&manager,1,&player)) return false;
    if (!player) return true;
    uint16_t rank = (uint16_t)read32(api,player+0x554);
    return rank >= word(payload+0x3c) && rank <= word(payload+0x3e);
}

static bool append_room(const RmHostApi *api, const uint8_t *info, uint32_t template_row) {
    uint32_t *slot = &records[extra_count];
    if (!*slot) {
        *slot = api->guest_alloc(api,NETWORK_SIZE+0x220+0x488);
        if (!*slot) return false;
    }
    uint32_t row = *slot, object = row+0x220;
    // Use GU's network constructor and advertise decoder. The source is
    // staged after the network object with its 8-byte header.
    uint32_t args[] = {object,0,object+NETWORK_SIZE};
    if (api->guest_call(api,INIT_NETWORK,args,1,NULL) ||
        api->guest_write_bytes(api,args[2]+8,info,INFO_SIZE) ||
        api->guest_call(api,LOAD_NETWORK,args,3,NULL) ||
        read32(api,object+0xb50) != 0xb4 || !read32(api,object+0xb54)) return false;
    uint8_t record[ROW_SIZE];
    if (api->guest_read_bytes(api,template_row,record,sizeof record)) return false;
    const uint8_t *adv = info+0x26c;
    memcpy(record+0x50,adv+0x1c,0xac);
    put32(record,0x154,info[0x67]);
    put32(record,0x158,info[0x66]);
    put32(record,0x164,info[0x67]);
    put32(record,0x168,info[0x66]);
    put32(record,0x178,object);
    memset(record+0x184,0,32);
    memcpy(record+0x184,info+0x74,31);
    put32(record,0x1d0,row+0x1dc);
    for (int i=0;i<8;i++) record[0x200+i] = adv[0x1b-i];
    if (api->guest_write_bytes(api,row,record,sizeof record)) return false;
    extra_count++;
    return true;
}

static void clear_pages(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t request;
    if (api->call_arg(api,call,1,&request) || !request || read32(api,request+0xc)) return;
    owner = 0;
    extra_count = 0;
}

static void extend(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    owner = 0;
    extra_count = 0;
    uint32_t net, options, hunters, results = 0;
    int given;
    int count = scan_size(&given);
    if (count > MAX_FOUND) count = MAX_FOUND;  // host capacity may grow; userspace record slots are 128
    if (count <= NATIVE_HUBS || api->call_arg(api,call,0,&net) ||
        api->call_arg(api,call,1,&options) || api->call_arg(api,call,2,&hunters) || hunters ||
        api->guest_call(api,RESULTS,&net,1,&results) || !results) return;
    int rows = (int)read32(api,results+4);
    uint8_t filter[0x12];
    if (rows < 1 || rows > 24 || api->guest_read_bytes(api,options,filter,sizeof filter)) return;
    int hubs = 0;
    uint32_t sample = 0;
    uint8_t seen[NATIVE_HUBS][0xa8];
    for (int i=0;i<rows;i++) {
        uint32_t row = results+8+i*ROW_SIZE;
        if (read32(api,row+0x50) != 1) continue;
        if (hubs == NATIVE_HUBS || api->guest_read_bytes(api,row+0x50,seen[hubs],0xa8)) return;
        sample = row;
        hubs++;
    }
    if (!sample || (hubs < NATIVE_HUBS && given == count)) return;
    native_count = 0;
    while (native_count < NATIVE_HUBS && read32(api,net+0x5bc+4*native_count) < (uint32_t)rows)
        native_count++;
    for (int i = hubs == NATIVE_HUBS ? 0 : given; i<count; i++) {
        const uint8_t *info = scan_info(i);
        const uint8_t *payload = info+0x288;
        if (word(info+0x26a) != 0xc8 || info[0x67] >= info[0x66] ||
            info[0x4b] != 2 || info[0x62] || memcmp(payload,"\x01\0\0\0",4)) continue;
        int j = 0;
        while (j<hubs && memcmp(seen[j],payload,0xa8)) j++;
        if (j<hubs || !matches(api,payload,filter)) continue;
        if (!append_room(api,info,sample)) api->log(api,1,"Eden: skipped undecodable extra room");
    }
    if (extra_count) {
        owner = net;
        api->call_set_result(api,call,1);
    }
    char msg[128];
    snprintf(msg,sizeof msg,"Eden: networks=%d delivered=%d native=%d extra=%d",count,given,native_count,extra_count);
    api->log(api,0,msg);
}

static void pages(RmCallHandle *call, const RmHostApi *api, void *user) {
    uint32_t net, index;
    if (!owner || api->call_arg(api,call,0,&net) || net != owner) {
        api->call_next(api,call);
        return;
    }
    uintptr_t fn = (uintptr_t)user;
    if (fn == COUNT || fn == HUB_COUNT) {
        api->call_next(api,call);
        api->call_set_result(api,call,native_count+extra_count);
        return;
    }
    if (api->call_arg(api,call,1,&index)) {
        api->call_next(api,call);
        return;
    }
    uint32_t request = index;
    if (fn == JOIN) {
        if (!request || read32(api,request+0xc) || read32(api,request+0x2c)) {
            api->call_next(api,call);
            return;
        }
        index = read32(api,request+0x28);
    }
    if (index < (uint32_t)native_count) {
        api->call_next(api,call);
        return;
    }
    uint32_t offset = index-native_count;
    uint32_t row = offset < (uint32_t)extra_count ? records[offset] : 0;
    if (fn == JOIN) {
        // GU accepts an explicit record in place of a fixed-array index.
        if (!row || api->guest_write_bytes(api,request+0x2c,&row,4)) {
            api->call_skip(api,call,1);
            return;
        }
        api->call_next(api,call);
        uint32_t zero = 0;
        api->guest_write_bytes(api,request+0x2c,&zero,4);
        return;
    }
    // Never pass an out-of-range index to GU. Preserve the hook chain
    // using an in-bounds lookup before supplying the extended result.
    if (api->call_set_arg(api,call,1,0)) {
        api->call_skip(api,call,0);
        return;
    }
    api->call_next(api,call);
    uint32_t result = row;
    if (fn == IS_HUB) result = row != 0;
    if (fn == HUB_INDEX) result = row ? index : UINT32_MAX;
    api->call_set_result(api,call,result);
}

void install_pages(const RmHostApi *api) {
    static const uint32_t functions[] = {COUNT,HUB_COUNT,ROW,IS_HUB,HUB_INDEX,JOIN,SEARCH,FILTER};
    if (!can_extend_rows() || !api->call_set_arg || !api->call_skip || !api->call_next || !api->call_set_result ||
        !api->hook_add_addr || !api->call_arg || !api->guest_alloc || !api->guest_call ||
        !api->guest_read_bytes || !api->guest_write_bytes) {
        api->log(api,1,"Eden: extended pages unavailable");
        return;
    }
    for (size_t i=0;i<sizeof functions/sizeof *functions;i++) {
        uintptr_t fn = functions[i];
        RmHookFn handler = fn == FILTER ? extend : fn == SEARCH ? clear_pages : pages;
        int phase = fn == FILTER ? RM_HOOK_AFTER : fn == SEARCH ? RM_HOOK_BEFORE : RM_HOOK_AROUND;
        int handle;
        if (api->hook_add_addr(api,(uint32_t)fn,phase,0,handler,(void *)fn,0,&handle)) {
            api->log(api,1,"Eden: extended pages unavailable");
            return;
        }
    }
}
