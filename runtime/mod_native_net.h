// Optional native LDN/virtual-network UDP interface: host export rm_native_net_ldn_v1 (version 1; 48 bytes on 64-bit).
// Same socket family as rm.net_ldn_* in Lua/WASM: UDP datagrams on the game's virtual local-play network
// (runtime/net/vsock.c + ldn.c), i.e. the transport Forge mods use via raw _ZN2nn6socket* (MSYNC etc.), NOT the host OS
// socket stack of rm.net_* (api->net_*). Bind a port, broadcast (255.255.255.255 or the network broadcast address) or
// send to a peer IP, receive non-blocking on the game thread (host.frame / hooks), close. Handles are per mod (1..16),
// closed on mod rollback/shutdown. No peer authentication/encryption; same trust domain as the game's LDN lobby.
#pragma once
#include <stdint.h>
#include "mod_native.h"
#include "mod_ldn_status.h"
#include "mod_quest_party.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_NET_LDN_API_VERSION 1u
#define RM_NATIVE_NET_LDN_V1_NAME "rm_native_net_ldn_v1"

typedef struct RmNativeNetLdnV1 {
    uint32_t size, abi;
    int (*open)(const struct RmHostApi *api, int port, int *out_port);  // port 0..65535 (0 = ephemeral); handle 1..16 or -1
    int (*send)(const struct RmHostApi *api, int handle, const void *data, int len);  // broadcast to the bound port; len or -1
    int (*sendto)(const struct RmHostApi *api, int handle, const char *ip, int port, const void *data, int len);  // dotted IPv4; len or -1
    // Non-blocking receive: >= 0 bytes copied (0 = empty datagram), -1 = no datagram queued, -2 = error.
    int (*recv)(const struct RmHostApi *api, int handle, void *buf, int max, char *from_ip, int ipsz, int *from_port);
    int (*close)(const struct RmHostApi *api, int handle);  // 0 or -1
} RmNativeNetLdnV1;

RM_NATIVE_EXPORT const RmNativeNetLdnV1 *rm_native_net_ldn_v1(void);

// Optional, separate export. No socket required. 0 on success, -1 on error (output untouched).
#define RM_NATIVE_NET_LDN_STATUS_V1_NAME "rm_native_net_ldn_status_v1"
RM_NATIVE_EXPORT int rm_native_net_ldn_status_v1(const struct RmHostApi *api, RmNetLdnStatusV1 *out);

// Game-thread callback only. 0 = snapshot, 1 = no stable online quest,
// -1 = bad argument/context. The output is untouched on either failure.
#define RM_NATIVE_QUEST_PARTY_V1_NAME "rm_native_quest_party_v1"
RM_NATIVE_EXPORT int rm_native_quest_party_v1(const struct RmHostApi *api, RmQuestPartyV1 *out);

#ifdef __cplusplus
}
#endif
