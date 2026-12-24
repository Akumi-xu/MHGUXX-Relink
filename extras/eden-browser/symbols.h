#pragma once
#include <windows.h>
#include <cstdio>
#include <cstring>

// Relink's MinGW builds retain private menu and networking symbols in COFF.
// Resolve section-relative offsets for the running image, including after relinking.
// Mirror the Win64 scan cache in runtime/net/ryuldn.c. The first field is
// a winpthreads mutex, used by the host's detached scan worker.
struct RyuScanCache {
    void *mutex;
    bool running;
    uint64_t started, ok_at;
    uint8_t filter[0x60];
    void *infos;
    int server_of[64], count;
    uint64_t down_until[RYU_MAX_SERVERS];
};
struct RyuServer { char host[128]; int port; };
static_assert(sizeof(RyuScanCache) == 432);

// runtime/net/ldn.c: found[] on Win64.
struct FoundNetwork {
    uint8_t bssid[6], session[16];
    uint16_t address[8];
    uint64_t hub;
    int ryu, room;
    uint16_t version;
    char code[9];
    uint8_t info[RYU_NETINFO];
};
static_assert(sizeof(FoundNetwork)==1224 && offsetof(FoundNetwork,info)==67);

struct HostSymbols {
    size_t found, scan_rows, nfound;
    size_t server_count, servers, identity, scan;

    size_t ops, ui_ops, push, hub_lock, hub, ldn, join_mutex, trylock, unlock;
    size_t wanted, hooked, on_ldn, on_proxy, on_lost, on_members, config;
};

static bool read_symbols(const IMAGE_NT_HEADERS64 *nt, const BYTE *file, size_t length,
                         HostSymbols &host, char *error, size_t capacity) {
    struct Field { const char *name; size_t *offset; DWORD flags; size_t size; };
    constexpr DWORD code = IMAGE_SCN_MEM_EXECUTE, data = IMAGE_SCN_MEM_WRITE;
    Field fields[] = {
        {"found",&host.found,data,sizeof(FoundNetwork)*32},
        {"nfound",&host.nfound,data,sizeof(int)},
        {"scan_rows",&host.scan_rows,data,sizeof(int)},
        {"g_nsrv",&host.server_count,data,sizeof(int)},
        {"g_srv",&host.servers,data,sizeof(RyuServer)*RYU_MAX_SERVERS},
        {"g_ident",&host.identity,data,22*(RYU_MAX_SERVERS+1)},
        {"S",&host.scan,data,sizeof(RyuScanCache)},
        {"g_ops",&host.ops,data,sizeof(void *)},
        {"g_ui_ops",&host.ui_ops,IMAGE_SCN_MEM_READ,sizeof(RmUiOps)},
        {"_ZN12_GLOBAL__N_14pushENS_4ViewERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE",
         &host.push,code,1},
        {"live_ldn_lock",&host.hub_lock,data,sizeof(int)},
        {"live_ldn_server",&host.hub,data,sizeof(Config::ldn_server)},
        {"L",&host.ldn,data,sizeof(void *)+sizeof(int)},
        {"g_jmu",&host.join_mutex,data,sizeof(void *)},
        {"pthread_mutex_trylock",&host.trylock,code,1},
        {"pthread_mutex_unlock",&host.unlock,code,1},
        {"room_wanted",&host.wanted,data,1},
        {"room_start.hooked",&host.hooked,data,1},
        {"room_ldn_received",&host.on_ldn,code,1},
        {"room_proxy_received",&host.on_proxy,code,1},
        {"room_lost",&host.on_lost,code,1},
        {"room_members_changed",&host.on_members,code,1},
        {"g_config",&host.config,data,sizeof(Config)}
    };
    const auto &header = nt->FileHeader;
    const size_t start = header.PointerToSymbolTable, count = header.NumberOfSymbols;
    if (!start || !count || start > length || count > (length-start)/sizeof(IMAGE_SYMBOL)) return false;
    const size_t strings = start + count*sizeof(IMAGE_SYMBOL);
    if (length-strings < sizeof(DWORD)) return false;
    DWORD bytes;
    memcpy(&bytes,file+strings,sizeof bytes);
    if (bytes < 4 || bytes > length-strings) return false;
    const auto sections = IMAGE_FIRST_SECTION(nt);
    bool invalid_labels = false, invalid_count = false;
    for (size_t i=0; i<count;) {
        IMAGE_SYMBOL symbol;
        memcpy(&symbol,file+start+i*sizeof symbol,sizeof symbol);
        i += 1 + symbol.NumberOfAuxSymbols;
        if (symbol.SectionNumber <= 0 || symbol.SectionNumber > header.NumberOfSections) continue;
        char short_name[9] = {};
        const char *name = short_name;
        if (symbol.N.Name.Short) memcpy(short_name,symbol.N.ShortName,8);
        else {
            DWORD offset = symbol.N.Name.Long;
            if (offset < 4 || offset >= bytes) continue;
            name = reinterpret_cast<const char *>(file+strings+offset);
            if (!memchr(name,0,bytes-offset)) return false;
        }
        for (const auto &field : fields) {
            if (strcmp(field.name,name)) continue;
            const auto &section = sections[symbol.SectionNumber-1];
            const size_t rva = size_t(section.VirtualAddress)+symbol.Value;
            // Several translation units name a static variable S. Only the
            // Ryujinx cache has an initialized winpthreads mutex in .data.
            if (field.offset == &host.scan) {
                size_t pos = size_t(section.PointerToRawData)+symbol.Value;
                if (!section.PointerToRawData || size_t(symbol.Value)+field.size > section.SizeOfRawData ||
                    pos+field.size > length) continue;
                RyuScanCache init{};
                memcpy(&init,file+pos,sizeof init);
                if (init.mutex != reinterpret_cast<void *>(-1) || init.running || init.infos || init.count) continue;
            }
            if (*field.offset || !(section.Characteristics & field.flags) ||
                size_t(symbol.Value)+field.size > section.Misc.VirtualSize ||
                rva+field.size > nt->OptionalHeader.SizeOfImage) {
                if (field.offset == &host.nfound) {
                    invalid_count = true;
                    continue;
                }
                if (field.offset == &host.found || field.offset == &host.scan_rows) {
                    invalid_labels = true;
                    continue;
                }
                snprintf(error,capacity,"Eden: ambiguous or invalid host symbol %.96s",name);
                return false;
            }
            *field.offset = rva;
        }
    }
    if (invalid_count) host.nfound = 0;
    if (invalid_labels) host.found = host.scan_rows = 0;
    for (const auto &field : fields) {
        if (*field.offset || field.offset == &host.nfound || field.offset == &host.found || field.offset == &host.scan_rows) continue;
        snprintf(error,capacity,"Eden: missing host symbol %.96s",field.name);
        return false;
    }
    return true;
}

static bool resolve_symbols(HMODULE exe, HostSymbols &host, char *error, size_t capacity) {
    snprintf(error,capacity,"Eden: Relink COFF symbol table missing or unreadable");
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(exe,path,32768);
    if (!n || n >= 32768) return false;
    HANDLE file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER length{};
    HANDLE mapping = GetFileSizeEx(file,&length) ?
        CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr) : nullptr;
    CloseHandle(file);
    if (!mapping) return false;
    auto bytes = static_cast<const BYTE *>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
    CloseHandle(mapping);
    if (!bytes) return false;
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(exe);
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64 *>(reinterpret_cast<const BYTE *>(exe)+dos->e_lfanew);
    host = {};
    bool ok = read_symbols(nt,bytes,length.QuadPart,host,error,capacity);
    UnmapViewOfFile(bytes);
    return ok;
}
