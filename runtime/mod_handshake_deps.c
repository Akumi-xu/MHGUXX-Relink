// Minimal multiplayer handshake dependency model (B4-min slice 2a). Pure C99: no OS/network/clock/game/UI/file
// dependency, no global mutable state, no heap allocation. See runtime/mod_handshake_deps.h and
// docs/RUNTIME-MODS-ABI-V18-HANDSHAKE.md §4.4.
#include "mod_handshake_deps.h"

#include <string.h>

/* ---- small shared helpers ------------------------------------------------------------------------ */

static bool key_char_ok(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
           c == ':' || c == '/' || c == '-';
}

/* True when `key` is 1..RMHS_KEY_MAX bytes of [A-Za-z0-9._:/-] with a NUL inside the fixed array. */
static bool key_valid(const char *key) {
    size_t i;
    for (i = 0; i <= RMHS_KEY_MAX; i++) {
        unsigned char c = (unsigned char)key[i];
        if (c == 0)
            return i > 0;
        if (i == RMHS_KEY_MAX)
            return false;
        if (!key_char_ok(c))
            return false;
    }
    return false;
}

/* Bounded copy from a (possibly non-NUL-terminated) fixed source buffer; always NUL-terminates. */
static void copy_str(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (!cap)
        return;
    if (src) {
        while (i + 1 < cap && src[i] != 0) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = 0;
}

static bool dep_valid(const RmHsDep *d) {
    if (!d)
        return false;
    if (d->category < RMHS_CAT_QUEST || d->category > RMHS_CAT_REWARD)
        return false;
    if (d->flags & (uint8_t)~RMHS_DEP_FLAGS_KNOWN)
        return false;
    if ((d->flags & RMHS_DEP_REQUIRED) && (d->flags & RMHS_DEP_COSMETIC))
        return false;
    if (d->key[0] != 0) {
        if (!key_valid(d->key))
            return false;
    } else if (d->flags & RMHS_DEP_KEY_RESOLVED) {
        return false;
    }
    if (d->id == 0 && d->key[0] == 0)
        return false;
    return true;
}

/* ---- content kinds and category mapping ---------------------------------------------------------- */

static const char *const KIND_NAMES[] = {"?",           "item",       "equipment", "trait",  "monster",
                                         "quest",       "map",        "recipe",    "custom", "weapon_piece",
                                         "style_id",    "weapon_type", "model_id", "icon_slot"};

const char *rm_hs_kind_name(uint8_t kind) {
    if (kind >= (uint8_t)(sizeof KIND_NAMES / sizeof KIND_NAMES[0]))
        return "?";
    return KIND_NAMES[kind];
}

bool rm_hs_kind_from_name(const char *name, uint8_t *out) {
    uint8_t i;
    if (!name || !out)
        return false;
    for (i = 1; i < (uint8_t)(sizeof KIND_NAMES / sizeof KIND_NAMES[0]); i++) {
        if (strcmp(name, KIND_NAMES[i]) == 0) {
            *out = i;
            return true;
        }
    }
    return false;
}

static const char *const CAT_NAMES[] = {"?", "quest", "species", "map", "behavior", "equipment", "reward"};

static uint8_t category_from_name(const char *name) {
    uint8_t i;
    if (!name)
        return 0;
    for (i = 1; i <= RMHS_CAT_REWARD; i++) {
        if (strcmp(name, CAT_NAMES[i]) == 0)
            return i;
    }
    return 0;
}

/* Canonical content kind implied by a wire category (NONE = not derivable: behavior, equipment, reward). */
static uint8_t kind_for_category(uint8_t category) {
    switch (category) {
    case RMHS_CAT_QUEST:
        return RMHS_KIND_QUEST;
    case RMHS_CAT_MAP:
        return RMHS_KIND_MAP;
    case RMHS_CAT_SPECIES:
        return RMHS_KIND_MONSTER;
    default:
        return RMHS_KIND_NONE;
    }
}

/* ---- bounded JSON reader for content_meta (top-level "online" only) ------------------------------ */

/* Return codes of the internal JSON routines: 0 = ok, -1 = syntax/invalid JSON (the whole document is tolerated
 * as non-JSON -> present=false), -2 = valid JSON but an invalid known-field value/type/range/limit (-> MALFORMED). */
typedef struct JCur {
    const char *s;
    size_t len;
    size_t pos;
    int depth;
} JCur;

static void j_ws(JCur *p) {
    while (p->pos < p->len) {
        char c = p->s[p->pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
            p->pos++;
        else
            break;
    }
}

static int j_hexval(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Skip a JSON string (syntax only; no decoding). */
static int j_skip_string(JCur *p) {
    if (p->pos >= p->len || p->s[p->pos] != '"')
        return -1;
    p->pos++;
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos++];
        if (c == '"')
            return 0;
        if (c < 0x20)
            return -1;
        if (c == '\\') {
            unsigned char e;
            int k;
            if (p->pos >= p->len)
                return -1;
            e = (unsigned char)p->s[p->pos++];
            if (e == '"' || e == '\\' || e == '/' || e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't')
                continue;
            if (e == 'u') {
                for (k = 0; k < 4; k++) {
                    if (p->pos >= p->len || j_hexval(p->s[p->pos]) < 0)
                        return -1;
                    p->pos++;
                }
                continue;
            }
            return -1;
        }
    }
    return -1;
}

/* Validate/skip a JSON number. */
static int j_skip_number(JCur *p) {
    size_t i = p->pos;
    if (i < p->len && p->s[i] == '-')
        i++;
    if (i >= p->len)
        return -1;
    if (p->s[i] == '0') {
        i++;
    } else if (p->s[i] >= '1' && p->s[i] <= '9') {
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9')
            i++;
    } else {
        return -1;
    }
    if (i < p->len && p->s[i] == '.') {
        i++;
        if (i >= p->len || p->s[i] < '0' || p->s[i] > '9')
            return -1;
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9')
            i++;
    }
    if (i < p->len && (p->s[i] == 'e' || p->s[i] == 'E')) {
        i++;
        if (i < p->len && (p->s[i] == '+' || p->s[i] == '-'))
            i++;
        if (i >= p->len || p->s[i] < '0' || p->s[i] > '9')
            return -1;
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9')
            i++;
    }
    p->pos = i;
    return 0;
}

/* Validate/skip any JSON value (used for unknown fields; forward compatible). */
static int j_skip_value(JCur *p) {
    j_ws(p);
    if (p->pos >= p->len)
        return -1;
    switch (p->s[p->pos]) {
    case '{': {
        p->pos++;
        if (p->depth + 1 > (int)RMHS_ONLINE_JSON_DEPTH)
            return -1;
        p->depth++;
        j_ws(p);
        if (p->pos < p->len && p->s[p->pos] == '}') {
            p->pos++;
            p->depth--;
            return 0;
        }
        for (;;) {
            int rc;
            j_ws(p);
            rc = j_skip_string(p);
            if (rc != 0) {
                p->depth--;
                return rc;
            }
            j_ws(p);
            if (p->pos >= p->len || p->s[p->pos] != ':') {
                p->depth--;
                return -1;
            }
            p->pos++;
            rc = j_skip_value(p);
            if (rc != 0) {
                p->depth--;
                return rc;
            }
            j_ws(p);
            if (p->pos >= p->len) {
                p->depth--;
                return -1;
            }
            if (p->s[p->pos] == ',') {
                p->pos++;
                continue;
            }
            if (p->s[p->pos] == '}') {
                p->pos++;
                p->depth--;
                return 0;
            }
            p->depth--;
            return -1;
        }
    }
    case '[': {
        p->pos++;
        if (p->depth + 1 > (int)RMHS_ONLINE_JSON_DEPTH)
            return -1;
        p->depth++;
        j_ws(p);
        if (p->pos < p->len && p->s[p->pos] == ']') {
            p->pos++;
            p->depth--;
            return 0;
        }
        for (;;) {
            int rc = j_skip_value(p);
            if (rc != 0) {
                p->depth--;
                return rc;
            }
            j_ws(p);
            if (p->pos >= p->len) {
                p->depth--;
                return -1;
            }
            if (p->s[p->pos] == ',') {
                p->pos++;
                continue;
            }
            if (p->s[p->pos] == ']') {
                p->pos++;
                p->depth--;
                return 0;
            }
            p->depth--;
            return -1;
        }
    }
    case '"':
        return j_skip_string(p);
    case 't':
        if (p->len - p->pos >= 4 && memcmp(p->s + p->pos, "true", 4) == 0) {
            p->pos += 4;
            return 0;
        }
        return -1;
    case 'f':
        if (p->len - p->pos >= 5 && memcmp(p->s + p->pos, "false", 5) == 0) {
            p->pos += 5;
            return 0;
        }
        return -1;
    case 'n':
        if (p->len - p->pos >= 4 && memcmp(p->s + p->pos, "null", 4) == 0) {
            p->pos += 4;
            return 0;
        }
        return -1;
    default:
        if (p->s[p->pos] == '-' || (p->s[p->pos] >= '0' && p->s[p->pos] <= '9'))
            return j_skip_number(p);
        return -1;
    }
}

/* Decode a JSON string into `out` (cap bytes incl. NUL). `overflowed` is set when the decoded value does not fit
 * (out then holds an empty string). -2 is returned for a decoded NUL, which no known field accepts. */
static int j_string(JCur *p, char *out, size_t cap, bool *overflowed) {
    size_t n = 0;
    bool ov = false;
    if (overflowed)
        *overflowed = false;
    if (p->pos >= p->len || p->s[p->pos] != '"')
        return -1;
    p->pos++;
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos++];
        if (c == '"') {
            if (ov) {
                if (overflowed)
                    *overflowed = true;
                if (cap)
                    out[0] = 0;
            } else {
                if (n < cap) {
                    out[n] = 0;
                } else {
                    if (overflowed)
                        *overflowed = true;
                    if (cap)
                        out[0] = 0;
                }
            }
            return 0;
        }
        if (c < 0x20)
            return -1;
        if (c == '\\') {
            unsigned char e;
            unsigned char seq[3];
            size_t seqn = 1;
            int k;
            if (p->pos >= p->len)
                return -1;
            e = (unsigned char)p->s[p->pos++];
            switch (e) {
            case '"':
            case '\\':
            case '/':
                seq[0] = e;
                break;
            case 'b':
                seq[0] = '\b';
                break;
            case 'f':
                seq[0] = '\f';
                break;
            case 'n':
                seq[0] = '\n';
                break;
            case 'r':
                seq[0] = '\r';
                break;
            case 't':
                seq[0] = '\t';
                break;
            case 'u': {
                unsigned v = 0;
                if (p->len - p->pos < 4)
                    return -1;
                for (k = 0; k < 4; k++) {
                    int h = j_hexval(p->s[p->pos + (size_t)k]);
                    if (h < 0)
                        return -1;
                    v = (v << 4) | (unsigned)h;
                }
                p->pos += 4;
                if (v == 0)
                    return -2; /* NUL never valid in a known string */
                if (v < 0x80) {
                    seq[0] = (unsigned char)v;
                } else if (v < 0x800) {
                    seq[0] = (unsigned char)(0xC0u | (v >> 6));
                    seq[1] = (unsigned char)(0x80u | (v & 0x3Fu));
                    seqn = 2;
                } else {
                    /* Also used for surrogate code units: known fields are ASCII-only, so any non-ASCII byte will
                     * fail validation deterministically instead of needing full UTF-16 pairing. */
                    seq[0] = (unsigned char)(0xE0u | (v >> 12));
                    seq[1] = (unsigned char)(0x80u | ((v >> 6) & 0x3Fu));
                    seq[2] = (unsigned char)(0x80u | (v & 0x3Fu));
                    seqn = 3;
                }
                break;
            }
            default:
                return -1;
            }
            for (k = 0; k < (int)seqn; k++) {
                if (!ov) {
                    if (n + 1 < cap)
                        out[n++] = (char)seq[k];
                    else
                        ov = true;
                }
            }
            continue;
        }
        if (!ov) {
            if (n + 1 < cap)
                out[n++] = (char)c;
            else
                ov = true;
        }
    }
    return -1;
}

/* Read an object member key. `fits` false => decoded key too long to be any known field (treated as unknown). */
static int j_read_key(JCur *p, char *key, size_t cap, bool *fits) {
    int rc;
    *fits = false;
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '"')
        return -1;
    rc = j_string(p, key, cap, fits);
    if (rc != 0)
        return rc;
    *fits = !*fits;
    return 0;
}

/* Unsigned integer literal (no sign, fraction or exponent; range 0..maxv). Returns 0, -1 syntax, -2 wrong type/range. */
static int j_parse_uint(JCur *p, uint32_t maxv, uint32_t *out) {
    size_t i;
    bool neg = false, nonint = false, overflow = false;
    uint64_t v = 0;
    j_ws(p);
    if (p->pos >= p->len)
        return -1;
    i = p->pos;
    if (p->s[i] == '-') {
        neg = true;
        i++;
    }
    if (i >= p->len)
        return -1;
    if (p->s[i] == '0') {
        i++;
    } else if (p->s[i] >= '1' && p->s[i] <= '9') {
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9') {
            if (!overflow) {
                if (v > 4294967295ULL / 10ULL) {
                    overflow = true;
                } else {
                    v = v * 10ULL + (uint64_t)(p->s[i] - '0');
                    if (v > 4294967295ULL)
                        overflow = true;
                }
            }
            i++;
        }
    } else {
        return -1;
    }
    if (i < p->len && p->s[i] == '.') {
        nonint = true;
        i++;
        if (i >= p->len || p->s[i] < '0' || p->s[i] > '9')
            return -1;
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9')
            i++;
    }
    if (i < p->len && (p->s[i] == 'e' || p->s[i] == 'E')) {
        nonint = true;
        i++;
        if (i < p->len && (p->s[i] == '+' || p->s[i] == '-'))
            i++;
        if (i >= p->len || p->s[i] < '0' || p->s[i] > '9')
            return -1;
        while (i < p->len && p->s[i] >= '0' && p->s[i] <= '9')
            i++;
    }
    p->pos = i;
    if (neg || nonint || overflow || v > (uint64_t)maxv)
        return -2;
    *out = (uint32_t)v;
    return 0;
}

/* Boolean literal. -2 for a valid non-boolean value (wrong type). */
static int j_parse_bool(JCur *p, bool *out) {
    j_ws(p);
    if (p->pos >= p->len)
        return -1;
    if (p->s[p->pos] == 't') {
        if (p->len - p->pos >= 4 && memcmp(p->s + p->pos, "true", 4) == 0) {
            p->pos += 4;
            *out = true;
            return 0;
        }
        return -1;
    }
    if (p->s[p->pos] == 'f') {
        if (p->len - p->pos >= 5 && memcmp(p->s + p->pos, "false", 5) == 0) {
            p->pos += 5;
            *out = false;
            return 0;
        }
        return -1;
    }
    return -2;
}

/* Known string value into `out`; -2 for overflow/NUL; syntax as usual. */
static int j_parse_known_string(JCur *p, char *out, size_t cap) {
    bool ov = false;
    int rc = j_string(p, out, cap, &ov);
    if (rc != 0)
        return rc;
    if (ov)
        return -2;
    return 0;
}

/* ---- online declaration parser ------------------------------------------------------------------- */

static int parse_formats(JCur *p, RmHsFormatReq *f) {
    char key[32];
    bool fits;
    unsigned seen = 0;
    int rc;
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '{')
        return -2;
    p->pos++;
    memset(f, 0, sizeof *f);
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        return 0;
    }
    for (;;) {
        j_ws(p);
        rc = j_read_key(p, key, sizeof key, &fits);
        if (rc != 0)
            return rc;
        j_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':')
            return -1;
        p->pos++;
        if (!fits) {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "content_v2") == 0) {
            if (seen & 1u)
                return -2;
            seen |= 1u;
            rc = j_parse_bool(p, &f->content_v2);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "wid_min") == 0 || strcmp(key, "save_min") == 0 || strcmp(key, "icon_min") == 0) {
            uint32_t v = 0;
            unsigned bit = strcmp(key, "wid_min") == 0 ? 2u : (strcmp(key, "save_min") == 0 ? 4u : 8u);
            if (seen & bit)
                return -2;
            seen |= bit;
            rc = j_parse_uint(p, RMHS_ONLINE_FMT_U8_MAX, &v);
            if (rc != 0)
                return rc;
            if (bit == 2u)
                f->wid_min = (uint8_t)v;
            else if (bit == 4u)
                f->save_min = (uint8_t)v;
            else
                f->icon_min = (uint8_t)v;
        } else {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        }
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == '}') {
            p->pos++;
            return 0;
        }
        return -1;
    }
}

static int parse_requires_item(JCur *p, RmHsOnlineReq *r) {
    char key[32];
    char text[32];
    char skey[RMHS_KEY_MAX + 1];
    bool fits;
    bool has_cat = false, has_flags = false, has_req = false, has_cos = false, has_key = false, has_gid = false,
         has_id = false, has_kind = false, has_ver = false;
    bool req_val = false, cos_val = false;
    uint32_t flags_val = 0, guest_id = 0, id = 0, version = 0;
    uint8_t cat = 0, kind = RMHS_KIND_NONE;
    unsigned seen = 0;
    int rc;

    memset(r, 0, sizeof *r);
    memset(skey, 0, sizeof skey);
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '{')
        return -2;
    p->pos++;
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        return -2; /* empty item: missing category */
    }
    for (;;) {
        j_ws(p);
        rc = j_read_key(p, key, sizeof key, &fits);
        if (rc != 0)
            return rc;
        j_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':')
            return -1;
        p->pos++;
        if (!fits) {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "category") == 0) {
            if (seen & 1u)
                return -2;
            seen |= 1u;
            rc = j_parse_known_string(p, text, sizeof text);
            if (rc != 0)
                return rc;
            cat = category_from_name(text);
            if (cat == 0)
                return -2;
            has_cat = true;
        } else if (strcmp(key, "flags") == 0) {
            if (seen & 2u)
                return -2;
            seen |= 2u;
            rc = j_parse_uint(p, 7u, &flags_val);
            if (rc != 0)
                return rc;
            has_flags = true;
        } else if (strcmp(key, "required") == 0) {
            if (seen & 4u)
                return -2;
            seen |= 4u;
            rc = j_parse_bool(p, &req_val);
            if (rc != 0)
                return rc;
            has_req = true;
        } else if (strcmp(key, "cosmetic") == 0) {
            if (seen & 8u)
                return -2;
            seen |= 8u;
            rc = j_parse_bool(p, &cos_val);
            if (rc != 0)
                return rc;
            has_cos = true;
        } else if (strcmp(key, "key") == 0) {
            if (seen & 16u)
                return -2;
            seen |= 16u;
            rc = j_parse_known_string(p, skey, sizeof skey);
            if (rc != 0)
                return rc;
            if (!key_valid(skey))
                return -2;
            has_key = true;
        } else if (strcmp(key, "guest_id") == 0) {
            if (seen & 32u)
                return -2;
            seen |= 32u;
            rc = j_parse_uint(p, 0xffffffffu, &guest_id);
            if (rc != 0)
                return rc;
            if (guest_id == 0)
                return -2;
            has_gid = true;
        } else if (strcmp(key, "id") == 0) {
            if (seen & 64u)
                return -2;
            seen |= 64u;
            rc = j_parse_uint(p, 0xffffffffu, &id);
            if (rc != 0)
                return rc;
            if (id == 0)
                return -2;
            has_id = true;
        } else if (strcmp(key, "kind") == 0) {
            if (seen & 128u)
                return -2;
            seen |= 128u;
            rc = j_parse_known_string(p, text, sizeof text);
            if (rc != 0)
                return rc;
            if (!rm_hs_kind_from_name(text, &kind))
                return -2;
            has_kind = true;
        } else if (strcmp(key, "version") == 0) {
            if (seen & 256u)
                return -2;
            seen |= 256u;
            rc = j_parse_uint(p, 0xffffffffu, &version);
            if (rc != 0)
                return rc;
            has_ver = true;
        } else {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        }
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == '}') {
            p->pos++;
            break;
        }
        return -1;
    }

    if (!has_cat)
        return -2;
    {
        bool req, cos;
        if (has_flags) {
            if ((flags_val & 3u) == 3u)
                return -2;
            req = (flags_val & 1u) != 0;
            cos = (flags_val & 2u) != 0;
            if (has_req && req_val != req)
                return -2;
            if (has_cos && cos_val != cos)
                return -2;
            if ((flags_val & 4u) != 0 && !has_key)
                return -2;
        } else {
            req = has_req ? req_val : true;
            cos = has_cos ? cos_val : false;
            if (req && cos)
                return -2;
        }
        if (cat == RMHS_CAT_BEHAVIOR) {
            if (!has_key || !has_ver || version == 0 || has_gid || has_id || has_kind)
                return -2;
        } else {
            uint8_t dk = kind_for_category(cat);
            if (!has_key && !has_gid && !has_id)
                return -2;
            if (has_id) {
                if (dk != RMHS_KIND_NONE) {
                    if (has_kind && kind != dk)
                        return -2;
                } else if (!has_kind) {
                    return -2; /* equipment/reward (kind,id) needs an explicit kind */
                }
            } else if (has_kind && dk != RMHS_KIND_NONE && kind != dk) {
                return -2;
            }
        }
        r->category = cat;
        r->flags = (uint8_t)((req ? RMHS_DEP_REQUIRED : 0u) | (cos ? RMHS_DEP_COSMETIC : 0u));
        r->kind = kind;
    }
    copy_str(r->key, sizeof r->key, skey);
    r->guest_id = guest_id;
    r->id = id;
    r->version = version;
    return 0;
}

static int parse_requires_array(JCur *p, RmHsOnline *out) {
    int rc;
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '[')
        return -2;
    p->pos++;
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') {
        p->pos++;
        return 0;
    }
    for (;;) {
        if (out->requires_count >= RMHS_ONLINE_MAX_REQUIRES)
            return -2;
        rc = parse_requires_item(p, &out->requires[out->requires_count]);
        if (rc != 0)
            return rc;
        out->requires_count++;
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == ']') {
            p->pos++;
            return 0;
        }
        return -1;
    }
}

static int parse_provides_item(JCur *p, RmHsOnlineProvide *pr) {
    char key[32];
    char text[32];
    char skey[RMHS_KEY_MAX + 1];
    bool fits;
    bool has_cat = false, has_key = false, has_ver = false;
    uint32_t version = 0;
    uint8_t cat = 0;
    unsigned seen = 0;
    int rc;

    memset(pr, 0, sizeof *pr);
    memset(skey, 0, sizeof skey);
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '{')
        return -2;
    p->pos++;
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        return -2;
    }
    for (;;) {
        j_ws(p);
        rc = j_read_key(p, key, sizeof key, &fits);
        if (rc != 0)
            return rc;
        j_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':')
            return -1;
        p->pos++;
        if (!fits) {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "category") == 0) {
            if (seen & 1u)
                return -2;
            seen |= 1u;
            rc = j_parse_known_string(p, text, sizeof text);
            if (rc != 0)
                return rc;
            cat = category_from_name(text);
            if (cat == 0)
                return -2;
            has_cat = true;
        } else if (strcmp(key, "key") == 0) {
            if (seen & 2u)
                return -2;
            seen |= 2u;
            rc = j_parse_known_string(p, skey, sizeof skey);
            if (rc != 0)
                return rc;
            if (!key_valid(skey))
                return -2;
            has_key = true;
        } else if (strcmp(key, "version") == 0) {
            if (seen & 4u)
                return -2;
            seen |= 4u;
            rc = j_parse_uint(p, 0xffffffffu, &version);
            if (rc != 0)
                return rc;
            has_ver = true;
        } else {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        }
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == '}') {
            p->pos++;
            break;
        }
        return -1;
    }
    /* v1: online.provides only declares behavior protocols; content providers come from claims + mapping. */
    if (!has_cat || cat != RMHS_CAT_BEHAVIOR || !has_key || !has_ver || version == 0)
        return -2;
    pr->category = RMHS_CAT_BEHAVIOR;
    copy_str(pr->key, sizeof pr->key, skey);
    pr->version = version;
    return 0;
}

static int parse_provides_array(JCur *p, RmHsOnline *out) {
    int rc;
    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '[')
        return -2;
    p->pos++;
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') {
        p->pos++;
        return 0;
    }
    for (;;) {
        if (out->provides_count >= RMHS_ONLINE_MAX_PROVIDES)
            return -2;
        rc = parse_provides_item(p, &out->provides[out->provides_count]);
        if (rc != 0)
            return rc;
        out->provides_count++;
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == ']') {
            p->pos++;
            return 0;
        }
        return -1;
    }
}

static int parse_online(JCur *p, RmHsOnline *out) {
    char key[32];
    bool fits;
    unsigned seen = 0;
    uint32_t guest_id = 0, version = 0;
    bool hit = false;
    int rc;

    j_ws(p);
    if (p->pos >= p->len || p->s[p->pos] != '{')
        return -2;
    p->pos++;
    j_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') {
        p->pos++;
        return 0;
    }
    for (;;) {
        j_ws(p);
        rc = j_read_key(p, key, sizeof key, &fits);
        if (rc != 0)
            return rc;
        j_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':')
            return -1;
        p->pos++;
        if (!fits) {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "guest_id") == 0) {
            if (seen & 1u)
                return -2;
            seen |= 1u;
            rc = j_parse_uint(p, 0xffffffffu, &guest_id);
            if (rc != 0)
                return rc;
            if (guest_id == 0)
                return -2;
        } else if (strcmp(key, "version") == 0) {
            if (seen & 2u)
                return -2;
            seen |= 2u;
            rc = j_parse_uint(p, 0xffffffffu, &version);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "hit_settlement") == 0) {
            if (seen & 4u)
                return -2;
            seen |= 4u;
            rc = j_parse_bool(p, &hit);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "formats") == 0) {
            if (seen & 8u)
                return -2;
            seen |= 8u;
            rc = parse_formats(p, &out->formats);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "requires") == 0) {
            if (seen & 16u)
                return -2;
            seen |= 16u;
            rc = parse_requires_array(p, out);
            if (rc != 0)
                return rc;
        } else if (strcmp(key, "provides") == 0) {
            if (seen & 32u)
                return -2;
            seen |= 32u;
            rc = parse_provides_array(p, out);
            if (rc != 0)
                return rc;
        } else {
            rc = j_skip_value(p);
            if (rc != 0)
                return rc;
        }
        j_ws(p);
        if (p->pos >= p->len)
            return -1;
        if (p->s[p->pos] == ',') {
            p->pos++;
            continue;
        }
        if (p->s[p->pos] == '}') {
            p->pos++;
            break;
        }
        return -1;
    }
    out->guest_id = guest_id;
    out->version = version;
    if (seen & 4u) {
        out->has_hit_settlement = true;
        out->hit_settlement = hit;
    }
    return 0;
}

int rm_hs_online_parse(const char *meta_json, RmHsOnline *out) {
    JCur p;
    size_t len = 0;
    bool seen_online = false;
    int rc;

    if (!out)
        return RMHS_ERR_ARG;
    memset(out, 0, sizeof *out);
    if (!meta_json)
        return RMHS_ERR_OK;
    while (len <= (size_t)RMHS_ONLINE_JSON_MAX && meta_json[len] != 0)
        len++;
    if (len > (size_t)RMHS_ONLINE_JSON_MAX)
        return RMHS_ERR_OK; /* too large to inspect: tolerated as absent */
    p.s = meta_json;
    p.len = len;
    p.pos = 0;
    p.depth = 0;
    j_ws(&p);
    if (p.pos >= p.len || p.s[p.pos] != '{')
        return RMHS_ERR_OK; /* non-JSON / non-object root: absent */
    p.pos++;
    j_ws(&p);
    if (p.pos < p.len && p.s[p.pos] == '}') {
        p.pos++;
    } else {
        for (;;) {
            char key[32];
            bool fits;
            j_ws(&p);
            rc = j_read_key(&p, key, sizeof key, &fits);
            if (rc == -1) {
                memset(out, 0, sizeof *out);
                return RMHS_ERR_OK;
            }
            if (rc == -2) {
                memset(out, 0, sizeof *out);
                return RMHS_ERR_MALFORMED;
            }
            j_ws(&p);
            if (p.pos >= p.len || p.s[p.pos] != ':') {
                memset(out, 0, sizeof *out);
                return RMHS_ERR_OK;
            }
            p.pos++;
            if (fits && strcmp(key, "online") == 0) {
                if (seen_online) {
                    memset(out, 0, sizeof *out);
                    return RMHS_ERR_MALFORMED; /* duplicate top-level online */
                }
                seen_online = true;
                rc = parse_online(&p, out);
                if (rc == -1) {
                    memset(out, 0, sizeof *out);
                    return RMHS_ERR_OK;
                }
                if (rc == -2) {
                    memset(out, 0, sizeof *out);
                    return RMHS_ERR_MALFORMED;
                }
                out->present = true;
            } else {
                rc = j_skip_value(&p);
                if (rc != 0) {
                    memset(out, 0, sizeof *out);
                    return RMHS_ERR_OK;
                }
            }
            j_ws(&p);
            if (p.pos >= p.len) {
                memset(out, 0, sizeof *out);
                return RMHS_ERR_OK;
            }
            if (p.s[p.pos] == ',') {
                p.pos++;
                continue;
            }
            if (p.s[p.pos] == '}') {
                p.pos++;
                break;
            }
            memset(out, 0, sizeof *out);
            return RMHS_ERR_OK;
        }
    }
    j_ws(&p);
    if (p.pos != p.len) {
        memset(out, 0, sizeof *out);
        return RMHS_ERR_OK; /* trailing text: not a JSON document */
    }
    return RMHS_ERR_OK;
}

/* ---- provider snapshot lookup -------------------------------------------------------------------- */

static bool legacy_has(const RmHsProvider *p, uint32_t id) {
    size_t i, n = p->legacy_count;
    if (n > (size_t)RMHS_MAX_LEGACY_IDS)
        n = (size_t)RMHS_MAX_LEGACY_IDS;
    for (i = 0; i < n; i++) {
        if (p->legacy_ids[i] == id)
            return true;
    }
    return false;
}

/* Guest-id match. `kind` = RMHS_KIND_NONE derives the kind from the category (quest/map/species) and leaves
 * equipment/reward unconstrained; an explicit kind must match. Behavior never matches by guest id. */
static const RmHsProvider *find_guest(const RmHsProviderSet *set, uint8_t category, uint8_t kind, uint32_t guest_id) {
    uint8_t want_kind;
    size_t i;
    if (!set || !set->items || guest_id == 0 || category == RMHS_CAT_BEHAVIOR)
        return NULL;
    want_kind = kind != RMHS_KIND_NONE ? kind : kind_for_category(category);
    for (i = 0; i < set->count; i++) {
        const RmHsProvider *p = &set->items[i];
        if (p->status != RMHS_PROVIDER_ACTIVE)
            continue;
        if (p->category != category || p->guest_id != guest_id)
            continue;
        if (want_kind != RMHS_KIND_NONE && p->kind != want_kind)
            continue;
        return p;
    }
    return NULL;
}

static const RmHsProvider *find_key(const RmHsProviderSet *set, const char *key) {
    size_t i;
    if (!set || !set->items || !key || key[0] == 0)
        return NULL;
    for (i = 0; i < set->count; i++) {
        const RmHsProvider *p = &set->items[i];
        if (p->status != RMHS_PROVIDER_ACTIVE)
            continue;
        if (p->key[0] != 0 && strcmp(p->key, key) == 0)
            return p;
    }
    return NULL;
}

static const RmHsProvider *find_catalog(const RmHsProviderSet *set, uint8_t category, uint8_t kind, uint32_t id) {
    uint8_t want_kind;
    size_t i;
    if (!set || !set->items || id == 0 || category == RMHS_CAT_BEHAVIOR)
        return NULL;
    want_kind = kind != RMHS_KIND_NONE ? kind : kind_for_category(category);
    for (i = 0; i < set->count; i++) {
        const RmHsProvider *p = &set->items[i];
        if (p->status != RMHS_PROVIDER_ACTIVE)
            continue;
        if (p->category != category)
            continue;
        if (want_kind != RMHS_KIND_NONE && p->kind != want_kind)
            continue;
        if (p->catalog_id == id || legacy_has(p, id))
            return p;
    }
    return NULL;
}

/* Internal provider lookup shared by the callback, D builder and F builder. Returns the matched provider (or NULL)
 * and fills `out` when non-NULL. */
static const RmHsProvider *lookup_provider(const RmHsProviderSet *set, const RmHsDep *dep, RmHsPeerDep *out) {
    const RmHsProvider *p = NULL;
    if (out)
        memset(out, 0, sizeof *out);
    if (!set || !set->items || !dep || set->count == 0)
        return NULL;
    if (dep->category != RMHS_CAT_BEHAVIOR && dep->category >= RMHS_CAT_QUEST && dep->category <= RMHS_CAT_REWARD)
        p = find_guest(set, dep->category, RMHS_KIND_NONE, dep->id);
    if (!p && dep->key[0] != 0)
        p = find_key(set, dep->key);
    if (!p && dep->category != RMHS_CAT_BEHAVIOR && dep->category >= RMHS_CAT_QUEST && dep->category <= RMHS_CAT_REWARD)
        p = find_catalog(set, dep->category, RMHS_KIND_NONE, dep->id);
    if (!p)
        return NULL;
    if (out) {
        out->category = p->category;
        out->key_known = p->key[0] != 0;
        out->mapping_conflict = false;
        out->id = p->guest_id ? p->guest_id : p->catalog_id;
        out->version_or_hash = p->version;
        copy_str(out->key, sizeof out->key, p->key);
        copy_str(out->owner, sizeof out->owner, p->owner);
    }
    return p;
}

bool rm_hs_provider_lookup(void *ctx, const RmHsDep *dep, RmHsPeerDep *out) {
    const RmHsProviderSet *set = (const RmHsProviderSet *)ctx;
    if (!out || !dep)
        return false;
    memset(out, 0, sizeof *out);
    return lookup_provider(set, dep, out) != NULL;
}

/* ---- D builder ----------------------------------------------------------------------------------- */

/* Resolve the local provider for one requires entry (NULL when none; behavior entries never resolve to a content
 * provider). Order: guest id -> key -> (kind, catalog/legacy id). */
static const RmHsProvider *resolve_req(const RmHsOnlineReq *r, const RmHsProviderSet *ps) {
    const RmHsProvider *p;
    uint8_t kind;
    if (!r || !ps || !ps->items || ps->count == 0 || r->category == RMHS_CAT_BEHAVIOR)
        return NULL;
    if (r->guest_id != 0) {
        p = find_guest(ps, r->category, r->kind, r->guest_id);
        if (p)
            return p;
    }
    if (r->key[0] != 0) {
        p = find_key(ps, r->key);
        if (p)
            return p;
    }
    if (r->id != 0) {
        kind = r->kind != RMHS_KIND_NONE ? r->kind : kind_for_category(r->category);
        p = find_catalog(ps, r->category, kind, r->id);
        if (p)
            return p;
    }
    return NULL;
}

static void build_req_dep(const RmHsOnlineReq *r, const RmHsProvider *p, RmHsDep *d) {
    memset(d, 0, sizeof *d);
    d->category = r->category;
    d->flags = (uint8_t)(r->flags & (RMHS_DEP_REQUIRED | RMHS_DEP_COSMETIC));
    if (r->key[0] != 0)
        copy_str(d->key, sizeof d->key, r->key);
    else if (p && p->key[0] != 0)
        copy_str(d->key, sizeof d->key, p->key);
    if (r->guest_id != 0)
        d->id = r->guest_id;
    else if (p)
        d->id = p->guest_id ? p->guest_id : p->catalog_id;
    else if (r->id != 0)
        d->id = r->id;
    if (r->version != 0)
        d->version_or_hash = r->version;
    else if (p)
        d->version_or_hash = p->version;
    if (d->key[0] != 0)
        d->flags |= RMHS_DEP_KEY_RESOLVED;
}

/* Implicit task map/species dep: guest id + local provider key/version when available, otherwise opaque unkeyed
 * version 0 (core -> ADVISORY, never a false BLOCK). */
static void build_task_dep(uint8_t category, uint32_t id, const RmHsProviderSet *ps, RmHsDep *d) {
    const RmHsProvider *p = find_guest(ps, category, kind_for_category(category), id);
    memset(d, 0, sizeof *d);
    d->category = category;
    d->id = id;
    if (p) {
        if (p->key[0] != 0)
            copy_str(d->key, sizeof d->key, p->key);
        d->version_or_hash = p->version;
    }
    d->flags = (uint8_t)(RMHS_DEP_REQUIRED | (d->key[0] != 0 ? RMHS_DEP_KEY_RESOLVED : 0));
}

int rm_hs_build_deps(const RmHsOnline *online, const RmHsTaskInfo *task, const RmHsProviderSet *providers,
                     RmHsDep *out, size_t out_cap, size_t *out_count, RmHsBuildDiag *diag) {
    RmHsProviderSet empty_set;
    const RmHsProviderSet *ps;
    RmHsTaskInfo zero_task;
    const RmHsTaskInfo *ts;
    RmHsDep req_dep[RMHS_MAX_DEPS];
    RmHsDep tmp[RMHS_MAX_DEPS];
    RmHsDep implicit_sp[RMHS_TASK_MAX_SPECIES];
    RmHsDep quest_dep;
    RmHsDep implicit_map_dep;
    bool sp_used[RMHS_TASK_MAX_SPECIES];
    bool have_quest = false, map_used = false, have_implicit_map = false;
    size_t needed = 0, unresolved = 0, implicit_species = 0, requires_count, i, j;
    RmHsBuildDiag dg;

    memset(&dg, 0, sizeof dg);
    if (!out || !out_count)
        return RMHS_ERR_ARG;
    *out_count = 0;
    if (task && task->species_count > (size_t)RMHS_TASK_MAX_SPECIES)
        return RMHS_ERR_ARG;
    if (online && online->requires_count > RMHS_ONLINE_MAX_REQUIRES)
        return RMHS_ERR_ARG;
    empty_set.items = NULL;
    empty_set.count = 0;
    ps = providers ? providers : &empty_set;
    if (ps->count > 0 && !ps->items)
        return RMHS_ERR_ARG;
    memset(&zero_task, 0, sizeof zero_task);
    ts = task ? task : &zero_task;
    memset(&quest_dep, 0, sizeof quest_dep);
    memset(&implicit_map_dep, 0, sizeof implicit_map_dep);
    memset(sp_used, 0, sizeof sp_used);
    requires_count = online ? (size_t)online->requires_count : 0;

    /* 1. Quest item: task.quest_id, or online.guest_id when that resolves to a quest provider. */
    {
        uint32_t qid = ts->quest_id;
        const RmHsProvider *qp = NULL;
        if (qid != 0) {
            qp = find_guest(ps, RMHS_CAT_QUEST, RMHS_KIND_QUEST, qid);
        } else if (online && online->guest_id != 0) {
            qp = find_guest(ps, RMHS_CAT_QUEST, RMHS_KIND_QUEST, online->guest_id);
            if (qp)
                qid = online->guest_id;
        }
        if (qid != 0) {
            have_quest = true;
            quest_dep.category = RMHS_CAT_QUEST;
            quest_dep.id = qid;
            if (qp && qp->key[0] != 0)
                copy_str(quest_dep.key, sizeof quest_dep.key, qp->key);
            if (online && online->version != 0)
                quest_dep.version_or_hash = online->version;
            else if (qp)
                quest_dep.version_or_hash = qp->version;
            quest_dep.flags = (uint8_t)(RMHS_DEP_REQUIRED | (quest_dep.key[0] != 0 ? RMHS_DEP_KEY_RESOLVED : 0));
        }
    }

    /* 2. Resolve every requires entry into a dep (task fallbacks are applied afterwards). */
    for (i = 0; i < requires_count; i++) {
        const RmHsOnlineReq *r = &online->requires[i];
        const RmHsProvider *p = resolve_req(r, ps);
        build_req_dep(r, p, &req_dep[i]);
        if (r->category != RMHS_CAT_BEHAVIOR && p == NULL)
            unresolved++;
    }

    /* 3. Fold in task map/species ids. */
    if (ts->map_id != 0) {
        for (i = 0; i < requires_count; i++) {
            if (req_dep[i].category == RMHS_CAT_MAP && req_dep[i].id == ts->map_id)
                map_used = true;
        }
        if (!map_used) {
            for (i = 0; i < requires_count; i++) {
                if (req_dep[i].category == RMHS_CAT_MAP && req_dep[i].id == 0) {
                    req_dep[i].id = ts->map_id;
                    map_used = true;
                    break;
                }
            }
        }
        if (!map_used) {
            build_task_dep(RMHS_CAT_MAP, ts->map_id, ps, &implicit_map_dep);
            have_implicit_map = true;
            map_used = true;
        }
    }
    if (ts->species_count > 0) {
        for (i = 0; i < requires_count; i++) {
            if (req_dep[i].category != RMHS_CAT_SPECIES)
                continue;
            for (j = 0; j < ts->species_count; j++) {
                if (req_dep[i].id == ts->species[j])
                    sp_used[j] = true;
            }
        }
        for (i = 0; i < requires_count; i++) {
            if (req_dep[i].category != RMHS_CAT_SPECIES || req_dep[i].id != 0)
                continue;
            for (j = 0; j < ts->species_count; j++) {
                if (!sp_used[j]) {
                    req_dep[i].id = ts->species[j];
                    sp_used[j] = true;
                    break;
                }
            }
        }
        for (j = 0; j < ts->species_count; j++) {
            size_t k;
            bool dup = false;
            if (sp_used[j])
                continue;
            if (ts->species[j] != 0) {
                for (k = 0; k < implicit_species; k++) {
                    if (implicit_sp[k].id == ts->species[j]) {
                        dup = true;
                        break;
                    }
                }
            }
            if (dup)
                continue;
            build_task_dep(RMHS_CAT_SPECIES, ts->species[j], ps, &implicit_sp[implicit_species]);
            implicit_species++;
        }
    }

    /* 4. Emit in canonical, deterministic order: quest, quest requires, implicit map, map requires, implicit species,
     *    species requires, behavior requires, equipment requires, reward requires. */
    {
#define RMHS_EMIT(dep)                                                                                                 \
    do {                                                                                                               \
        if (needed < (size_t)RMHS_MAX_DEPS)                                                                            \
            tmp[needed] = (dep);                                                                                       \
        needed++;                                                                                                      \
    } while (0)
        if (have_quest)
            RMHS_EMIT(quest_dep);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_QUEST)
                RMHS_EMIT(req_dep[i]);
        if (have_implicit_map)
            RMHS_EMIT(implicit_map_dep);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_MAP)
                RMHS_EMIT(req_dep[i]);
        for (i = 0; i < implicit_species; i++)
            RMHS_EMIT(implicit_sp[i]);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_SPECIES)
                RMHS_EMIT(req_dep[i]);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_BEHAVIOR)
                RMHS_EMIT(req_dep[i]);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_EQUIPMENT)
                RMHS_EMIT(req_dep[i]);
        for (i = 0; i < requires_count; i++)
            if (req_dep[i].category == RMHS_CAT_REWARD)
                RMHS_EMIT(req_dep[i]);
#undef RMHS_EMIT
    }

    /* 5. Validate the built deps (provider data that would produce an invalid dep is a caller error). */
    for (i = 0; i < needed && i < (size_t)RMHS_MAX_DEPS; i++) {
        if (!dep_valid(&tmp[i]))
            return RMHS_ERR_ARG;
    }

    dg.needed = needed;
    dg.requires_used = requires_count;
    dg.unresolved_requires = unresolved;
    dg.implicit_map = have_implicit_map ? 1u : 0u;
    dg.implicit_species = implicit_species;
    if (diag)
        *diag = dg;
    if (needed > (size_t)RMHS_MAX_DEPS || needed > out_cap) {
        if (diag)
            diag->truncated = true;
        return RMHS_ERR_BOUNDS; /* never truncate */
    }
    for (i = 0; i < needed; i++)
        out[i] = tmp[i];
    *out_count = needed;
    return RMHS_ERR_OK;
}

/* ---- F builder and hit/settlement helper --------------------------------------------------------- */

int rm_hs_build_format(const RmHsOnline *online, const RmHsDep *deps, size_t dep_count,
                       const RmHsProviderSet *providers, RmHsFormatReq *out) {
    RmHsProviderSet empty_set;
    const RmHsProviderSet *ps;
    RmHsFormatReq f;
    size_t i;

    if (!out)
        return RMHS_ERR_ARG;
    memset(out, 0, sizeof *out);
    if (dep_count > (size_t)RMHS_MAX_DEPS)
        return RMHS_ERR_ARG;
    if (dep_count > 0 && !deps)
        return RMHS_ERR_ARG;
    empty_set.items = NULL;
    empty_set.count = 0;
    ps = providers ? providers : &empty_set;
    if (ps->count > 0 && !ps->items)
        return RMHS_ERR_ARG;
    for (i = 0; i < dep_count; i++) {
        if (!dep_valid(&deps[i]))
            return RMHS_ERR_ARG;
    }
    memset(&f, 0, sizeof f);
    if (online)
        f = online->formats;
    for (i = 0; i < dep_count; i++) {
        RmHsPeerDep pd;
        const RmHsProvider *p;
        if (!(deps[i].flags & RMHS_DEP_REQUIRED))
            continue;
        p = lookup_provider(ps, &deps[i], &pd);
        if (!p)
            continue;
        if (pd.category != 0 && pd.category != deps[i].category)
            continue;
        if (p->formats.content_v2)
            f.content_v2 = true;
        if (p->formats.wid_min > f.wid_min)
            f.wid_min = p->formats.wid_min;
        if (p->formats.save_min > f.save_min)
            f.save_min = p->formats.save_min;
        if (p->formats.icon_min > f.icon_min)
            f.icon_min = p->formats.icon_min;
    }
    *out = f;
    return RMHS_ERR_OK;
}

bool rm_hs_online_hit_settlement(const RmHsOnline *online, const RmHsDep *deps, size_t dep_count) {
    size_t i;
    if (online && online->has_hit_settlement)
        return online->hit_settlement;
    if (!deps)
        return false;
    for (i = 0; i < dep_count; i++) {
        if (deps[i].category == RMHS_CAT_SPECIES)
            return true;
    }
    return false;
}

/* ---- answer validation and answer-derived evaluation ---------------------------------------------- */

int rm_hs_answer_validate(const RmHsAnswer *answer, const RmHsDep *deps, size_t dep_count) {
    size_t i;
    if (!answer)
        return RMHS_ERR_ARG;
    if (dep_count > (size_t)RMHS_MAX_DEPS)
        return RMHS_ERR_ARG;
    if (dep_count > 0 && !deps)
        return RMHS_ERR_ARG;
    for (i = 0; i < dep_count; i++) {
        if (!dep_valid(&deps[i]))
            return RMHS_ERR_ARG;
    }
    if (answer->verdict > RMHS_BLOCK)
        return RMHS_ERR_MALFORMED;
    if (answer->reason_count > (uint8_t)RMHS_MAX_REASONS)
        return RMHS_ERR_MALFORMED;
    for (i = 0; i < answer->reason_count; i++) {
        uint8_t r = answer->reasons[i];
        if (r < RMHS_REASON_MISSING || r > RMHS_REASON_ADVISORY)
            return RMHS_ERR_MALFORMED;
        if (i > 0 && r <= answer->reasons[i - 1])
            return RMHS_ERR_MALFORMED;
        if (r == RMHS_REASON_FORMAT_UNSUPPORTED || r == RMHS_REASON_NO_HANDSHAKE)
            return RMHS_ERR_MALFORMED;
    }
    if (answer->resolved_count > (uint8_t)RMHS_MAX_DEPS)
        return RMHS_ERR_MALFORMED;
    if (answer->result_count != dep_count)
        return RMHS_ERR_MALFORMED;
    for (i = 0; i < dep_count; i++) {
        const RmHsDep *d = &deps[i];
        const RmHsResult *r = &answer->results[i];
        bool required = (d->flags & RMHS_DEP_REQUIRED) != 0;
        if (r->category != d->category || r->flags != d->flags || r->id != d->id)
            return RMHS_ERR_MALFORMED;
        if (strncmp(r->key, d->key, (size_t)RMHS_KEY_MAX + 1u) != 0)
            return RMHS_ERR_MALFORMED;
        if (r->reason > RMHS_REASON_ADVISORY)
            return RMHS_ERR_MALFORMED;
        if (r->reason == RMHS_REASON_FORMAT_UNSUPPORTED || r->reason == RMHS_REASON_NO_HANDSHAKE)
            return RMHS_ERR_MALFORMED;
        if (r->reason == RMHS_REASON_MISSING && !required)
            return RMHS_ERR_MALFORMED;
        if (r->reason == RMHS_REASON_COSMETIC && required)
            return RMHS_ERR_MALFORMED;
        if (r->reason == RMHS_REASON_BEHAVIOR_MISMATCH && d->category != RMHS_CAT_BEHAVIOR)
            return RMHS_ERR_MALFORMED;
    }
    return RMHS_ERR_OK;
}

typedef struct AnsCtx {
    const RmHsDep *deps;
    size_t dep_count;
    const RmHsAnswer *answer;
} AnsCtx;

static const RmHsResult *ans_find(const AnsCtx *c, const RmHsDep *d) {
    size_t i;
    if (c->deps && d >= c->deps && d < c->deps + c->dep_count)
        return &c->answer->results[(size_t)(d - c->deps)];
    for (i = 0; i < c->dep_count; i++) {
        const RmHsResult *r = &c->answer->results[i];
        if (r->category == d->category && r->flags == d->flags && r->id == d->id &&
            strncmp(r->key, d->key, (size_t)RMHS_KEY_MAX + 1u) == 0)
            return r;
    }
    return NULL;
}

/* Synthesized mismatching version: peer's version when it is non-zero and differs, else a deterministic non-zero
 * value different from `local_ver`. */
static uint32_t mismatch_version(uint32_t peer_ver, uint32_t local_ver) {
    uint32_t v;
    if (peer_ver != 0 && peer_ver != local_ver)
        return peer_ver;
    if (local_ver == 0)
        return 1u;
    v = local_ver ^ 1u;
    if (v == 0)
        v = 2u; /* local_ver == 1: XOR gives 0; 2 is still different and non-zero */
    return v;
}

/* A valid key guaranteed different from `local` (used to reproduce "same id, different key"). */
static void synthetic_other_key(char *out, size_t cap, const char *local) {
    static const char *const CANDIDATES[] = {"x", "y", "0", "conflict", "different-key"};
    size_t i;
    for (i = 0; i < sizeof CANDIDATES / sizeof CANDIDATES[0]; i++) {
        if (strcmp(local, CANDIDATES[i]) != 0) {
            copy_str(out, cap, CANDIDATES[i]);
            return;
        }
    }
    copy_str(out, cap, "x");
}

static void set_pd_key(RmHsPeerDep *out, const char *key) {
    copy_str(out->key, sizeof out->key, key);
    out->key_known = out->key[0] != 0;
}

/* Answer-derived lookup (HANDSHAKE §4.4 table). Returns false only for MISSING and for "optional/cosmetic missing"
 * (peer_id == 0) and for the opaque unkeyed v1 ADVISORY case, so that the core evaluator reproduces the answer's
 * per-item reason from the local dep + synthesized peer fields. */
static bool answer_lookup(void *ctxp, const RmHsDep *d, RmHsPeerDep *out) {
    AnsCtx *c = (AnsCtx *)ctxp;
    const RmHsResult *r;
    if (!out || !d || !c || !c->answer)
        return false;
    memset(out, 0, sizeof *out);
    r = ans_find(c, d);
    if (!r)
        return false;
    out->category = d->category;
    switch (r->reason) {
    case RMHS_REASON_NONE:
        set_pd_key(out, d->key);
        out->id = r->peer_id;
        out->version_or_hash = r->peer_version_or_hash;
        return true;
    case RMHS_REASON_MISSING:
        return false;
    case RMHS_REASON_COSMETIC:
        if (r->peer_id == 0 || !(d->flags & RMHS_DEP_COSMETIC) || d->version_or_hash == 0 ||
            d->category == RMHS_CAT_BEHAVIOR)
            return false; /* missing optional/cosmetic item */
        set_pd_key(out, d->key);
        out->id = (d->key[0] == 0) ? d->id : r->peer_id;
        out->version_or_hash = mismatch_version(r->peer_version_or_hash, d->version_or_hash);
        return true;
    case RMHS_REASON_ADVISORY:
        if (r->peer_id == 0 && d->key[0] == 0 && d->version_or_hash == 0)
            return false; /* opaque unkeyed v1 dep: "not found" still yields ADVISORY in the core */
        set_pd_key(out, d->key);
        out->id = r->peer_id != 0 ? r->peer_id : d->id;
        out->version_or_hash = 0; /* unknown version: keep the core's ADVISORY, never fabricate a mismatch */
        return true;
    case RMHS_REASON_SAME_ID_DIFF_CONTENT:
        if (d->key[0] != 0) {
            if (r->peer_id != 0 && d->id != 0 && r->peer_id == d->id) {
                /* same numeric id, different key/content: synthesize a different valid key */
                synthetic_other_key(out->key, sizeof out->key, d->key);
                out->key_known = true;
                out->id = r->peer_id;
                out->version_or_hash = r->peer_version_or_hash;
            } else {
                /* same key, content differs across different ids: keep the key, force a version mismatch */
                set_pd_key(out, d->key);
                out->id = r->peer_id;
                out->version_or_hash = mismatch_version(r->peer_version_or_hash, d->version_or_hash);
            }
        } else {
            out->id = r->peer_id;
            out->version_or_hash = mismatch_version(r->peer_version_or_hash, d->version_or_hash);
        }
        return true;
    case RMHS_REASON_BEHAVIOR_MISMATCH:
        set_pd_key(out, d->key);
        out->id = r->peer_id;
        out->version_or_hash = mismatch_version(r->peer_version_or_hash, d->version_or_hash);
        return true;
    case RMHS_REASON_MAPPING_CONFLICT:
        set_pd_key(out, d->key);
        out->id = r->peer_id;
        out->version_or_hash = r->peer_version_or_hash;
        out->mapping_conflict = true;
        return true;
    default:
        return false;
    }
}

int rm_hs_eval_with_answer(const RmHsDep *deps, size_t dep_count, const RmHsFormatReq *fmt,
                           const RmHsEvalOptions *opts, const RmHsHello *peer_hello, const RmHsAnswer *answer,
                           RmHsPeerEval *out) {
    RmHsPeerInput peer;
    AnsCtx ctx;
    int rc;

    if (!out)
        return RMHS_ERR_ARG;
    if (peer_hello) {
        if (!answer)
            return RMHS_ERR_ARG;
        rc = rm_hs_answer_validate(answer, deps, dep_count);
        if (rc != RMHS_ERR_OK)
            return rc;
    }
    memset(&peer, 0, sizeof peer);
    memset(&ctx, 0, sizeof ctx);
    if (peer_hello) {
        peer.has_hello = true;
        peer.hello = *peer_hello;
        ctx.deps = deps;
        ctx.dep_count = dep_count;
        ctx.answer = answer;
        peer.lookup = answer_lookup;
        peer.lookup_ctx = &ctx;
    }
    return rm_hs_eval_peer(deps, dep_count, fmt, opts, &peer, out);
}

int rm_hs_eval_self(const RmHsDep *deps, size_t dep_count, const RmHsFormatReq *fmt, const RmHsHello *local_hello,
                    const RmHsProviderSet *providers, RmHsPeerEval *out) {
    RmHsPeerInput peer;
    RmHsEvalOptions opts;
    RmHsProviderSet empty_set;
    RmHsProviderSet local_set;

    if (!out)
        return RMHS_ERR_ARG;
    if (!local_hello)
        return RMHS_ERR_ARG;
    empty_set.items = NULL;
    empty_set.count = 0;
    if (providers) {
        local_set = *providers;
    } else {
        local_set = empty_set;
    }
    if (local_set.count > 0 && !local_set.items)
        return RMHS_ERR_ARG;
    rm_hs_eval_options_init(&opts);
    opts.enabled = true;
    opts.local_lag_comp = true;
    opts.hit_settlement = false;
    opts.local_mapping_known = false;
    memset(&peer, 0, sizeof peer);
    peer.has_hello = true;
    peer.hello = *local_hello;
    peer.lookup = rm_hs_provider_lookup;
    peer.lookup_ctx = &local_set;
    return rm_hs_eval_peer(deps, dep_count, fmt, &opts, &peer, out);
}
