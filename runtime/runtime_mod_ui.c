#include "runtime_mod_ui.h"

#include <stdlib.h>
#include <string.h>

// P4: mod assets + image decoding (PNG/JPEG/BMP/GIF/PSD/TGA/HDR -> RGBA8). See third_party/stb/README.md.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "../third_party/stb/stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

// Decode an image file's bytes to a malloc'd RGBA8 buffer (caller frees). NULL on failure; *w/*h set when decoded.
unsigned char *rm_image_decode_rgba(const unsigned char *data, int len, int *w, int *h) {
    if (!data || len < 4 || len > 16 * 1024 * 1024) return NULL;
    int cw = 0, ch = 0, n = 0;
    unsigned char *rgba = stbi_load_from_memory(data, len, &cw, &ch, &n, 4);
    if (!rgba || cw < 1 || ch < 1 || cw > 4096 || ch > 4096 || (long long)cw * ch > 16ll * 1024 * 1024) {
        if (rgba) stbi_image_free(rgba);
        return NULL;
    }
    if (w) *w = cw;
    if (h) *h = ch;
    return rgba;
}

static const RmUiOps *g_ops;

void rm_ui_bind(const RmUiOps *ops) { g_ops = ops; }

void rm_ui_rows(int page, int language, RmUiEmit emit, void *ctx) {
    if (g_ops && g_ops->rows) g_ops->rows(page, language, emit, ctx);
}
void rm_ui_adjust(const char *row_id, int delta) {
    if (g_ops && g_ops->adjust) g_ops->adjust(row_id, delta);
}
void rm_ui_activate(const char *row_id) {
    if (g_ops && g_ops->activate) g_ops->activate(row_id);
}
void rm_ui_set_choice(const char *row_id, int index) {
    if (g_ops && g_ops->set_choice) g_ops->set_choice(row_id, index);
}
double rm_ui_get_float(const char *row_id) { return g_ops && g_ops->get_float ? g_ops->get_float(row_id) : 0; }
void rm_ui_set_float(const char *row_id, double value) {
    if (g_ops && g_ops->set_float) g_ops->set_float(row_id, value);
}
const char *rm_ui_get_text(const char *row_id) { return g_ops && g_ops->get_text ? g_ops->get_text(row_id) : ""; }
int rm_ui_set_text(const char *row_id, const char *text) {
    return g_ops && g_ops->set_text ? g_ops->set_text(row_id, text) : -1;
}
int rm_ui_dirty(void) { return g_ops && g_ops->dirty ? g_ops->dirty() : 0; }
int rm_ui_save(void) { return g_ops && g_ops->save ? g_ops->save() : 0; }
int rm_ui_reset_page(int page) { return g_ops && g_ops->reset_page ? g_ops->reset_page(page) : 0; }
void rm_ui_discard(void) {
    if (g_ops && g_ops->discard) g_ops->discard();
}
const char *rm_ui_last_error(void) { return g_ops && g_ops->last_error ? g_ops->last_error() : ""; }

int rm_ui_page_index(const char *name) {
    static const char *const pages[] = {"display", "graphics", "controls", "multiplayer", "friends",
                                        "misc",    "mods",     "cheats",   "menu",        "touch"};
    if (!name || !*name) return 6;  // mods
    for (int i = 0; i < (int)(sizeof pages / sizeof pages[0]); i++)
        if (!strcmp(name, pages[i])) return i;
    if (!strcmp(name, "network")) return 3;
    if (!strcmp(name, "app") || !strcmp(name, "menu.options") || !strcmp(name, "options")) return 8;
    return -1;
}
