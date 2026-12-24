#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "mod_native.h"
#include "directory.h"

#include "bridge.h"
#include "pages.h"
static RoomDirectory rooms, pending;
static HANDLE worker;
static char url[512], fetching[512], nick[128], manual[128], query[128];
static char notice[256], automatic[32];
static bool reload;

static DWORD WINAPI download(void *unused) {
    (void)unused;
    return fetch_directory(fetching, &pending) ? 0 : 1;
}

static void refresh(void) {
    if (worker) {
        reload = true;
        return;
    }
    rooms.count = 0;
    notice[0] = 0;
    if (!*url) {
        strcpy(notice, "请返回网络页填写 Eden 目录网址，或使用手动地址");
        return;
    }
    strcpy(fetching, url);
    worker = CreateThread(NULL, 0, download, NULL, 0, NULL);
    if (!worker) strcpy(notice, "无法启动目录下载");
}

static void poll_directory(void) {
    if (!worker || WaitForSingleObject(worker, 0) != WAIT_OBJECT_0) return;
    DWORD result = 1;
    GetExitCodeThread(worker, &result);
    CloseHandle(worker);
    worker = NULL;
    if (reload) {
        reload = false;
        refresh();
    } else if (result) strcpy(notice, "读取失败，请检查目录网址和网络");
    else rooms = pending;
}

static bool valid_address(const char *address) {
    size_t n = strspn(address, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-");
    if (!n || address[n] != ':') return false;
    const char *port = address + n + 1;
    return *port && strlen(port) <= 5 && !port[strspn(port, "0123456789")] &&
           atoi(port) > 0 && atoi(port) <= 65535;
}

static void activate(int key) {
    if (key == 0) { refresh(); return; }
    const char *address;
    if (key == 1) address = "";
    else if (key == 2) address = manual;
    else if (key >= 3 && key - 3 < rooms.count) address = rooms.rooms[key - 3].endpoint;
    else return;
    if (key != 1 && !valid_address(address)) {
        strcpy(notice, "手动地址格式应为 host:port");
        return;
    }
    const char *name = *nick ? nick : automatic;
    int rc = select_room(address, *address ? name : "");
    notice[0] = 0;
    if (rc == -1) strcpy(notice, "昵称最长 31 个 UTF-8 字节");
    if (rc == -2) strcpy(notice, "请先关闭自建房间及 Ryujinx 主持");
    if (rc == -3) strcpy(notice, "请先退出本地联机，等待房间断开后再试");
    if (rc == -5) strcpy(notice, "Ryujinx 正在搜索，请稍后再试");
    if (rc == -4) strcpy(notice, "请等待当前连接完成后再试");
}

static void draw(Emit emit, void *ctx) {
    emit(ctx,-4,"Eden 联机大厅","","",0);
    poll_directory();
    char address[128], error[96], line[512], name[32];
    int state = status(address, sizeof address, error, sizeof error, name, sizeof name);
    const char *label = search_label();
    if (state == 2) label = "已连接";
    if (state == 1) label = "正在连接";
    if (state < 0) label = strstr(error, "name is taken") ? "昵称已占用，请返回修改昵称" : error;
    snprintf(line, sizeof line, "%s  %s  %s", label, address, name);
    emit(ctx, -1, line, "", "", 0);
    emit(ctx, 0, "刷新房间列表", worker ? "读取中…" : "", "", 1);
    if (*manual) emit(ctx, 2, "连接手动地址", manual, "", 1);
    if (state) emit(ctx, 1, "退出 Eden，返回默认搜索", "", "", 1);
    if (*notice) emit(ctx, -2, notice, "", "", 0);
    int shown = 0;
    for (int i = 0; i < rooms.count; i++) {
        const PublicRoom *r = &rooms.rooms[i];
        if (*query && !strstr(r->name, query) && !strstr(r->endpoint, query)) continue;
        char title[192];
        snprintf(title, sizeof title, "%s", *r->name ? r->name : "未命名房间");
        int length = MultiByteToWideChar(CP_UTF8, 0, title, -1, NULL, 0);
        if (length > 27) {
            char *end = title;
            for (int j = 0; j < 24 && *end; j++) {
                end++;
                while ((*end & 0xc0) == 0x80) end++;
            }
            strcpy(end, "…");
        }
        snprintf(line, sizeof line, "%s%2d/%-2d   %21s", !strcmp(address,r->endpoint) ? "●  " : "",
                 r->players, r->capacity, r->endpoint);
        emit(ctx, i+3, title, line, r->name, 1);
        shown++;
    }
    if (!shown && !worker && !*notice) emit(ctx, -3, "没有匹配的无密码房间", "", "", 0);
}

static void open_browser(const RmHostApi *api, void *unused) {
    (void)unused;
    api->config_get_text(api, "directory_url", url, sizeof url);
    api->config_get_text(api, "nickname", nick, sizeof nick);
    api->config_get_text(api, "manual", manual, sizeof manual);
    api->config_get_text(api, "search", query, sizeof query);
    refresh();
    open_list("Eden 联机大厅", draw, activate);
}

static void load_search(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user; (void)event; (void)dt;
    char address[128] = {0};
    if (api->config_get_text(api, "ryu_address", address, sizeof address) == 0)
        queue_search(address);
}

static void update_search(const RmHostApi *api, void *user, const char *event, double dt) {
    static bool initialized;
    if (!initialized) {
        // Relink reads config.ini after rmod_init returns.
        load_search(api,user,event,dt);
        initialized = true;
    }
    apply_search();
}

// cUIONetworkRoomList row in GU 1.4.0. Redraw just the title element
// after GU formats it. The original settings stay available for joining.
enum { DRAW_HUB_ROW = 0x7dd5dc, SET_UI_TEXT = 0x76e808, TITLE_ELEMENT = 10 };
static void label_row(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t ui, slot, record, payload;
    unsigned char row[0xa8];
    if (api->call_arg(api,call,1,&ui) || api->call_arg(api,call,2,&record) ||
        api->call_arg(api,call,3,&payload) || api->call_arg(api,call,4,&slot) ||
        !record || !ui || !payload || api->guest_read_bytes(api,payload,row,sizeof row)) return;
    const char *source = row_source(row);
    if (!source) return;
    WCHAR name[17] = {0};
    memcpy(name,row+0x18,16*sizeof(WCHAR));
    char title[96];
    int prefix = snprintf(title,sizeof title,"[%s] ",source);
    if (!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name,-1,title+prefix,
                             sizeof title-prefix,NULL,NULL)) return;
    uint32_t text = api->guest_alloc(api,sizeof title);
    if (!text) return;
    if (!api->guest_write_bytes(api,text,title,(int)strlen(title)+1)) {
        uint32_t args[] = {ui,slot,TITLE_ELEMENT,text};
        api->guest_call(api,SET_UI_TEXT,args,4,NULL);
    }
    api->guest_free(api,text);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || api->size < offsetof(RmHostApi, log) + sizeof api->log ||
        !api->event_add || !api->setting_text || !api->setting_action || !api->config_get_text || !api->log) return 1;
    char error[192];
    if (!bind_host(error, sizeof error)) {
        api->log(api,1,error);
        return 2;
    }
    snprintf(automatic, sizeof automatic, "MHGU-%06X", (unsigned)(GetTickCount64() ^ GetCurrentProcessId()) & 0xffffff);
    if (api->setting_text(api,"eden_ryu","network","ryu_address","聚合搜索 · Ryujinx LDN",
                          "留空优先使用 RyuServers，否则使用 ldn.ryujinx.app:30456。可填 host:port 或 Off。退出本地联机后保存生效。","") < 1 ||
        api->setting_text(api,"eden_url","network","directory_url","Eden 目录网址","完整 HTTPS 目录地址","") < 1 ||
        api->setting_text(api,"eden_nick","network","nickname","Eden 昵称","留空自动生成唯一昵称","") < 1 ||
        api->setting_text(api,"eden_manual","network","manual","Eden 手动地址","可选，格式为 host:port","") < 1 ||
        api->setting_text(api,"eden_search","network","search","Eden 搜索","按房间名称或地址筛选，留空显示全部","") < 1 ||
        api->setting_action(api,"eden_browser","network","Eden 联机大厅","确认选房，返回网络设置。",open_browser,NULL)<1) {
        detach_host();
        return 3;
    }
    int handle;
    if (api->event_add(api,"host.settings_save",0,load_search,NULL,&handle) != 0 ||
        api->event_add(api,"host.frame",0,update_search,NULL,&handle) != 0) {
        detach_host();
        return 4;
    }

    if (!can_label_rows() || !api->hook_add_addr || !api->call_arg ||
        !api->guest_read_bytes || !api->guest_write_bytes ||
        !api->guest_alloc || !api->guest_free || !api->guest_call ||
        api->hook_add_addr(api,DRAW_HUB_ROW,RM_HOOK_AFTER,0,label_row,NULL,0,&handle))
        api->log(api,1,"Eden: room source labels unavailable");
    install_pages(api);
    api->log(api,0,"Eden F1 browser ready");
    return 0;
}

RM_NATIVE_EXPORT void rmod_shutdown(void) {
    detach_host();
    if (worker) {
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
    }
}
