#include "directory.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *p, *end; int depth; } J;

static void ws(J *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r')) j->p++;
}
static bool eat(J *j, char c) {
    ws(j);
    if (j->p < j->end && *j->p == c) { j->p++; return true; }
    return false;
}

static void put(char *out, size_t size, size_t *n, unsigned c) {  // (UTF-8)
    if (!out || !size) return;
    char b[4];
    int k = c < 0x80 ? (b[0] = (char)c, 1)
          : c < 0x800 ? (b[0] = (char)(0xc0 | c >> 6), b[1] = (char)(0x80 | (c & 63)), 2)
          : c < 0x10000 ? (b[0] = (char)(0xe0 | c >> 12), b[1] = (char)(0x80 | (c >> 6 & 63)),
                           b[2] = (char)(0x80 | (c & 63)), 3)
                        : (b[0] = (char)(0xf0 | c >> 18), b[1] = (char)(0x80 | (c >> 12 & 63)),
                           b[2] = (char)(0x80 | (c >> 6 & 63)), b[3] = (char)(0x80 | (c & 63)), 4);
    if (*n + k < size) { memcpy(out + *n, b, k); *n += k; }
}

static bool hex4(const char *p, unsigned *value) {
    *value = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned char c = (unsigned char)p[i];
        if (c >= '0' && c <= '9') c -= '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'f') c = (c | 32) - 'a' + 10;
        else return false;
        *value = *value * 16 + c;
    }
    return true;
}

// A string into out (cut to size; out NULL: skipped)
static bool str(J *j, char *out, size_t size) {
    size_t n = 0;
    if (!eat(j, '"')) return false;
    while (j->p < j->end && *j->p != '"') {
        unsigned c = (unsigned char)*j->p++;
        if (c < 0x20) return false;
        if (c == '\\') {
            if (j->p >= j->end) return false;
            c = (unsigned char)*j->p++;
            switch (c) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case '"': case '\\': case '/': break;
            case 'u': {
                if (j->end - j->p < 4 || !hex4(j->p, &c)) return false;
                j->p += 4;
                if (c >= 0xd800 && c <= 0xdbff && j->end - j->p >= 6 && j->p[0] == '\\' && j->p[1] == 'u') {
                    unsigned low;
                    if (hex4(j->p + 2, &low) && low >= 0xdc00 && low <= 0xdfff) {
                        c = 0x10000 + ((c - 0xd800) << 10) + low - 0xdc00;
                        j->p += 6;
                    }
                }
                if (c == 0 || (c >= 0xd800 && c <= 0xdfff)) c = 0xfffd;
                put(out, size, &n, c);
                continue;
            }
            default: return false;
            }
        }
        if (out && n + 1 < size) out[n++] = (char)c;
    }
    if (out && size) out[n] = 0;
    return eat(j, '"');
}

static bool skip(J *j) {
    ws(j);
    if (j->p >= j->end || ++j->depth > 64) return false;
    bool ok = true;
    if (*j->p == '"') ok = str(j, NULL, 0);
    else if (*j->p == '{' || *j->p == '[') {
        char close = *j->p++ == '{' ? '}' : ']';
        if (!eat(j, close)) {
            do {
                if (close == '}' && !(str(j, NULL, 0) && eat(j, ':'))) return false;
                if (!skip(j)) return false;
            } while (eat(j, ','));
            ok = eat(j, close);
        }
    } else {  // a number, true, false, null
        const char *s = j->p;
        while (j->p < j->end && !strchr(",}] \t\r\n", *j->p)) j->p++;
        ok = j->p > s;
    }
    j->depth--;
    return ok;
}

static bool boolean(J *j, bool *v) {
    ws(j);
    if (j->end - j->p >= 4 && !memcmp(j->p, "true", 4)) { *v = true; j->p += 4; return true; }
    if (j->end - j->p >= 5 && !memcmp(j->p, "false", 5)) { *v = false; j->p += 5; return true; }
    return skip(j);  // (null)
}

static bool number(J *j, int64_t *v) {
    ws(j);
    char buf[32];
    size_t n = 0;
    while (j->p < j->end && n + 1 < sizeof buf && strchr("-0123456789", *j->p)) buf[n++] = *j->p++;
    buf[n] = 0;
    if (!n) return skip(j);
    *v = strtoll(buf, NULL, 10);
    return true;
}

#define MHGU_TITLE_ID INT64_C(0x0100770008DD8000)

static bool lobby_players(J *j, int *count, bool *playing_mhgu) {
    if (!eat(j, '[')) return skip(j);  // (some directories omit the player list or report null)
    if (eat(j, ']')) return true;
    do {
        if (!eat(j, '{')) return false;
        if (!eat(j, '}')) {
            do {
                char key[32];
                if (!str(j, key, sizeof key) || !eat(j, ':')) return false;
                if (strcmp(key, "gameId") == 0) {
                    int64_t game = 0;
                    if (!number(j, &game)) return false;
                    *playing_mhgu |= game == MHGU_TITLE_ID;
                } else if (!skip(j)) return false;
            } while (eat(j, ','));
            if (!eat(j, '}')) return false;
        }
        ++*count;
    } while (eat(j, ','));
    return eat(j, ']');
}

static bool lobby_room(J *j, PublicRoom *room) {
    char host[sizeof room->endpoint] = "";
    int64_t port = 0, capacity = 0, game = 0, network_version = 0;
    bool playing_mhgu = false;
    if (!eat(j, '{')) return false;
    if (eat(j, '}')) return true;
    do {
        char key[32];
        if (!str(j, key, sizeof key) || !eat(j, ':')) return false;
        bool ok = strcmp(key, "name") == 0 ? str(j, room->name, sizeof room->name)
                : strcmp(key, "address") == 0 ? str(j, host, sizeof host)
                : strcmp(key, "port") == 0 ? number(j, &port)
                : strcmp(key, "maxPlayers") == 0 ? number(j, &capacity)
                : strcmp(key, "preferredGameId") == 0 ? number(j, &game)
                : strcmp(key, "netVersion") == 0 ? number(j, &network_version)
                : strcmp(key, "hasPassword") == 0 ? boolean(j, &room->password)
                : strcmp(key, "players") == 0 ? lobby_players(j, &room->players, &playing_mhgu)
                : skip(j);
        if (!ok) return false;
    } while (eat(j, ','));
    if (!eat(j, '}')) return false;
    if ((game != MHGU_TITLE_ID && !playing_mhgu) || port < 1 || port > 65535 || !*host) return true;
    if (host[strspn(host, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")]) return true;
    if (capacity > 0 && capacity <= 65535) room->capacity = (int)capacity;
    if (network_version > 0 && network_version <= 65535) room->network_version = (int)network_version;
    int len = snprintf(room->endpoint, sizeof room->endpoint, "%s:%d", host, (int)port);
    if (len < 0 || (size_t)len >= sizeof room->endpoint) room->endpoint[0] = 0;
    for (char *p = room->name; *p; ++p)
        if ((unsigned char)*p < 0x20 || *p == 0x7f) *p = ' ';
    return true;
}

bool room_directory_parse(const char *text, size_t size, RoomDirectory *directory) {
    J j = {text, text + size, 0};
    directory->count = 0;
    int count = 0;
    bool found = false;
    if (!eat(&j, '{') || eat(&j, '}')) return false;
    do {
        char key[32];
        if (!str(&j, key, sizeof key) || !eat(&j, ':')) return false;
        if (strcmp(key, "rooms") != 0) {
            if (!skip(&j)) return false;
            continue;
        }
        if (found || !eat(&j, '[')) return false;
        found = true;
        if (eat(&j, ']')) continue;
        do {
            PublicRoom room = {0};
            if (!lobby_room(&j, &room)) return false;
            if (room.endpoint[0] && !room.password && room.network_version <= 1 &&
                count < ROOM_DIRECTORY_LIMIT) directory->rooms[count++] = room;
        } while (eat(&j, ','));
        if (!eat(&j, ']')) return false;
    } while (eat(&j, ','));
    if (!found || !eat(&j, '}')) return false;
    ws(&j);
    if (j.p != j.end) return false;
    directory->count = count;
    return true;
}
