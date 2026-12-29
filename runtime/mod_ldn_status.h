// Read-only, local LDN snapshot. Shared by native and wasm32, no host pointers.
// Initialize size to sizeof(RmNetLdnStatusV1). Do not cache across joins or disconnects.
#pragma once
#include <stdint.h>

typedef struct RmNetLdnStatusV1 {
    uint32_t size;
    uint32_t connected;         // LDN AP created or station connected, even with no other player
    uint32_t lag_compensation;  // local LagCompensation setting, not the peer's or a hit acknowledgement
    char local_ip[16];          // virtual IPv4 in dotted decimal, "" if unavailable; never a host/LAN address
} RmNetLdnStatusV1;
