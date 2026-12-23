// P4.3: Runtime Mods networking helpers (Forge `forge_socket_*` parity starter).
// Small non-blocking TCP/UDP socket API for Lua mods; native mods can use host sockets directly. POSIX only
// (Linux/Android); Windows builds report "networking not supported in this build" until winsock is wired.
#include "runtime_mod_internal.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#define NET_CLOSE close
#define NET_ERRNO errno
#else
#include <winsock2.h>
#include <ws2tcpip.h>
#define NET_CLOSE closesocket
#define NET_ERRNO WSAGetLastError()
#endif

#define NET_MAX 64
#define NET_MAX_IO (1024 * 1024)

typedef struct { int used; int fd; int udp; } RmNetSock;
static RmNetSock g_net[NET_MAX];
static pthread_mutex_t g_net_lock = PTHREAD_MUTEX_INITIALIZER;

static RmNetSock *net_get(int handle) {
    if (handle < 1 || handle > NET_MAX) return NULL;
    RmNetSock *s = &g_net[handle - 1];
    return s->used ? s : NULL;
}
static int net_alloc(int fd, int udp) {
    for (int i = 0; i < NET_MAX; i++)
        if (!g_net[i].used) {
            g_net[i].used = 1;
            g_net[i].fd = fd;
            g_net[i].udp = udp;
            return i + 1;
        }
    return 0;
}
static int net_wait(int fd, int want_write, int timeout_ms) {
    if (timeout_ms < 0) timeout_ms = 60000;
    if (timeout_ms > 60000) timeout_ms = 60000;
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    int rc = select(fd + 1, want_write ? NULL : &fds, want_write ? &fds : NULL, NULL, &tv);
    if (rc > 0) return 1;
    if (rc == 0) return 0;
    return -1;
}
static int net_set_nonblock(int fd) {
#if !defined(_WIN32)
    int fl = fcntl(fd, F_GETFL, 0);
    return fl < 0 ? -1 : fcntl(fd, F_SETFL, fl | O_NONBLOCK);
#else
    u_long on = 1;
    return ioctlsocket(fd, FIONBIO, &on) == 0 ? 0 : -1;
#endif
}
static int net_resolve4(const char *host, int port, struct sockaddr_in *out) {
    if (!host || !*host || port < 0 || port > 65535) return -1;
    memset(out, 0, sizeof *out);
    out->sin_family = AF_INET;
    out->sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &out->sin_addr) == 1) return 0;
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, NULL, &hints, &res) != 0 || !res) return -1;
    memcpy(&out->sin_addr, &((struct sockaddr_in *)res->ai_addr)->sin_addr, sizeof out->sin_addr);
    freeaddrinfo(res);
    return 0;
}

int rm_host_net_tcp_connect(const char *host, int port, int timeout_ms) {
#if defined(_WIN32)
    (void)host; (void)port; (void)timeout_ms; rm_host_set_error("net: networking not supported in this Windows build"); return 0;
#else
    struct sockaddr_in sa;
    if (net_resolve4(host, port, &sa) != 0) { rm_host_set_error("net_tcp_connect: cannot resolve '%s'", host ? host : "?"); return 0; }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { rm_host_set_error("net_tcp_connect: socket: %s", strerror(NET_ERRNO)); return 0; }
    net_set_nonblock(fd);
    int rc = connect(fd, (struct sockaddr *)&sa, sizeof sa);
    if (rc != 0 && NET_ERRNO != EINPROGRESS && NET_ERRNO != EWOULDBLOCK) {
        rm_host_set_error("net_tcp_connect: %s", strerror(NET_ERRNO));
        NET_CLOSE(fd);
        return 0;
    }
    pthread_mutex_lock(&g_net_lock);
    if (rc != 0) {
        int w = net_wait(fd, 1, timeout_ms);
        if (w <= 0) {
            pthread_mutex_unlock(&g_net_lock);
            rm_host_set_error(w == 0 ? "net_tcp_connect: timeout" : "net_tcp_connect: select failed");
            NET_CLOSE(fd);
            return 0;
        }
        int err = 0; socklen_t el = sizeof err;
        getsockopt(fd, SOL_SOCKET, SO_ERROR, (void *)&err, &el);
        if (err != 0) {
            pthread_mutex_unlock(&g_net_lock);
            rm_host_set_error("net_tcp_connect: %s", strerror(err));
            NET_CLOSE(fd);
            return 0;
        }
    }
    int h = net_alloc(fd, 0);
    pthread_mutex_unlock(&g_net_lock);
    if (!h) { rm_host_set_error("net_tcp_connect: too many sockets (max %d)", NET_MAX); NET_CLOSE(fd); }
    return h;
#endif
}

int rm_host_net_tcp_listen(int port, int *out_port) {
#if defined(_WIN32)
    (void)port; (void)out_port; rm_host_set_error("net: networking not supported in this Windows build"); return 0;
#else
    if (port < 0 || port > 65535) { rm_host_set_error("net_tcp_listen: port 0..65535"); return 0; }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { rm_host_set_error("net_tcp_listen: socket: %s", strerror(NET_ERRNO)); return 0; }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons((uint16_t)port);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) != 0 || listen(fd, 8) != 0) {
        rm_host_set_error("net_tcp_listen: %s", strerror(NET_ERRNO));
        NET_CLOSE(fd);
        return 0;
    }
    socklen_t sl = sizeof sa;
    if (getsockname(fd, (struct sockaddr *)&sa, &sl) == 0 && out_port) *out_port = ntohs(sa.sin_port);
    net_set_nonblock(fd);
    pthread_mutex_lock(&g_net_lock);
    int h = net_alloc(fd, 0);
    pthread_mutex_unlock(&g_net_lock);
    if (!h) { rm_host_set_error("net_tcp_listen: too many sockets (max %d)", NET_MAX); NET_CLOSE(fd); }
    return h;
#endif
}

int rm_host_net_accept(int handle, int timeout_ms) {
#if defined(_WIN32)
    (void)handle; (void)timeout_ms; rm_host_set_error("net: networking not supported in this Windows build"); return -1;
#else
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (!s || s->udp) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_accept: not a listening TCP socket"); return -1; }
    int w = net_wait(s->fd, 0, timeout_ms);
    if (w == 0) { pthread_mutex_unlock(&g_net_lock); return 0; }
    if (w < 0) { rm_host_set_error("net_accept: select failed"); pthread_mutex_unlock(&g_net_lock); return -1; }
    int cfd = accept(s->fd, NULL, NULL);
    if (cfd < 0) {
        rm_host_set_error("net_accept: %s", strerror(NET_ERRNO));
        pthread_mutex_unlock(&g_net_lock);
        return -1;
    }
    net_set_nonblock(cfd);
    int h = net_alloc(cfd, 0);
    pthread_mutex_unlock(&g_net_lock);
    if (!h) { rm_host_set_error("net_accept: too many sockets (max %d)", NET_MAX); NET_CLOSE(cfd); return -1; }
    return h;
#endif
}

int rm_host_net_send(int handle, const void *data, int len) {
#if defined(_WIN32)
    (void)handle; (void)data; (void)len; rm_host_set_error("net: networking not supported in this Windows build"); return -2;
#else
    if (!data || len < 0 || len > NET_MAX_IO) { rm_host_set_error("net_send: 0..%d bytes required", NET_MAX_IO); return -2; }
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (!s || s->udp) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_send: not a TCP socket"); return -2; }
    int sent = 0;
    const char *p = (const char *)data;
    while (sent < len) {
        int w = net_wait(s->fd, 1, 5000);
        if (w <= 0) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error(w == 0 ? "net_send: timeout" : "net_send: select failed"); return -2; }
        ssize_t n = send(s->fd, p + sent, (size_t)(len - sent), 0);
        if (n > 0) { sent += (int)n; continue; }
        if (n < 0 && (NET_ERRNO == EAGAIN || NET_ERRNO == EWOULDBLOCK || NET_ERRNO == EINTR)) continue;
        pthread_mutex_unlock(&g_net_lock);
        rm_host_set_error("net_send: %s", strerror(NET_ERRNO));
        return -2;
    }
    pthread_mutex_unlock(&g_net_lock);
    return sent;
#endif
}

int rm_host_net_recv(int handle, void *buf, int max, int timeout_ms) {
#if defined(_WIN32)
    (void)handle; (void)buf; (void)max; (void)timeout_ms; rm_host_set_error("net: networking not supported in this Windows build"); return -2;
#else
    if (!buf || max < 1 || max > NET_MAX_IO) { rm_host_set_error("net_recv: buffer 1..%d bytes required", NET_MAX_IO); return -2; }
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (!s || s->udp) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_recv: not a TCP socket"); return -2; }
    int w = net_wait(s->fd, 0, timeout_ms);
    if (w == 0) { pthread_mutex_unlock(&g_net_lock); return 0; }  // timeout
    if (w < 0) { rm_host_set_error("net_recv: select failed"); pthread_mutex_unlock(&g_net_lock); return -2; }
    ssize_t n = recv(s->fd, buf, (size_t)max, 0);
    if (n > 0) { pthread_mutex_unlock(&g_net_lock); return (int)n; }
    if (n == 0) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_recv: peer closed the connection"); return -1; }
    if (NET_ERRNO == EAGAIN || NET_ERRNO == EWOULDBLOCK || NET_ERRNO == EINTR) { pthread_mutex_unlock(&g_net_lock); return 0; }
    rm_host_set_error("net_recv: %s", strerror(NET_ERRNO));
    pthread_mutex_unlock(&g_net_lock);
    return -2;
#endif
}

int rm_host_net_udp_open(int port, int *out_port) {
#if defined(_WIN32)
    (void)port; (void)out_port; rm_host_set_error("net: networking not supported in this Windows build"); return 0;
#else
    if (port < 0 || port > 65535) { rm_host_set_error("net_udp_open: port 0..65535"); return 0; }
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { rm_host_set_error("net_udp_open: socket: %s", strerror(NET_ERRNO)); return 0; }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons((uint16_t)port);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) != 0) {
        rm_host_set_error("net_udp_open: bind: %s", strerror(NET_ERRNO));
        NET_CLOSE(fd);
        return 0;
    }
    socklen_t sl = sizeof sa;
    if (getsockname(fd, (struct sockaddr *)&sa, &sl) == 0 && out_port) *out_port = ntohs(sa.sin_port);
    net_set_nonblock(fd);
    pthread_mutex_lock(&g_net_lock);
    int h = net_alloc(fd, 1);
    pthread_mutex_unlock(&g_net_lock);
    if (!h) { rm_host_set_error("net_udp_open: too many sockets (max %d)", NET_MAX); NET_CLOSE(fd); }
    return h;
#endif
}

int rm_host_net_sendto(int handle, const char *host, int port, const void *data, int len) {
#if defined(_WIN32)
    (void)handle; (void)host; (void)port; (void)data; (void)len; rm_host_set_error("net: networking not supported in this Windows build"); return -2;
#else
    if (!data || len < 0 || len > NET_MAX_IO) { rm_host_set_error("net_sendto: 0..%d bytes required", NET_MAX_IO); return -2; }
    struct sockaddr_in sa;
    if (net_resolve4(host, port, &sa) != 0) { rm_host_set_error("net_sendto: cannot resolve '%s'", host ? host : "?"); return -2; }
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (!s || !s->udp) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_sendto: not a UDP socket"); return -2; }
    ssize_t n = sendto(s->fd, data, (size_t)len, 0, (struct sockaddr *)&sa, sizeof sa);
    pthread_mutex_unlock(&g_net_lock);
    if (n < 0) { rm_host_set_error("net_sendto: %s", strerror(NET_ERRNO)); return -2; }
    return (int)n;
#endif
}

int rm_host_net_recvfrom(int handle, void *buf, int max, int timeout_ms, char *host, int hostsz, int *port) {
#if defined(_WIN32)
    (void)handle; (void)buf; (void)max; (void)timeout_ms; (void)host; (void)hostsz; (void)port; rm_host_set_error("net: networking not supported in this Windows build"); return -2;
#else
    if (!buf || max < 1 || max > NET_MAX_IO) { rm_host_set_error("net_recvfrom: buffer 1..%d bytes required", NET_MAX_IO); return -2; }
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (!s || !s->udp) { pthread_mutex_unlock(&g_net_lock); rm_host_set_error("net_recvfrom: not a UDP socket"); return -2; }
    int w = net_wait(s->fd, 0, timeout_ms);
    if (w == 0) { pthread_mutex_unlock(&g_net_lock); return 0; }
    if (w < 0) { rm_host_set_error("net_recvfrom: select failed"); pthread_mutex_unlock(&g_net_lock); return -2; }
    struct sockaddr_in sa;
    socklen_t sl = sizeof sa;
    ssize_t n = recvfrom(s->fd, buf, (size_t)max, 0, (struct sockaddr *)&sa, &sl);
    pthread_mutex_unlock(&g_net_lock);
    if (n < 0) { rm_host_set_error("net_recvfrom: %s", strerror(NET_ERRNO)); return -2; }
    if (host && hostsz > 0) {
        if (!inet_ntop(AF_INET, &sa.sin_addr, host, (socklen_t)hostsz)) host[0] = 0;
    }
    if (port) *port = ntohs(sa.sin_port);
    return (int)n;
#endif
}

void rm_host_net_close(int handle) {
    pthread_mutex_lock(&g_net_lock);
    RmNetSock *s = net_get(handle);
    if (s) {
        NET_CLOSE(s->fd);
        s->used = 0;
        s->fd = -1;
    }
    pthread_mutex_unlock(&g_net_lock);
}

int rm_host_net_resolve(const char *host, char *out, int outsz) {
    struct sockaddr_in sa;
    if (!out || outsz < 8 || net_resolve4(host, 0, &sa) != 0) { rm_host_set_error("net_resolve: cannot resolve '%s'", host ? host : "?"); return -1; }
    if (!inet_ntop(AF_INET, &sa.sin_addr, out, (socklen_t)outsz)) { rm_host_set_error("net_resolve: inet_ntop failed"); return -1; }
    return 0;
}
