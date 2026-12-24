#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { ROOM_DIRECTORY_LIMIT = 128 };

typedef struct {
    char name[192], endpoint[128];
    int players, capacity, network_version;
    bool password;
} PublicRoom;

typedef struct {
    PublicRoom rooms[ROOM_DIRECTORY_LIMIT];
    int count;
} RoomDirectory;

bool room_directory_parse(const char *json, size_t size, RoomDirectory *directory);
bool fetch_directory(const char *url, RoomDirectory *directory);

#ifdef __cplusplus
}
#endif
