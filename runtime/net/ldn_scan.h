// Read-only snapshot of the host's LDN scan results (for Runtime Mods / external native mods that extend the local
// hub list beyond GU's fixed 24-network scan copy; Eden Browser 0.6.0 feedback "more than 32 records").
//
// The host keeps every filtered result of the last search (LAN, hub server, suyu-family room and Ryujinx LDN) in
// `found[]`, up to LDN_SCAN_CAPACITY. GU itself receives at most 24 rows (its scan object's capacity); `rows` is
// exactly how many were copied to the game (`scan_rows`), while `count` is the full filtered result count.
//
// The snapshot is read-only and points directly into host storage. It is valid until the next search completes;
// copy the entries you need before then. `entry_size` is 1224 (info at +67) and matches the layout of the private
// `found` array Eden Browser already reads through COFF symbols; new code should use this API instead of the
// layout, so the host can grow the capacity later without breaking mods. Call on the game thread (e.g. from a hook
// while GU consumes a completed search).
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LDN_SCAN_SNAPSHOT_VERSION 1u
#define LDN_SCAN_CAPACITY 128u       // host result slots (was 32; fits >3 pages even with Hunter Search/full rooms)
#define LDN_SCAN_INFO_SIZE 0x480u    // NETINFO_SIZE / RYU_NETINFO
#define LDN_SCAN_CODE_MAX 9u         // session code (8 chars + NUL)

typedef struct LdnScanEntry {
    uint8_t bssid[6];
    uint8_t session[16];
    uint16_t address[8];             // raw 16-byte socket address (struct sockaddr_in layout)
    uint64_t hub;
    int ryu;                         // Ryujinx server index + 1 (0: not from Ryujinx)
    int room;                        // found in the suyu-family room
    uint16_t version;
    char code[LDN_SCAN_CODE_MAX];
    uint8_t info[LDN_SCAN_INFO_SIZE];
} LdnScanEntry;

typedef struct LdnScanSnapshot {
    uint32_t version;                // LDN_SCAN_SNAPSHOT_VERSION
    uint32_t entry_size;             // sizeof(LdnScanEntry) (1224)
    uint32_t capacity;               // LDN_SCAN_CAPACITY (128)
    uint32_t reserved;
    int count;                       // filtered results in the snapshot (<= capacity)
    int rows;                        // how many of them were copied into GU's scan list (scan_rows, <= 24)
    const LdnScanEntry *entries;     // read-only; valid until the next search completes
} LdnScanSnapshot;

// Fill *out with the current snapshot; returns 0 on success, -1 when out is NULL.
int ldn_scan_snapshot(LdnScanSnapshot *out);

#ifdef __cplusplus
}
#endif
