// Real WASM imports over the headless runtime's fake LDN queue. No host sockets.
#include "rmod_wasm.h"

#define EXPECT(expr) do { if (!(expr)) return __LINE__; } while (0)

static int source_ok(const char *ip, int port) {
    const char expected[] = "169.254.1.2";
    for (unsigned i = 0; i < sizeof expected; i++)
        if (ip[i] != expected[i]) return 0;
    return port == 47350;
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    char buf[8], ip[16];
    int port = 77;
    EXPECT(rm_net_ldn_open_bound(0, (int *)0) == -1);
    EXPECT(rm_net_ldn_open_bound(0, (int *)0xfffffffeu) == -1);
    EXPECT(rm_net_ldn_open_bound(65536, &port) == -1 && port == 77);
    int h = rm_net_ldn_open_bound(0, &port);
    EXPECT(h > 0 && port == 50001);

    ip[0] = '?';
    // Rejections must leave the initial empty datagram queued and the instance callable.
    EXPECT(rm_net_ldn_recvfrom(h, buf, 0, ip, 16, &port) == -2);
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, ip, 15, &port) == -2);
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, ip, 16, (int *)0) == -2);
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, (char *)0xfffffff8u, 16, &port) == -2);
    EXPECT(rm_net_ldn_recvfrom(h, ip + 8, 8, ip, 16, &port) == -2);
    EXPECT(rm_net_ldn_recvfrom(999, buf, 8, ip, 16, &port) == -2);
    EXPECT(ip[0] == '?' && port == 50001);
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, ip, 16, &port) == 0);
    EXPECT(source_ok(ip, port));
    EXPECT(rm_net_ldn_send(h, RM_STR("hi")) == 2);
    ip[0] = '?';
    port = 0;
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, ip, 16, &port) == 2);
    EXPECT(buf[0] == 'h' && buf[1] == 'i' && source_ok(ip, port));
    EXPECT(rm_net_ldn_sendto(h, ip, sizeof("169.254.1.2") - 1, port, RM_STR("!")) == 1);
    EXPECT(rm_net_ldn_recv(h, buf, 8) == 1 && buf[0] == '!');
    ip[0] = '?';
    port = 77;
    EXPECT(rm_net_ldn_recvfrom(h, buf, 8, ip, 16, &port) == -1);
    EXPECT(ip[0] == '?' && port == 77);
    EXPECT(rm_net_ldn_close(h) == 0);
    h = rm_net_ldn_open(47350);
    EXPECT(h > 0 && rm_net_ldn_close(h) == 0);
    rm_notify(RM_STR("wasm-ldn"), RM_STR("ok"));
    return 0;
}
