#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include "config.h"
#include "net/ldn_scan.h"
#include "net/room.h"
#include "net/ryuldn.h"
#include "runtime_mod_ui.h"
#include "bridge.h"
#include "symbols.h"

static HostSymbols host;
static int (*snapshot_fn)(LdnScanSnapshot *);

static HMODULE exe;
template<class T> static T at(size_t offset) {
    return reinterpret_cast<T>(reinterpret_cast<uintptr_t>(exe) + offset);
}
template<class T> static T exported(HMODULE module, const char *name) {
    return reinterpret_cast<T>(reinterpret_cast<uintptr_t>(GetProcAddress(module,name)));
}

bool can_label_rows(void) {
    return host.found && host.scan_rows;
}

bool can_extend_rows(void) {
    return can_label_rows() && host.nfound;
}

// Read-only host snapshot (Relink ldn_scan_snapshot): full filtered results (count, up to 128) + rows actually
// copied to GU (rows, <=24). Falls back to the old COFF symbols on a host without the export.
static bool host_snapshot(LdnScanSnapshot *out) {
    if (!snapshot_fn) return false;
    LdnScanSnapshot s{};
    if (snapshot_fn(&s) != 0 || s.version != LDN_SCAN_SNAPSHOT_VERSION || s.entry_size != sizeof(LdnScanEntry)) return false;
    if (out) *out = s;
    return true;
}

// Called only while GU consumes the completed local scan. `given` is how many rows GU received (scan_rows);
// the returned count is the full filtered result count, so overflow pages can be sized from the host snapshot.
int scan_size(int *given) {
    LdnScanSnapshot s{};
    if (host_snapshot(&s)) {
        int rows = s.rows;
        if (given) *given = rows;
        if (rows < 1 || rows > 24) return 0;
        if (rows < 24) return rows;  // (fewer than GU's capacity: every filtered result was copied)
        return s.count >= rows && s.count <= (int)s.capacity ? s.count : rows;
    }
    int sent = __atomic_load_n(at<int *>(host.scan_rows),__ATOMIC_ACQUIRE);
    if (given) *given = sent;
    if (sent < 1 || sent > 24) return 0;
    if (sent < 24 || !host.nfound) return sent;
    int count = *at<const int *>(host.nfound);
    return count >= sent && count <= 32 ? count : sent;
}

const unsigned char *scan_info(int index) {
    LdnScanSnapshot s{};
    if (host_snapshot(&s) && index >= 0 && index < s.count) return s.entries[index].info;
    return at<const FoundNetwork *>(host.found)[index].info;
}

// GU 1.4.0 builds a display copy from the 0xa8-byte hub payload. Match
// the payload itself, since GU filters and reorders the network results.
const char *row_source(const unsigned char *row) {
    LdnScanSnapshot s{};
    bool snap = host_snapshot(&s) && s.count >= 1 && s.count <= (int)s.capacity;
    int count = 0;
    const LdnScanEntry *entries = nullptr;
    const FoundNetwork *networks = nullptr;
    if (snap) { count = s.count; entries = s.entries; }
    else {
        count = scan_size(nullptr);
        if (count < 1 || count > 32) return nullptr;
        networks = at<const FoundNetwork *>(host.found);
    }
    const char *match = nullptr;
    for (int i=0; i<count; ++i) {
        const uint8_t *info = snap ? entries[i].info : networks[i].info;
        bool ryu = snap ? entries[i].ryu != 0 : networks[i].ryu != 0;
        bool room = snap ? entries[i].room != 0 : networks[i].room != 0;
        uint64_t hub = snap ? entries[i].hub : networks[i].hub;
        int size = info[0x26a] | (info[0x26b] << 8);
        const uint8_t *adv = info + 0x26c;
        if (size < 0x1c+0xa8 || adv[0x1c] != 1 || memcmp(adv+0x1c,row,0xa8)) continue;
        const char *source = ryu ? "RY" : room ? "ED" : hub ? "RL" : "LAN";
        if (match && strcmp(match,source)) return nullptr;
        match = source;
    }
    return match;
}

// Reuse the Runtime Mods subview and its ordinary Back row. Only replace its rows
// for the navigation initiated by this mod. All other calls go to the original UI.
static const RmUiOps *original;
static RmUiOps adapter;
static decltype(&rm_ui_bind) bind_ui;
static void (*draw_rows)(Emit,void *);
static void (*select_row)(int);
static bool browsing;
static bool chosen;
static void set_hub(bool disable);
struct Sink { RmUiEmit emit; void *context; };
static void network_row(void *ctx, const RmUiRow *row) {
    auto sink = static_cast<Sink *>(ctx);
    if (strcmp(row->id, "rm.eden-browser.eden_browser")) {
        sink->emit(sink->context,row);
        return;
    }
    RmUiRow active = *row;
    char address[128], error[96], nick[32];
    int state = status(address,sizeof address,error,sizeof error,nick,sizeof nick);
    if (!state) {
        snprintf(active.value,sizeof active.value,"%s",search_label());
        sink->emit(sink->context,&active);
        return;
    }
    snprintf(active.value,sizeof active.value,"%s  %s",
             state == 2 ? "已连接" : state == 1 ? "正在连接" : "未连接",address);
    snprintf(active.help,sizeof active.help,"当前昵称 %s。已暂停默认搜索，退出 Eden 后恢复。",nick);
    sink->emit(sink->context,&active);
}
static void emit(void *ctx,int key,const char *title,const char *value,const char *help,int enabled) {
    auto sink = static_cast<Sink *>(ctx);
    RmUiRow row{};
    snprintf(row.id,sizeof row.id,"eden.list.%d",key);
    snprintf(row.title,sizeof row.title,"%s",title);
    snprintf(row.value,sizeof row.value,"%s",value);
    snprintf(row.help,sizeof row.help,"%s",help);
    row.kind = key < 0 ? RM_UI_HEADER : RM_UI_ACTION;
    row.header = key < 0;
    row.enabled = enabled;
    row.action = key >= 0;
    sink->emit(sink->context,&row);
}
static void rows(int page,int language,RmUiEmit output,void *ctx) {
    if (chosen) set_hub(true);
    if (browsing && page == RM_UI_PAGE_MANAGE) {
        Sink sink{output,ctx};
        draw_rows(emit,&sink);
        return;
    }
    browsing = false;
    if (page == 3) {
        Sink sink{output,ctx};
        original->rows(page,language,network_row,&sink);
        return;
    }
    original->rows(page,language,output,ctx);
}
static void activate(const char *id) {
    int key;
    if (browsing && sscanf(id,"eden.list.%d",&key)==1) select_row(key);
    else original->activate(id);
}
void open_list(const char *,void (*draw)(Emit,void *),void (*action)(int)) {
    draw_rows = draw;
    select_row = action;
    browsing = true;
    using Push = void (*)(int,const std::string &);
    constexpr int runtime_mods_view = 8; // View::RmMods in settings_panel.cpp
    at<Push>(host.push)(runtime_mods_view,"eden.list.0");
}

static Config *config;
static decltype(&room_join) join_room;
static decltype(&room_leave) leave_room;
static decltype(&room_connected) connected;
static decltype(&room_set_hooks) set_hooks;
static void (*lock_live)(int *), (*unlock_live)(int *);
static char saved_hub[256];
struct Room {
    char address[128], nick[32], pass[64];
    int host;
};
static Room saved, next;
static HANDLE worker;
static char result[96];

static DWORD WINAPI connect_room(void *) {
    if (!next.address[0]) leave_room();
    else {
        uint8_t ip[4];
        join_room(next.address,next.nick,"",ip,result,sizeof result);
    }
    return 0;
}
static bool busy() {
    if (!worker) return false;
    if (WaitForSingleObject(worker,0)!=WAIT_OBJECT_0) return true;
    CloseHandle(worker);
    worker = nullptr;
    return false;
}
static void set_hub(bool disable) {
    auto lock = at<int *>(host.hub_lock);
    auto hub = at<char *>(host.hub);
    lock_live(lock);
    if (disable) {
        if (!chosen || strcmp(hub,"Off")) strcpy(saved_hub,hub);
        if (strcmp(hub,"Off")) strcpy(hub,"Off");
    } else if (chosen && !strcmp(hub,"Off")) strcpy(hub,saved_hub);
    unlock_live(lock);
}
static void set_config(const Room &room) {
    strcpy(config->ldn_room_server,room.address);
    strcpy(config->ldn_room_nick,room.nick);
    strcpy(config->ldn_room_pass,room.pass);
    config->ldn_room_host = room.host;
}
struct HostLock {
    void *mutex;
    bool held;
    explicit HostLock(size_t offset) : mutex(at<void *>(offset)),
        held(at<int (*)(void *)>(host.trylock)(mutex)==0) {}
    ~HostLock() { if (held) at<int (*)(void *)>(host.unlock)(mutex); }
};
static decltype(&ryu_server_count) count_servers;
static RyuServer native_servers[RYU_MAX_SERVERS];
static int native_count = -1, active_count;
static bool pending_search, invalid_address, disabled;
static const RyuServer builtin = {"ldn.ryujinx.app",30456};
static char configured[128];
static RyuServer requested;

void queue_search(const char *address) {
    if (native_count >= 0 && !strcmp(configured,address)) return;
    snprintf(configured,sizeof configured,"%s",address);
    disabled = !_stricmp(address,"Off");
    requested = {};
    invalid_address = false;
    if (!disabled && *address) {
        size_t len = strspn(address,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-");
        const char *port = address + len;
        if (!len || len >= sizeof requested.host ||
            (*port && (*port != ':' || !port[1] || strlen(port+1)>5 ||
                       port[1+strspn(port+1,"0123456789")]))) {
            invalid_address = true;
        } else {
            int number = *port ? atoi(port+1) : 30456;
            if (number < 1 || number > 65535) invalid_address = true;
            else {
                memcpy(requested.host,address,len);
                requested.port = number;
            }
        }
    }
    pending_search = true;
}

const char *search_label() {
    if (invalid_address) return "LDN 地址无效，沿用原生设置";
    if (pending_search) return "等待退出联机后应用搜索设置";
    auto lock = at<int *>(host.hub_lock);
    lock_live(lock);
    bool hub = _stricmp(at<const char *>(host.hub),"Off") != 0;
    unlock_live(lock);
    if (active_count) return hub ? "聚合搜索 · Relink + Ryujinx" : "Ryujinx LDN · Hub 已关闭";
    return hub ? "Relink · Ryujinx 已关闭" : "Hub 和 Ryujinx 已关闭";
}

// Caller holds both the idle LDN lock and scan mutex. Never publish a
// new server index while a detached worker is using the previous list.
static void switch_search(bool eden, RyuScanCache *cache) {
    auto count = at<int *>(host.server_count);
    auto servers = at<RyuServer *>(host.servers);
    if (native_count < 0) {
        native_count = count_servers();
        memcpy(native_servers,servers,sizeof native_servers);
        active_count = native_count;
    }
    if (!eden) {
        const RyuServer *target = requested.host[0] ? &requested : native_servers;
        int size = requested.host[0] ? 1 : native_count;
        if (!size && !invalid_address) {
            target = &builtin;
            size = 1;
        }
        if (disabled) size = 0;
        for (int i=0; i<size; ++i) {
            if (memcmp(&servers[i],&target[i],sizeof(RyuServer))) {
                memset(at<uint8_t *>(host.identity)+22*i,0,22);
                servers[i] = target[i];
            }
        }
        active_count = size;
        pending_search = false;
    }
    cache->count = 0;
    cache->started = cache->ok_at = 0;
    memset(cache->down_until,0,sizeof cache->down_until);
    *count = eden ? 0 : active_count;
}

// Relink waits for a scan only when ok_at is zero. Re-arm that bounded
// wait after each completed round. Keep started, down_until and the last
// rows intact for the two-second throttle, failure backoff and timeout.
static void prepare_next_scan() {
    static ULONGLONG next_check;
    ULONGLONG now = GetTickCount64();
    if (!active_count || now < next_check) return;
    next_check = now + 100;
    HostLock scan(host.scan);
    if (!scan.held) return;
    auto cache = at<RyuScanCache *>(host.scan);
    if (!cache->running && cache->ok_at) cache->ok_at = 0;
}

void apply_search() {
    if (chosen) return;
    if (!pending_search) {
        prepare_next_scan();
        return;
    }
    HostLock network(host.ldn);
    if (!network.held || *at<volatile int *>(host.ldn+sizeof(void *)) != 0 ||
        *at<volatile bool *>(host.wanted)) return;
    HostLock scan(host.scan);
    auto cache = at<RyuScanCache *>(host.scan);
    if (scan.held && !cache->running) switch_search(false,cache);
}

int select_room(const char *address,const char *name) {
    if (strlen(address)>=sizeof next.address || strlen(name)>=sizeof next.nick) return -1;
    if (config->ldn_room_serve || config->ldn_ryu_serve || config->ldn_ryu_host[0]) return -2;
    if (busy()) return -4;
    // L.mu guards initialization. Never switch the target of a running room keeper.
    HostLock network(host.ldn);
    if (!network.held || *at<volatile int *>(host.ldn+sizeof(void *)) != 0 ||
        *at<volatile bool *>(host.wanted)) return -3;
    HostLock session(host.join_mutex);
    if (!session.held || (!chosen && connected())) return -3;
    if (!chosen && !*address) return 0;
    HostLock scan(host.scan);
    auto cache = at<RyuScanCache *>(host.scan);
    if (!scan.held || cache->running) return -5;
    if (!chosen) {
        strcpy(saved.address,config->ldn_room_server);
        strcpy(saved.nick,config->ldn_room_nick);
        strcpy(saved.pass,config->ldn_room_pass);
        saved.host = config->ldn_room_host;
    }
    Room request{};
    strcpy(request.address,address);
    strcpy(request.nick,name);
    request.host = 1;
    // The worker cannot enter room_join/leave until the host's join mutex is released.
    Room previous = next;
    next = request;
    worker = CreateThread(nullptr,0,connect_room,nullptr,0,nullptr);
    if (!worker) { next = previous; return -4; }
    result[0] = 0;
    if (!*at<bool *>(host.hooked)) {
        RoomHooks hooks{at<decltype(RoomHooks::ldn)>(host.on_ldn),
                        at<decltype(RoomHooks::proxy)>(host.on_proxy),
                        at<decltype(RoomHooks::lost)>(host.on_lost),
                        at<decltype(RoomHooks::members)>(host.on_members)};
        set_hooks(&hooks);
        *at<bool *>(host.hooked) = true;
    }
    set_config(*address ? request : saved);
    switch_search(*address != 0,cache);
    set_hub(*address != 0);
    chosen = *address != 0;
    return 0;
}
int status(char *address,size_t n,char *error,size_t cap,char *name,size_t size) {
    snprintf(address,n,"%s",next.address);
    snprintf(name,size,"%s",next.nick);
    *error = 0;
    if (!chosen) return 0;
    if (busy()) return 1;
    if (connected()) return 2;
    snprintf(error,cap,"%s",*result ? result : "已断开，进入本地联机时重连");
    return -1;
}

bool bind_host(char *error, size_t capacity) {
    exe = GetModuleHandleW(nullptr);
    if (!resolve_symbols(exe,host,error,capacity)) return false;
    snprintf(error,capacity,"Eden: incompatible host UI or room interface");
    config = exported<Config *>(exe,"g_config");
    count_servers = exported<decltype(count_servers)>(exe,"ryu_server_count");
    auto server = exported<decltype(&room_server)>(exe,"room_server");
    bind_ui = exported<decltype(bind_ui)>(exe,"rm_ui_bind");
    snapshot_fn = exported<decltype(snapshot_fn)>(exe,"ldn_scan_snapshot");
    join_room = exported<decltype(join_room)>(exe,"room_join");
    leave_room = exported<decltype(leave_room)>(exe,"room_leave");
    connected = exported<decltype(connected)>(exe,"room_connected");
    set_hooks = exported<decltype(set_hooks)>(exe,"room_set_hooks");
    auto sdl = GetModuleHandleW(L"SDL3.dll");
    lock_live = exported<decltype(lock_live)>(sdl,"SDL_LockSpinlock");
    unlock_live = exported<decltype(unlock_live)>(sdl,"SDL_UnlockSpinlock");
    if (!count_servers || !config || config!=at<Config *>(host.config) || !server || server()!=config->ldn_room_server ||
        !bind_ui || !join_room || !leave_room || !connected || !set_hooks || !lock_live || !unlock_live)
        return false;
    original = *at<const RmUiOps **>(host.ops);
    if (original != at<const RmUiOps *>(host.ui_ops) || !original->rows || !original->activate) return false;
    adapter = *original;
    adapter.rows = rows;
    adapter.activate = activate;
    bind_ui(&adapter);
    return true;
}
void detach_host() {
    if (original && *at<const RmUiOps **>(host.ops)==&adapter) bind_ui(original);
    if (worker) {
        WaitForSingleObject(worker,INFINITE);
        CloseHandle(worker);
        worker = nullptr;
    }
    if (chosen) set_hub(false);
}
