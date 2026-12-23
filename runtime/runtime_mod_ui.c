#include "runtime_mod_ui.h"

#include <string.h>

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
