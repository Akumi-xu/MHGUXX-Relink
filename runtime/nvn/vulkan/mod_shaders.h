#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *owner, *source;
    bool after;
} RmShader;

// Load once on the game thread, before guest rendering starts. Shader workers
// can then read the owned snapshot without calling any mod or touching its files.
void rm_shader_load(const char *id, const char *directory);
bool rm_shader_enabled(void);
const RmShader *rm_shader_find(int stage, uint64_t hash);
char *rm_shader_wrap(const char *stock, const RmShader *edit);
