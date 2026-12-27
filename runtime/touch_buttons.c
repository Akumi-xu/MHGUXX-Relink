// Runtime Mod virtual buttons: registry + hit test + per-finger capture + gamepad button bits. See touch_buttons.h.
#include "touch_buttons.h"

#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hle/input.h"

enum { MAX_FINGERS = 16 };

typedef struct {
    int used, handle, owner, visible, down_count;
    unsigned edge;  // pressed since the last state read
    float x, y, size, opacity;
    char label[TOUCH_BUTTON_LABEL_MAX];
    char buttons[TOUCH_BUTTON_TEXT_MAX];
    uint64_t mask;
} Button;

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static Button g_btn[TOUCH_BUTTON_MAX];
static int g_next_handle = 1;
static struct { int used, finger, handle; } g_fingers[MAX_FINGERS];
static int g_pointer_handle;

static const struct { const char *name; int bit; } g_names[] = {
    {"A", BTN_A}, {"B", BTN_B}, {"X", BTN_X}, {"Y", BTN_Y},
    {"L", BTN_L}, {"R", BTN_R}, {"ZL", BTN_ZL}, {"ZR", BTN_ZR},
    {"PLUS", BTN_PLUS}, {"MINUS", BTN_MINUS},
    {"UP", BTN_UP}, {"DOWN", BTN_DOWN}, {"LEFT", BTN_LEFT}, {"RIGHT", BTN_RIGHT},
    {"L3", BTN_LSTICK}, {"R3", BTN_RSTICK},
};

bool touch_buttons_parse(const char *text, uint64_t *mask, char *canon, size_t canon_size) {
    uint64_t m = 0;
    char out[TOUCH_BUTTON_TEXT_MAX];
    size_t n = 0;
    out[0] = 0;
    if (!text) text = "";
    const char *p = text;
    while (*p) {
        while (*p && (isspace((unsigned char)*p) || *p == ',' || *p == '+')) p++;
        if (!*p) break;
        const char *s = p;
        while (*p && !isspace((unsigned char)*p) && *p != ',' && *p != '+') p++;
        size_t len = (size_t)(p - s);
        if (len >= 16) return false;
        char tok[16];
        for (size_t i = 0; i < len; i++) tok[i] = (char)toupper((unsigned char)s[i]);
        tok[len] = 0;
        int bit = -1;
        for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++)
            if (!strcmp(tok, g_names[i].name)) { bit = g_names[i].bit; break; }
        if (bit < 0) return false;
        if (m & (1ull << bit)) {  // duplicate token: harmless, keep one
            continue;
        }
        m |= 1ull << bit;
        size_t need = strlen(tok) + (n ? 1 : 0);
        if (n + need + 1 > sizeof out) return false;
        if (n) out[n++] = '+';
        memcpy(out + n, tok, strlen(tok)); n += strlen(tok); out[n] = 0;
    }
    if (mask) *mask = m;
    if (canon && canon_size) snprintf(canon, canon_size, "%s", out);
    return true;
}

static bool valid_spec(const RmTouchButtonSpec *s) {
    if (!s || !isfinite(s->x) || !isfinite(s->y) || !isfinite(s->size) || !isfinite(s->opacity)) return false;
    if (s->x < 0.0f || s->x > 1.0f || s->y < 0.0f || s->y > 1.0f) return false;
    if (s->size < 0.02f || s->size > 0.90f) return false;
    if (s->opacity < 0.0f || s->opacity > 1.0f) return false;
    size_t ll = strlen(s->label);
    if (ll < 1 || ll >= TOUCH_BUTTON_LABEL_MAX) return false;
    for (size_t i = 0; i < ll; i++) if ((unsigned char)s->label[i] < 0x20) return false;
    uint64_t m; char canon[TOUCH_BUTTON_TEXT_MAX];
    if (!touch_buttons_parse(s->buttons, &m, canon, sizeof canon)) return false;
    return true;
}

static Button *find_locked(const void *owner, int handle) {
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++)
        if (g_btn[i].used && g_btn[i].handle == handle && g_btn[i].owner == (int)(intptr_t)owner) return &g_btn[i];
    return NULL;
}

static int add_locked(const void *owner, const RmTouchButtonSpec *spec, const char *canon, uint64_t mask) {
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++) {
        if (g_btn[i].used) continue;
        Button *b = &g_btn[i];
        memset(b, 0, sizeof *b);
        b->used = 1;
        b->handle = g_next_handle++;
        if (g_next_handle <= 0) g_next_handle = 1;
        b->owner = (int)(intptr_t)owner;
        b->visible = spec->visible ? 1 : 0;
        b->x = spec->x, b->y = spec->y, b->size = spec->size, b->opacity = spec->opacity;
        snprintf(b->label, sizeof b->label, "%s", spec->label);
        snprintf(b->buttons, sizeof b->buttons, "%s", canon);
        b->mask = mask;
        return b->handle;
    }
    return 0;
}

int touch_buttons_add(const void *owner, const RmTouchButtonSpec *spec) {
    if (!valid_spec(spec)) return 0;
    uint64_t mask; char canon[TOUCH_BUTTON_TEXT_MAX];
    if (!touch_buttons_parse(spec->buttons, &mask, canon, sizeof canon)) return 0;
    pthread_mutex_lock(&g_mu);
    int h = add_locked(owner, spec, canon, mask);
    pthread_mutex_unlock(&g_mu);
    return h;
}

int touch_buttons_set(const void *owner, int handle, const RmTouchButtonSpec *spec) {
    if (!valid_spec(spec)) return -1;
    uint64_t mask; char canon[TOUCH_BUTTON_TEXT_MAX];
    if (!touch_buttons_parse(spec->buttons, &mask, canon, sizeof canon)) return -1;
    pthread_mutex_lock(&g_mu);
    Button *b = find_locked(owner, handle);
    if (!b) { pthread_mutex_unlock(&g_mu); return -1; }
    b->visible = spec->visible ? 1 : 0;
    b->x = spec->x, b->y = spec->y, b->size = spec->size, b->opacity = spec->opacity;
    snprintf(b->label, sizeof b->label, "%s", spec->label);
    snprintf(b->buttons, sizeof b->buttons, "%s", canon);
    b->mask = mask;
    pthread_mutex_unlock(&g_mu);
    return 0;
}

int touch_buttons_remove(const void *owner, int handle) {
    pthread_mutex_lock(&g_mu);
    Button *b = find_locked(owner, handle);
    if (!b) { pthread_mutex_unlock(&g_mu); return -1; }
    for (int i = 0; i < MAX_FINGERS; i++)
        if (g_fingers[i].used && g_fingers[i].handle == handle) g_fingers[i].used = 0;
    if (g_pointer_handle == handle) g_pointer_handle = 0;
    memset(b, 0, sizeof *b);
    pthread_mutex_unlock(&g_mu);
    return 0;
}

static void view_locked(const Button *b, RmTouchButtonView *v) {
    memset(v, 0, sizeof *v);
    v->handle = b->handle, v->owner = b->owner;
    v->x = b->x, v->y = b->y, v->size = b->size, v->opacity = b->opacity;
    v->visible = b->visible, v->down = b->down_count > 0 ? 1 : 0, v->pressed = b->edge ? 1 : 0;
    snprintf(v->label, sizeof v->label, "%s", b->label);
    snprintf(v->buttons, sizeof v->buttons, "%s", b->buttons);
    v->mask = b->mask;
}

int touch_buttons_state(const void *owner, int handle, int *down, int *pressed, int *visible) {
    pthread_mutex_lock(&g_mu);
    Button *b = find_locked(owner, handle);
    if (!b) { pthread_mutex_unlock(&g_mu); return -1; }
    if (down) *down = b->down_count > 0;
    if (pressed) *pressed = b->edge ? 1 : 0;
    if (visible) *visible = b->visible;
    b->edge = 0;  // the edge is consumed by the read
    pthread_mutex_unlock(&g_mu);
    return 0;
}

int touch_buttons_get(const void *owner, int handle, RmTouchButtonView *out) {
    pthread_mutex_lock(&g_mu);
    Button *b = find_locked(owner, handle);
    if (!b) { pthread_mutex_unlock(&g_mu); return -1; }
    if (out) view_locked(b, out);
    pthread_mutex_unlock(&g_mu);
    return 0;
}

void touch_buttons_drop_owner(const void *owner) {
    pthread_mutex_lock(&g_mu);
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++) {
        if (!g_btn[i].used || g_btn[i].owner != (int)(intptr_t)owner) continue;
        int h = g_btn[i].handle;
        for (int f = 0; f < MAX_FINGERS; f++)
            if (g_fingers[f].used && g_fingers[f].handle == h) g_fingers[f].used = 0;
        if (g_pointer_handle == h) g_pointer_handle = 0;
        memset(&g_btn[i], 0, sizeof g_btn[i]);
    }
    pthread_mutex_unlock(&g_mu);
}

void touch_buttons_reset_all(void) {
    pthread_mutex_lock(&g_mu);
    memset(g_btn, 0, sizeof g_btn);
    memset(g_fingers, 0, sizeof g_fingers);
    g_pointer_handle = 0;
    pthread_mutex_unlock(&g_mu);
}

static int hit_locked(float x, float y, float aspect) {
    if (!isfinite(x) || !isfinite(y) || !(aspect > 0.0f) || !isfinite(aspect)) return 0;
    int best = 0, best_handle = -1;
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++) {
        const Button *b = &g_btn[i];
        if (!b->used || !b->visible) continue;
        float dx = (x - b->x) * aspect, dy = y - b->y, r = b->size * 0.5f;
        if (dx * dx + dy * dy <= r * r && b->handle > best_handle) best = b->handle, best_handle = b->handle;
    }
    return best;
}

int touch_buttons_hit(float x, float y, float aspect) {
    pthread_mutex_lock(&g_mu);
    int h = hit_locked(x, y, aspect);
    pthread_mutex_unlock(&g_mu);
    return h;
}

static Button *handle_locked(int handle) {
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++)
        if (g_btn[i].used && g_btn[i].handle == handle) return &g_btn[i];
    return NULL;
}

static void press_locked(Button *b) {
    if (__atomic_add_fetch(&b->down_count, 1, __ATOMIC_RELAXED) == 1) b->edge = 1;
}
static void release_locked(Button *b) {
    if (b->down_count > 0) __atomic_sub_fetch(&b->down_count, 1, __ATOMIC_RELAXED);
}

bool touch_buttons_finger_down(int finger, float x, float y, float aspect) {
    pthread_mutex_lock(&g_mu);
    for (int i = 0; i < MAX_FINGERS; i++)
        if (g_fingers[i].used && g_fingers[i].finger == finger) { pthread_mutex_unlock(&g_mu); return true; }
    int h = hit_locked(x, y, aspect);
    if (!h) { pthread_mutex_unlock(&g_mu); return false; }
    Button *b = handle_locked(h);
    int slot = -1;
    for (int i = 0; i < MAX_FINGERS && slot < 0; i++) if (!g_fingers[i].used) slot = i;
    if (b && slot >= 0) {
        g_fingers[slot].used = 1; g_fingers[slot].finger = finger, g_fingers[slot].handle = h;
        press_locked(b);
    }
    pthread_mutex_unlock(&g_mu);
    return true;
}

bool touch_buttons_finger_motion(int finger, float x, float y, float aspect) {
    (void)x; (void)y; (void)aspect;
    pthread_mutex_lock(&g_mu);
    bool held = false;
    for (int i = 0; i < MAX_FINGERS; i++)
        if (g_fingers[i].used && g_fingers[i].finger == finger) { held = true; break; }
    pthread_mutex_unlock(&g_mu);
    return held;
}

bool touch_buttons_finger_up(int finger, float x, float y, float aspect, bool cancel) {
    (void)x; (void)y; (void)aspect; (void)cancel;
    pthread_mutex_lock(&g_mu);
    bool held = false;
    for (int i = 0; i < MAX_FINGERS; i++) {
        if (!g_fingers[i].used || g_fingers[i].finger != finger) continue;
        int h = g_fingers[i].handle;
        g_fingers[i].used = 0;
        Button *b = handle_locked(h);
        if (b) release_locked(b);
        held = true;
        break;
    }
    pthread_mutex_unlock(&g_mu);
    return held;
}

bool touch_buttons_pointer_down(float x, float y, float aspect) {
    pthread_mutex_lock(&g_mu);
    if (g_pointer_handle) { pthread_mutex_unlock(&g_mu); return true; }
    int h = hit_locked(x, y, aspect);
    Button *b = h ? handle_locked(h) : NULL;
    if (b) { g_pointer_handle = h; press_locked(b); }
    pthread_mutex_unlock(&g_mu);
    return b != NULL;
}

bool touch_buttons_pointer_up(void) {
    pthread_mutex_lock(&g_mu);
    if (!g_pointer_handle) { pthread_mutex_unlock(&g_mu); return false; }
    int h = g_pointer_handle;
    g_pointer_handle = 0;
    Button *b = handle_locked(h);
    if (b) release_locked(b);
    pthread_mutex_unlock(&g_mu);
    return true;
}

bool touch_buttons_pointer_active(void) {
    pthread_mutex_lock(&g_mu);
    bool a = g_pointer_handle != 0;
    pthread_mutex_unlock(&g_mu);
    return a;
}

void touch_buttons_reset_input(void) {
    pthread_mutex_lock(&g_mu);
    memset(g_fingers, 0, sizeof g_fingers);
    g_pointer_handle = 0;
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++) if (g_btn[i].used) g_btn[i].down_count = 0, g_btn[i].edge = 0;
    pthread_mutex_unlock(&g_mu);
}

uint64_t touch_buttons_bits(void) {
    uint64_t m = 0;
    pthread_mutex_lock(&g_mu);
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++)
        if (g_btn[i].used && g_btn[i].down_count > 0) m |= g_btn[i].mask;
    pthread_mutex_unlock(&g_mu);
    return m;
}

int touch_buttons_count(void) {
    int n = 0;
    pthread_mutex_lock(&g_mu);
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX; i++) if (g_btn[i].used) n++;
    pthread_mutex_unlock(&g_mu);
    return n;
}

int touch_buttons_list(RmTouchButtonView *out, int max) {
    int n = 0;
    pthread_mutex_lock(&g_mu);
    for (unsigned i = 0; i < TOUCH_BUTTON_MAX && n < max; i++)
        if (g_btn[i].used) view_locked(&g_btn[i], &out[n++]);
    pthread_mutex_unlock(&g_mu);
    return n;
}
