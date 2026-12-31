// Host-only checks of the B4-min handshake dependency model (runtime/mod_handshake_deps.c on top of
// runtime/mod_handshake.c). Pure C99: no OS/network/clock/game/UI/file dependency, no heap allocation; valgrind-clean.
// Covers: kind name helpers, `online` JSON parser (valid/invalid/unknown/limits/non-JSON), provider snapshot lookup
// (guest_id -> key -> catalog/legacy, active-only, behavior), D builder (canonical order, task folding, species dedup,
// unresolved preservation, 64-dep cap, diagnostics, determinism), F builder (max over online + required providers),
// hit_settlement override/heuristic, answer validation (echo/reason/flag checks), table-driven answer-derived
// evaluation equivalence vs direct rm_hs_eval_peer across every reason/case (incl. wire encode/decode round-trip),
// legacy/disabled/format-gate/lag/mapping-diff handling, and rm_hs_eval_self.
//
// Build/run: `make test-handshake-deps` (clang -std=c99 -O2 -g -Wall -Wextra -Werror).
#include <stdio.h>
#include <string.h>

#include "../runtime/mod_handshake_deps.h"

/* ---- tiny test harness --------------------------------------------------------------------------- */

static int checks = 0;
static int failures = 0;

static void check_cond(int line, int ok, const char *expr) {
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL %s:%d: %s\n", __FILE__, line, expr);
    }
}

static void check_int(int line, const char *expr, long got, long want) {
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s:%d: %s = %ld (want %ld)\n", __FILE__, line, expr, got, want);
    }
}

static void check_u32(int line, const char *expr, unsigned long got, unsigned long want) {
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s:%d: %s = %lu (want %lu)\n", __FILE__, line, expr, got, want);
    }
}

static void check_str(int line, const char *expr, const char *got, const char *want) {
    checks++;
    if (!got || strcmp(got, want) != 0) {
        failures++;
        printf("FAIL %s:%d: %s\n  got:  %s\n  want: %s\n", __FILE__, line, expr, got ? got : "(null)", want);
    }
}

#define CHECK(cond) check_cond(__LINE__, (cond) ? 1 : 0, #cond)
#define CHECK_EQ(got, want) check_int(__LINE__, #got, (long)(got), (long)(want))
#define CHECK_U32(got, want) check_u32(__LINE__, #got, (unsigned long)(got), (unsigned long)(want))
#define CHECK_STR(got, want) check_str(__LINE__, #got, (got), (want))

/* ---- helpers ------------------------------------------------------------------------------------- */

static RmHsHello make_hello(uint64_t inst, uint32_t ip, uint32_t mv, uint8_t d0, bool v2, uint8_t lag) {
    RmHsHello h;
    memset(&h, 0, sizeof h);
    h.instance = inst;
    h.ip = ip;
    h.mapping_version = mv;
    h.mapping_digest[0] = d0;
    h.abi_actual = 18;
    h.abi_min = 13;
    h.abi_max = 18;
    h.content_fmt = v2 ? 2 : 1;
    h.wid_ver = v2 ? 3 : 2;
    h.save_ver = v2 ? 4 : 3;
    h.icon_bits = v2 ? 16 : 8;
    h.supports_v2 = v2;
    h.lag_comp = lag;
    return h;
}

static RmHsProvider make_provider(uint8_t cat, uint8_t kind, uint32_t cat_id, uint32_t guest_id, uint32_t ver,
                                  const char *key, const char *owner) {
    RmHsProvider p;
    memset(&p, 0, sizeof p);
    p.category = cat;
    p.kind = kind;
    p.status = RMHS_PROVIDER_ACTIVE;
    p.catalog_id = cat_id;
    p.guest_id = guest_id;
    p.version = ver;
    if (key) {
        strncpy(p.key, key, RMHS_KEY_MAX);
        p.key[RMHS_KEY_MAX] = 0;
    }
    if (owner) {
        strncpy(p.owner, owner, RMHS_OWNER_MAX);
        p.owner[RMHS_OWNER_MAX] = 0;
    }
    return p;
}

static RmHsDep make_dep(uint8_t cat, uint8_t flags, uint32_t id, uint32_t ver, const char *key) {
    RmHsDep d;
    memset(&d, 0, sizeof d);
    d.category = cat;
    d.flags = flags;
    d.id = id;
    d.version_or_hash = ver;
    if (key && key[0]) {
        strncpy(d.key, key, RMHS_KEY_MAX);
        d.key[RMHS_KEY_MAX] = 0;
        d.flags |= RMHS_DEP_KEY_RESOLVED;
    }
    return d;
}

/* ---- 1. kind names ------------------------------------------------------------------------------- */

static void test_kinds(void) {
    static const char *const NAMES[] = {"item",         "equipment", "trait",       "monster",    "quest",
                                        "map",          "recipe",    "custom",      "weapon_piece",
                                        "style_id",     "weapon_type", "model_id",  "icon_slot"};
    size_t i;
    uint8_t k = 99;
    CHECK_STR(rm_hs_kind_name(RMHS_KIND_NONE), "?");
    CHECK_STR(rm_hs_kind_name(99), "?");
    for (i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++) {
        uint8_t want = (uint8_t)(i + 1);
        CHECK_STR(rm_hs_kind_name(want), NAMES[i]);
        CHECK(rm_hs_kind_from_name(NAMES[i], &k));
        CHECK_EQ(k, want);
    }
    CHECK(!rm_hs_kind_from_name("behavior", &k));
    CHECK(!rm_hs_kind_from_name("Quest", &k));
    CHECK(!rm_hs_kind_from_name("", &k));
    CHECK(!rm_hs_kind_from_name(NULL, &k));
    CHECK(!rm_hs_kind_from_name("quest", NULL));
}

/* ---- 2. online declaration parser ---------------------------------------------------------------- */

static void test_online_parse_tolerant_and_valid(void) {
    RmHsOnline on;
    /* NULL / non-JSON / absent online -> present=false, OK */
    CHECK_EQ(rm_hs_online_parse("{}", NULL), RMHS_ERR_ARG);
    on.present = true;
    CHECK_EQ(rm_hs_online_parse(NULL, &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("not json at all", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("[1,2,3]", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("42", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("{\"online\":{\"guest_id\":1}} trailing", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("{\"online\":{\"guest_id\":1}", &on), RMHS_ERR_OK);
    CHECK(!on.present);
    CHECK_EQ(rm_hs_online_parse("{\"id\":\"x\",\"name\":\"测试\",\"extra\":[1,true,null,{\"a\":-3.14e+2}]}", &on),
             RMHS_ERR_OK);
    CHECK(!on.present);

    /* Oversized document (> RMHS_ONLINE_JSON_MAX) -> tolerated as absent */
    {
        static char big[RMHS_ONLINE_JSON_MAX + 64];
        size_t i;
        big[0] = '{';
        for (i = 1; i < RMHS_ONLINE_JSON_MAX + 10; i++)
            big[i] = ' ';
        big[i++] = '}';
        big[i] = 0;
        CHECK_EQ(rm_hs_online_parse(big, &on), RMHS_ERR_OK);
        CHECK(!on.present);
    }

    /* Nesting deeper than RMHS_ONLINE_JSON_DEPTH -> tolerated as absent */
    {
        char deep[256];
        size_t pos = 0, d;
        memcpy(deep + pos, "{\"a\":", 5);
        pos += 5;
        for (d = 0; d < RMHS_ONLINE_JSON_DEPTH + 2; d++)
            deep[pos++] = '[';
        for (d = 0; d < RMHS_ONLINE_JSON_DEPTH + 2; d++)
            deep[pos++] = ']';
        deep[pos++] = '}';
        deep[pos] = 0;
        CHECK_EQ(rm_hs_online_parse(deep, &on), RMHS_ERR_OK);
        CHECK(!on.present);
    }

    /* Empty online object */
    CHECK_EQ(rm_hs_online_parse("{\"online\":{}}", &on), RMHS_ERR_OK);
    CHECK(on.present);
    CHECK_U32(on.guest_id, 0);
    CHECK_U32(on.version, 0);
    CHECK(!on.has_hit_settlement);
    CHECK(!on.formats.content_v2);
    CHECK_EQ(on.requires_count, 0);
    CHECK_EQ(on.provides_count, 0);

    /* Full valid online object with unknown fields, escapes, all categories, flags/booleans, provides */
    {
        const char *js =
            "{\n"
            "  \"id\": \"akumi-q1\",\n"
            "  \"name\": \"眠鸟 \\\"狩猎\\\" \\u3042\",\n"
            "  \"unknown_top_long_key_123456789012345678901234567890\": {\"nested\": [1, -2.5e-1, false, null]},\n"
            "  \"online\": {\n"
            "    \"guest_id\": 10000101,\n"
            "    \"version\": 3,\n"
            "    \"hit_settlement\": false,\n"
            "    \"future_field\": {\"a\": [1,2,3]},\n"
            "    \"formats\": {\"content_v2\": true, \"wid_min\": 3, \"save_min\": 4, \"icon_min\": 16, \"x\": 99},\n"
            "    \"requires\": [\n"
            "      {\"category\":\"quest\",\"guest_id\":10000101,\"version\":3},\n"
            "      {\"category\":\"map\",\"key\":\"akumi/map/sleeping-bird\",\"guest_id\":78,\"version\":2,\"unk\":true},\n"
            "      {\"category\":\"species\",\"id\":256,\"kind\":\"monster\",\"required\":true},\n"
            "      {\"category\":\"behavior\",\"key\":\"akumi/proto/sleep-cloud\",\"version\":1,\"flags\":5},\n"
            "      {\"category\":\"equipment\",\"id\":512,\"kind\":\"weapon_piece\",\"required\":false,\"cosmetic\":true},\n"
            "      {\"category\":\"reward\",\"key\":\"akumi/item/feather\",\"required\":false,\"flags\":0}\n"
            "    ],\n"
            "    \"provides\": [\n"
            "      {\"category\":\"behavior\",\"key\":\"akumi/proto/host-sync\",\"version\":4,\"extra\":\"ok\"}\n"
            "    ]\n"
            "  }\n"
            "}";
        CHECK_EQ(rm_hs_online_parse(js, &on), RMHS_ERR_OK);
        CHECK(on.present);
        CHECK_U32(on.guest_id, 10000101u);
        CHECK_U32(on.version, 3u);
        CHECK(on.has_hit_settlement);
        CHECK(!on.hit_settlement);
        CHECK(on.formats.content_v2);
        CHECK_EQ(on.formats.wid_min, 3);
        CHECK_EQ(on.formats.save_min, 4);
        CHECK_EQ(on.formats.icon_min, 16);
        CHECK_EQ(on.requires_count, 6);
        CHECK_EQ(on.requires[0].category, RMHS_CAT_QUEST);
        CHECK_EQ(on.requires[0].flags, RMHS_DEP_REQUIRED);
        CHECK_U32(on.requires[0].guest_id, 10000101u);
        CHECK_U32(on.requires[0].version, 3u);
        CHECK_EQ(on.requires[1].category, RMHS_CAT_MAP);
        CHECK_STR(on.requires[1].key, "akumi/map/sleeping-bird");
        CHECK_U32(on.requires[1].guest_id, 78u);
        CHECK_U32(on.requires[1].version, 2u);
        CHECK_EQ(on.requires[2].category, RMHS_CAT_SPECIES);
        CHECK_EQ(on.requires[2].kind, RMHS_KIND_MONSTER);
        CHECK_U32(on.requires[2].id, 256u);
        CHECK_EQ(on.requires[3].category, RMHS_CAT_BEHAVIOR);
        CHECK_EQ(on.requires[3].flags, RMHS_DEP_REQUIRED); /* bit2 not stored in OnlineReq */
        CHECK_STR(on.requires[3].key, "akumi/proto/sleep-cloud");
        CHECK_U32(on.requires[3].version, 1u);
        CHECK_EQ(on.requires[4].category, RMHS_CAT_EQUIPMENT);
        CHECK_EQ(on.requires[4].flags, RMHS_DEP_COSMETIC);
        CHECK_EQ(on.requires[4].kind, RMHS_KIND_WEAPON_PIECE);
        CHECK_U32(on.requires[4].id, 512u);
        CHECK_EQ(on.requires[5].category, RMHS_CAT_REWARD);
        CHECK_EQ(on.requires[5].flags, 0);
        CHECK_STR(on.requires[5].key, "akumi/item/feather");
        CHECK_EQ(on.provides_count, 1);
        CHECK_EQ(on.provides[0].category, RMHS_CAT_BEHAVIOR);
        CHECK_STR(on.provides[0].key, "akumi/proto/host-sync");
        CHECK_U32(on.provides[0].version, 4u);
    }

    /* hit_settlement: true, version: 0, empty arrays, flags=2 + cosmetic:true agreement */
    {
        const char *js =
            "{\"online\":{\"version\":0,\"hit_settlement\":true,\"requires\":[{\"category\":\"map\",\"guest_id\":78,"
            "\"flags\":2,\"required\":false,\"cosmetic\":true}],\"provides\":[]}}";
        CHECK_EQ(rm_hs_online_parse(js, &on), RMHS_ERR_OK);
        CHECK(on.present);
        CHECK_U32(on.version, 0u);
        CHECK(on.has_hit_settlement && on.hit_settlement);
        CHECK_EQ(on.requires_count, 1);
        CHECK_EQ(on.requires[0].flags, RMHS_DEP_COSMETIC);
        CHECK_EQ(on.provides_count, 0);
    }
}

static void test_online_parse_invalid(void) {
    static const char *const BAD[] = {
        /* non-object online */
        "{\"online\":null}",
        "{\"online\":[]}",
        "{\"online\":1}",
        "{\"online\":\"x\"}",
        "{\"online\":true}",
        /* duplicate top-level online */
        "{\"online\":{},\"online\":{}}",
        /* guest_id / version / hit_settlement bad values & duplicates */
        "{\"online\":{\"guest_id\":0}}",
        "{\"online\":{\"guest_id\":-1}}",
        "{\"online\":{\"guest_id\":1.5}}",
        "{\"online\":{\"guest_id\":4294967296}}",
        "{\"online\":{\"guest_id\":1,\"guest_id\":2}}",
        "{\"online\":{\"version\":-1}}",
        "{\"online\":{\"version\":1e2}}",
        "{\"online\":{\"version\":1,\"version\":1}}",
        "{\"online\":{\"hit_settlement\":1}}",
        "{\"online\":{\"hit_settlement\":true,\"hit_settlement\":false}}",
        /* formats errors */
        "{\"online\":{\"formats\":[]}}",
        "{\"online\":{\"formats\":{\"content_v2\":1}}}",
        "{\"online\":{\"formats\":{\"wid_min\":256}}}",
        "{\"online\":{\"formats\":{\"save_min\":-1}}}",
        "{\"online\":{\"formats\":{\"icon_min\":300}}}",
        "{\"online\":{\"formats\":{\"wid_min\":2,\"wid_min\":3}}}",
        /* requires item errors */
        "{\"online\":{\"requires\":{}}}",
        "{\"online\":{\"requires\":[{}]}}",
        "{\"online\":{\"requires\":[{\"guest_id\":1}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"bogus\",\"guest_id\":1}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\"}]}}", /* no key/guest_id/id */
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":0}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"id\":0}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"cosmetic\":true}]}}", /* default req=true */
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"flags\":3}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"flags\":8}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"flags\":1,\"required\":false}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"flags\":0,\"cosmetic\":true}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"guest_id\":78,\"flags\":5}]}}", /* bit2 without key */
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"key\":\"bad key\"}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"key\":\"\"}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"key\":\"a\\u0000b\"}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"map\",\"id\":10,\"kind\":\"quest\"}]}}", /* kind mismatch */
        "{\"online\":{\"requires\":[{\"category\":\"equipment\",\"id\":10}]}}", /* missing kind for equipment */
        "{\"online\":{\"requires\":[{\"category\":\"reward\",\"id\":10}]}}",    /* missing kind for reward */
        /* behavior requires errors */
        "{\"online\":{\"requires\":[{\"category\":\"behavior\",\"key\":\"a/b\"}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"behavior\",\"key\":\"a/b\",\"version\":0}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"behavior\",\"key\":\"a/b\",\"version\":1,\"guest_id\":1}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"behavior\",\"key\":\"a/b\",\"version\":1,\"id\":1}]}}",
        "{\"online\":{\"requires\":[{\"category\":\"behavior\",\"key\":\"a/b\",\"version\":1,\"kind\":\"custom\"}]}}",
        /* provides errors */
        "{\"online\":{\"provides\":{}}}",
        "{\"online\":{\"provides\":[{}]}}",
        "{\"online\":{\"provides\":[{\"category\":\"map\",\"key\":\"a/b\",\"version\":1}]}}",
        "{\"online\":{\"provides\":[{\"category\":\"behavior\",\"key\":\"a/b\",\"version\":0}]}}",
        "{\"online\":{\"provides\":[{\"category\":\"behavior\",\"key\":\"a/b\"}]}}",
        "{\"online\":{\"provides\":[{\"category\":\"behavior\",\"key\":\"bad key\",\"version\":1}]}}"
    };
    size_t i;
    for (i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        RmHsOnline on;
        on.present = true;
        CHECK_EQ(rm_hs_online_parse(BAD[i], &on), RMHS_ERR_MALFORMED);
        CHECK(!on.present);
    }

    /* Key length 128 valid, 129 rejected */
    {
        char js[320];
        char k128[129], k129[130];
        RmHsOnline on;
        memset(k128, 'a', 128);
        k128[128] = 0;
        memset(k129, 'a', 129);
        k129[129] = 0;
        snprintf(js, sizeof js, "{\"online\":{\"requires\":[{\"category\":\"map\",\"key\":\"%s\"}]}}", k128);
        CHECK_EQ(rm_hs_online_parse(js, &on), RMHS_ERR_OK);
        CHECK(on.present && strlen(on.requires[0].key) == 128);
        snprintf(js, sizeof js, "{\"online\":{\"requires\":[{\"category\":\"map\",\"key\":\"%s\"}]}}", k129);
        CHECK_EQ(rm_hs_online_parse(js, &on), RMHS_ERR_MALFORMED);
        CHECK(!on.present);
    }

    /* >64 requires and >32 provides rejected */
    {
        static char buf[8192];
        size_t pos = 0;
        unsigned n;
        RmHsOnline on;
        pos += (size_t)snprintf(buf + pos, sizeof buf - pos, "{\"online\":{\"requires\":[");
        for (n = 0; n < RMHS_ONLINE_MAX_REQUIRES + 1; n++) {
            pos += (size_t)snprintf(buf + pos, sizeof buf - pos, "%s{\"category\":\"map\",\"guest_id\":%u}",
                                    n ? "," : "", n + 1);
        }
        snprintf(buf + pos, sizeof buf - pos, "]}}");
        CHECK_EQ(rm_hs_online_parse(buf, &on), RMHS_ERR_MALFORMED);
        CHECK(!on.present);

        pos = 0;
        pos += (size_t)snprintf(buf + pos, sizeof buf - pos, "{\"online\":{\"provides\":[");
        for (n = 0; n < RMHS_ONLINE_MAX_PROVIDES + 1; n++) {
            pos += (size_t)snprintf(buf + pos, sizeof buf - pos,
                                    "%s{\"category\":\"behavior\",\"key\":\"p/%u\",\"version\":1}", n ? "," : "", n);
        }
        snprintf(buf + pos, sizeof buf - pos, "]}}");
        CHECK_EQ(rm_hs_online_parse(buf, &on), RMHS_ERR_MALFORMED);
        CHECK(!on.present);
    }
}

/* ---- 3. provider lookup -------------------------------------------------------------------------- */

static void test_provider_lookup(void) {
    RmHsProvider items[6];
    RmHsProviderSet set;
    RmHsDep d;
    RmHsPeerDep pd;

    /* 0: disabled map at guest_id 78 (must be skipped) */
    items[0] = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 1, "disabled/map/x", "dis-mod");
    items[0].status = RMHS_PROVIDER_DISABLED;
    /* 1: orphan map at guest_id 78 (must be skipped) */
    items[1] = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x201, 78, 1, "orphan/map/x", "orph-mod");
    items[1].status = RMHS_PROVIDER_ORPHAN;
    /* 2: active map at guest_id 78, catalog 0x300, legacy 0x100 */
    items[2] = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x300, 78, 2, "akumi/map/sleeping-bird", "akumi");
    items[2].legacy_ids[0] = 0x100;
    items[2].legacy_count = 1;
    /* 3: active reward with catalog 3180, no guest_id */
    items[3] = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 5, "anjanath/item/scale", "anjanath");
    /* 4: active behavior protocol */
    items[4] = make_provider(RMHS_CAT_BEHAVIOR, RMHS_KIND_NONE, 0, 0, 7, "akumi/proto/sleep", "akumi");
    /* 5: active map with different category key test */
    items[5] = make_provider(RMHS_CAT_SPECIES, RMHS_KIND_MONSTER, 0x400, 200, 3, "akumi/monster/bird", "akumi");

    set.items = items;
    set.count = 6;

    /* NULL safety */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/sleeping-bird");
    CHECK(!rm_hs_provider_lookup(NULL, &d, &pd));
    CHECK(!rm_hs_provider_lookup(&set, NULL, &pd));
    CHECK(!rm_hs_provider_lookup(&set, &d, NULL));

    /* 1. Guest ID wins (skips disabled/orphan) */
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_EQ(pd.category, RMHS_CAT_MAP);
    CHECK(pd.key_known);
    CHECK(!pd.mapping_conflict);
    CHECK_U32(pd.id, 78u);
    CHECK_U32(pd.version_or_hash, 2u);
    CHECK_STR(pd.key, "akumi/map/sleeping-bird");
    CHECK_STR(pd.owner, "akumi");

    /* 2. Key match across different numeric id (T9) */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 99, 2, "akumi/map/sleeping-bird");
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_U32(pd.id, 78u);
    CHECK_STR(pd.key, "akumi/map/sleeping-bird");

    /* 2b. Key match across category returns provider's category so core flags MAPPING_CONFLICT */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 0, 3, "akumi/monster/bird");
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_EQ(pd.category, RMHS_CAT_SPECIES);

    /* 3. Catalog ID and legacy ID match */
    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 5, "");
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_U32(pd.id, 3180u); /* guest_id 0 -> catalog_id */
    CHECK_STR(pd.key, "anjanath/item/scale");

    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 0x100, 0, "");
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_U32(pd.id, 78u); /* guest_id preferred over catalog_id */

    /* Behavior only matches by key, never guest_id/catalog_id */
    d = make_dep(RMHS_CAT_BEHAVIOR, RMHS_DEP_REQUIRED, 0, 7, "akumi/proto/sleep");
    CHECK(rm_hs_provider_lookup(&set, &d, &pd));
    CHECK_EQ(pd.category, RMHS_CAT_BEHAVIOR);
    CHECK_U32(pd.version_or_hash, 7u);

    d = make_dep(RMHS_CAT_BEHAVIOR, RMHS_DEP_REQUIRED, 78, 1, "");
    CHECK(!rm_hs_provider_lookup(&set, &d, &pd));
}

/* ---- 4. D builder, F builder, hit_settlement ----------------------------------------------------- */

static void test_build_deps_and_format(void) {
    RmHsProvider provs[6];
    RmHsProviderSet pset;
    RmHsOnline on;
    RmHsTaskInfo task;
    RmHsDep deps[RMHS_MAX_DEPS], deps2[RMHS_MAX_DEPS];
    size_t count = 0, count2 = 0;
    RmHsBuildDiag diag;
    RmHsFormatReq fmt;

    /* Quest, map, 2 species, equipment (v2 required? no, cosmetic!), reward (v2 required) */
    provs[0] = make_provider(RMHS_CAT_QUEST, RMHS_KIND_QUEST, 0x100, 10000101, 2, "akumi/quest/q1", "akumi");
    provs[0].formats.wid_min = 2;
    provs[1] = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 4, "akumi/map/bird", "akumi");
    provs[1].formats.wid_min = 3;
    provs[2] = make_provider(RMHS_CAT_SPECIES, RMHS_KIND_MONSTER, 0x300, 201, 5, "akumi/monster/bird", "akumi");
    provs[2].formats.save_min = 4;
    provs[3] = make_provider(RMHS_CAT_EQUIPMENT, RMHS_KIND_WEAPON_PIECE, 0x500, 0, 1, "akumi/wpn/cosmetic", "akumi");
    provs[3].formats.content_v2 = true;
    provs[3].formats.icon_min = 16; /* cosmetic dep must NOT raise F */
    provs[4] = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 9, "akumi/item/feather", "akumi");
    provs[4].legacy_ids[0] = 3100;
    provs[4].legacy_count = 1;
    provs[4].formats.icon_min = 12;
    provs[5] = make_provider(RMHS_CAT_BEHAVIOR, RMHS_KIND_NONE, 0, 0, 3, "akumi/proto/sleep", "akumi");
    provs[5].formats.content_v2 = true; /* behavior provider must NOT raise F if mismatched? Wait: behavior lookup matches key */
    pset.items = provs;
    pset.count = 6;

    /* Parse online with out-of-order categories, key-only, (kind,legacy_id), unresolved key-only, unresolved guest-only */
    {
        const char *js =
            "{\"online\":{"
            "  \"guest_id\":10000101,"
            "  \"version\":10,"
            "  \"formats\":{\"content_v2\":false,\"wid_min\":2,\"save_min\":3,\"icon_min\":8},"
            "  \"requires\":["
            "    {\"category\":\"reward\",\"id\":3100,\"kind\":\"item\"},"
            "    {\"category\":\"equipment\",\"key\":\"akumi/wpn/cosmetic\",\"required\":false,\"cosmetic\":true},"
            "    {\"category\":\"behavior\",\"key\":\"akumi/proto/sleep\",\"version\":3},"
            "    {\"category\":\"species\",\"key\":\"akumi/monster/bird\"},"
            "    {\"category\":\"map\",\"key\":\"unresolved/map/keyonly\"},"
            "    {\"category\":\"reward\",\"guest_id\":99999}"
            "  ]"
            "}}";
        CHECK_EQ(rm_hs_online_parse(js, &on), RMHS_ERR_OK);
    }

    memset(&task, 0, sizeof task);
    task.quest_id = 0; /* should fall back to online.guest_id via quest provider */
    task.map_id = 78;  /* fills unresolved/map/keyonly (id 0 -> 78) instead of emitting implicit map */
    task.species[0] = 201; /* matches akumi/monster/bird */
    task.species[1] = 202; /* implicit species (no provider -> unkeyed version 0 = opaque) */
    task.species[2] = 202; /* duplicate task species -> deduped */
    task.species_count = 3;

    CHECK_EQ(rm_hs_build_deps(&on, &task, &pset, deps, RMHS_MAX_DEPS, &count, &diag), RMHS_ERR_OK);
    CHECK_EQ(count, 8);
    CHECK_EQ(diag.needed, 8);
    CHECK_EQ(diag.requires_used, 6);
    CHECK_EQ(diag.unresolved_requires, 2);
    CHECK_EQ(diag.implicit_map, 0);
    CHECK_EQ(diag.implicit_species, 1);
    CHECK(!diag.truncated);

    /* Canonical order check:
     * 0: quest item (10000101, version 10 from online.version > provider 2)
     * 1: map requires (unresolved/map/keyonly, id folded from task.map_id=78)
     * 2: implicit species (202, unkeyed, version 0)
     * 3: species requires (akumi/monster/bird, id=201, ver=5)
     * 4: behavior requires (akumi/proto/sleep, ver=3)
     * 5: equipment requires (akumi/wpn/cosmetic, flags=COSMETIC|KEY_RESOLVED, id=0x500)
     * 6: reward requires #1 (legacy id 3100 -> catalog 3180, key akumi/item/feather, ver=9)
     * 7: reward requires #2 (unresolved guest_id 99999, unkeyed, ver=0) */
    CHECK_EQ(deps[0].category, RMHS_CAT_QUEST);
    CHECK_U32(deps[0].id, 10000101u);
    CHECK_U32(deps[0].version_or_hash, 10u);
    CHECK_STR(deps[0].key, "akumi/quest/q1");
    CHECK_EQ(deps[0].flags, RMHS_DEP_REQUIRED | RMHS_DEP_KEY_RESOLVED);

    CHECK_EQ(deps[1].category, RMHS_CAT_MAP);
    CHECK_U32(deps[1].id, 78u);
    CHECK_STR(deps[1].key, "unresolved/map/keyonly");

    CHECK_EQ(deps[2].category, RMHS_CAT_SPECIES);
    CHECK_U32(deps[2].id, 202u);
    CHECK_U32(deps[2].version_or_hash, 0u);
    CHECK_STR(deps[2].key, "");
    CHECK_EQ(deps[2].flags, RMHS_DEP_REQUIRED);

    CHECK_EQ(deps[3].category, RMHS_CAT_SPECIES);
    CHECK_U32(deps[3].id, 201u);
    CHECK_U32(deps[3].version_or_hash, 5u);
    CHECK_STR(deps[3].key, "akumi/monster/bird");

    CHECK_EQ(deps[4].category, RMHS_CAT_BEHAVIOR);
    CHECK_U32(deps[4].version_or_hash, 3u);
    CHECK_STR(deps[4].key, "akumi/proto/sleep");

    CHECK_EQ(deps[5].category, RMHS_CAT_EQUIPMENT);
    CHECK_EQ(deps[5].flags, RMHS_DEP_COSMETIC | RMHS_DEP_KEY_RESOLVED);
    CHECK_U32(deps[5].id, 0x500u);

    CHECK_EQ(deps[6].category, RMHS_CAT_REWARD);
    CHECK_U32(deps[6].id, 3180u);
    CHECK_U32(deps[6].version_or_hash, 9u);
    CHECK_STR(deps[6].key, "akumi/item/feather");

    CHECK_EQ(deps[7].category, RMHS_CAT_REWARD);
    CHECK_U32(deps[7].id, 99999u);
    CHECK_STR(deps[7].key, "");

    /* Determinism: identical inputs -> byte-identical output */
    CHECK_EQ(rm_hs_build_deps(&on, &task, &pset, deps2, RMHS_MAX_DEPS, &count2, NULL), RMHS_ERR_OK);
    CHECK_EQ(count2, count);
    CHECK_EQ(memcmp(deps, deps2, count * sizeof(RmHsDep)), 0);

    /* F builder: cosmetic equipment (icon_min=16, content_v2=true) ignored;
     * provs[1] (map 78, wid_min=3), provs[2] (species 201, save_min=4), provs[4] (reward 3180, icon_min=12),
     * provs[5] (behavior sleep, content_v2=true) -> content_v2=true, wid=3, save=4, icon=12.
     * Clear provs[5].formats to verify cosmetic doesn't raise content_v2/icon_min! */
    provs[5].formats.content_v2 = false;
    CHECK_EQ(rm_hs_build_format(&on, deps, count, &pset, &fmt), RMHS_ERR_OK);
    CHECK(!fmt.content_v2);
    CHECK_EQ(fmt.wid_min, 3);
    CHECK_EQ(fmt.save_min, 4);
    CHECK_EQ(fmt.icon_min, 12);

    /* hit_settlement heuristic vs explicit override */
    CHECK(rm_hs_online_hit_settlement(NULL, deps, count)); /* has species -> true */
    CHECK(!rm_hs_online_hit_settlement(NULL, deps, 2));    /* quest + map only -> false */
    on.has_hit_settlement = true;
    on.hit_settlement = false;
    CHECK(!rm_hs_online_hit_settlement(&on, deps, count)); /* explicit false overrides species */
    on.hit_settlement = true;
    CHECK(rm_hs_online_hit_settlement(&on, NULL, 0));      /* explicit true overrides empty deps */

    /* Implicit map when no map requires entry exists; NULL online -> opaque task deps */
    memset(&task, 0, sizeof task);
    task.quest_id = 10000101;
    task.map_id = 78;
    task.species[0] = 201;
    task.species_count = 1;
    CHECK_EQ(rm_hs_build_deps(NULL, &task, NULL, deps, RMHS_MAX_DEPS, &count, &diag), RMHS_ERR_OK);
    CHECK_EQ(count, 3);
    CHECK_EQ(diag.implicit_map, 1);
    CHECK_EQ(diag.implicit_species, 1);
    CHECK_EQ(deps[0].category, RMHS_CAT_QUEST);
    CHECK_STR(deps[0].key, "");
    CHECK_EQ(deps[1].category, RMHS_CAT_MAP);
    CHECK_U32(deps[1].id, 78u);
    CHECK_EQ(deps[2].category, RMHS_CAT_SPECIES);
    CHECK_U32(deps[2].id, 201u);

    /* Bounds & error cases */
    CHECK_EQ(rm_hs_build_deps(NULL, &task, NULL, deps, 2, &count, &diag), RMHS_ERR_BOUNDS);
    CHECK_EQ(count, 0);
    CHECK(diag.truncated);
    CHECK_EQ(diag.needed, 3);

    /* 64 deps succeeds; 65 deps -> RMHS_ERR_BOUNDS */
    memset(&on, 0, sizeof on);
    on.present = true;
    on.requires_count = RMHS_ONLINE_MAX_REQUIRES;
    {
        unsigned i;
        for (i = 0; i < RMHS_ONLINE_MAX_REQUIRES; i++) {
            on.requires[i].category = RMHS_CAT_REWARD;
            on.requires[i].flags = RMHS_DEP_REQUIRED;
            on.requires[i].guest_id = 1000u + i;
        }
        CHECK_EQ(rm_hs_build_deps(&on, NULL, NULL, deps, RMHS_MAX_DEPS, &count, &diag), RMHS_ERR_OK);
        CHECK_EQ(count, RMHS_MAX_DEPS);
        CHECK(!diag.truncated);

        memset(&task, 0, sizeof task);
        task.quest_id = 10000101;
        CHECK_EQ(rm_hs_build_deps(&on, &task, NULL, deps, RMHS_MAX_DEPS, &count, &diag), RMHS_ERR_BOUNDS);
        CHECK_EQ(count, 0);
        CHECK(diag.truncated);
        CHECK_EQ(diag.needed, RMHS_MAX_DEPS + 1u);
    }

    /* Invalid args */
    CHECK_EQ(rm_hs_build_deps(NULL, NULL, NULL, NULL, 1, &count, NULL), RMHS_ERR_ARG);
    CHECK_EQ(rm_hs_build_deps(NULL, NULL, NULL, deps, 1, NULL, NULL), RMHS_ERR_ARG);
    memset(&task, 0, sizeof task);
    task.species_count = RMHS_TASK_MAX_SPECIES + 1u;
    CHECK_EQ(rm_hs_build_deps(NULL, &task, NULL, deps, RMHS_MAX_DEPS, &count, NULL), RMHS_ERR_ARG);
    task.species_count = 1;
    task.species[0] = 0; /* invalid zero species */
    CHECK_EQ(rm_hs_build_deps(NULL, &task, NULL, deps, RMHS_MAX_DEPS, &count, NULL), RMHS_ERR_ARG);
    CHECK_EQ(rm_hs_build_format(NULL, NULL, 0, NULL, NULL), RMHS_ERR_ARG);
    CHECK_EQ(rm_hs_build_format(NULL, NULL, 1, NULL, &fmt), RMHS_ERR_ARG);
}

/* ---- 5. answer validation ------------------------------------------------------------------------ */

static void test_answer_validate(void) {
    RmHsDep deps[2];
    RmHsAnswer ans;
    deps[0] = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
    deps[1] = make_dep(RMHS_CAT_BEHAVIOR, RMHS_DEP_COSMETIC, 0, 1, "akumi/proto/fx");

    memset(&ans, 0, sizeof ans);
    ans.request_id = 1;
    ans.verdict = RMHS_OK;
    ans.result_count = 2;
    ans.results[0].category = deps[0].category;
    ans.results[0].flags = deps[0].flags;
    ans.results[0].id = deps[0].id;
    strcpy(ans.results[0].key, deps[0].key);
    ans.results[0].reason = RMHS_REASON_NONE;
    ans.results[1].category = deps[1].category;
    ans.results[1].flags = deps[1].flags;
    ans.results[1].id = deps[1].id;
    strcpy(ans.results[1].key, deps[1].key);
    ans.results[1].reason = RMHS_REASON_COSMETIC;
    ans.reason_count = 1;
    ans.reasons[0] = RMHS_REASON_COSMETIC;

    CHECK_EQ(rm_hs_answer_validate(&ans, deps, 2), RMHS_ERR_OK);
    CHECK_EQ(rm_hs_answer_validate(NULL, deps, 2), RMHS_ERR_ARG);
    CHECK_EQ(rm_hs_answer_validate(&ans, NULL, 2), RMHS_ERR_ARG);

    /* Invalid dep in deps[] -> RMHS_ERR_ARG */
    {
        RmHsDep bad = deps[0];
        bad.category = 0;
        CHECK_EQ(rm_hs_answer_validate(&ans, &bad, 1), RMHS_ERR_ARG);
    }

    /* Bad verdict, result_count mismatch, bad top-level reasons */
    {
        RmHsAnswer a = ans;
        a.verdict = 9;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.result_count = 1;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.reasons[0] = RMHS_REASON_FORMAT_UNSUPPORTED;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.reasons[0] = RMHS_REASON_NO_HANDSHAKE;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.reason_count = 2;
        a.reasons[0] = RMHS_REASON_COSMETIC;
        a.reasons[1] = RMHS_REASON_MISSING; /* unsorted */
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.reason_count = 2;
        a.reasons[0] = RMHS_REASON_COSMETIC;
        a.reasons[1] = RMHS_REASON_COSMETIC; /* duplicate */
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
    }

    /* Echo mismatch & reason/flag inconsistency */
    {
        RmHsAnswer a = ans;
        a.results[0].id = 79;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        strcpy(a.results[0].key, "other/map/bird");
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[0].flags = 0;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[0].reason = RMHS_REASON_COSMETIC; /* required dep cannot have COSMETIC */
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[1].reason = RMHS_REASON_MISSING; /* non-required dep cannot have MISSING */
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[0].reason = RMHS_REASON_BEHAVIOR_MISMATCH; /* non-behavior dep */
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[0].reason = RMHS_REASON_FORMAT_UNSUPPORTED;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
        a = ans;
        a.results[0].reason = RMHS_REASON_NO_HANDSHAKE;
        CHECK_EQ(rm_hs_answer_validate(&a, deps, 2), RMHS_ERR_MALFORMED);
    }
}

/* ---- 6. table-driven answer-derived evaluation vs direct rm_hs_eval_peer ------------------------- */

static void assert_answer_equiv_case(const char *name, const RmHsDep *deps, size_t dep_count,
                                     const RmHsProviderSet *peer_provs, const RmHsFormatReq *fmt,
                                     const RmHsEvalOptions *opts, const RmHsHello *peer_hello,
                                     uint8_t want_verdict, uint8_t want_item0_reason) {
    RmHsPeerInput direct_peer, ans_peer;
    RmHsEvalOptions ans_opts;
    RmHsPeerEval direct_ev, ans_ev, via_ans_ev;
    RmHsAnswer ans, decoded;
    uint8_t wire[RMHS_MAX_FRAME];
    int n, rc;
    size_t i;

    /* 1. Direct evaluation (ground truth: requester evaluates D directly against peer's provider snapshot) */
    memset(&direct_peer, 0, sizeof direct_peer);
    direct_peer.has_hello = true;
    direct_peer.hello = *peer_hello;
    direct_peer.lookup = rm_hs_provider_lookup;
    direct_peer.lookup_ctx = (void *)peer_provs;
    CHECK_EQ(rm_hs_eval_peer(deps, dep_count, fmt, opts, &direct_peer, &direct_ev), RMHS_ERR_OK);

    /* 2. Answerer evaluates D against its own provider snapshot with fmt=NULL, lag off, mapping diff off */
    rm_hs_eval_options_init(&ans_opts);
    ans_opts.enabled = true;
    ans_opts.local_lag_comp = true;
    ans_opts.hit_settlement = false;
    ans_opts.local_mapping_known = false;
    memset(&ans_peer, 0, sizeof ans_peer);
    ans_peer.has_hello = true;
    ans_peer.hello = *peer_hello;
    ans_peer.lookup = rm_hs_provider_lookup;
    ans_peer.lookup_ctx = (void *)peer_provs;
    CHECK_EQ(rm_hs_eval_peer(deps, dep_count, NULL, &ans_opts, &ans_peer, &ans_ev), RMHS_ERR_OK);
    CHECK_EQ(rm_hs_answer_from_eval(&ans_ev, 42, peer_hello->instance, peer_hello->mapping_version,
                                    peer_hello->mapping_digest, peer_hello->supports_v2, &ans),
             RMHS_ERR_OK);

    /* Round-trip through wire encode/decode to prove wire fidelity too */
    n = rm_hs_encode_answer(wire, sizeof wire, &ans);
    CHECK(n > 0);
    rc = rm_hs_decode_answer(wire, (size_t)n, &decoded);
    CHECK_EQ(rc, RMHS_ERR_OK);

    /* 3. Requester evaluates D via rm_hs_eval_with_answer */
    CHECK_EQ(rm_hs_eval_with_answer(deps, dep_count, fmt, opts, peer_hello, &decoded, &via_ans_ev), RMHS_ERR_OK);

    /* 4. Exact equivalence of verdict, top-level reasons, and per-item reasons */
    if (via_ans_ev.verdict != direct_ev.verdict || via_ans_ev.verdict != want_verdict) {
        printf("  case=%s verdict direct=%d via_ans=%d want=%d\n", name, direct_ev.verdict, via_ans_ev.verdict,
               want_verdict);
    }
    CHECK_EQ(via_ans_ev.verdict, direct_ev.verdict);
    CHECK_EQ(via_ans_ev.verdict, want_verdict);
    CHECK_EQ(via_ans_ev.reason_count, direct_ev.reason_count);
    for (i = 0; i < direct_ev.reason_count && i < via_ans_ev.reason_count; i++)
        CHECK_EQ(via_ans_ev.reasons[i], direct_ev.reasons[i]);
    CHECK_EQ(via_ans_ev.result_count, direct_ev.result_count);
    for (i = 0; i < direct_ev.result_count; i++)
        CHECK_EQ(via_ans_ev.results[i].reason, direct_ev.results[i].reason);
    if (dep_count > 0)
        CHECK_EQ(via_ans_ev.results[0].reason, want_item0_reason);
}

static void test_answer_equivalence_table(void) {
    RmHsHello h_v1 = make_hello(0xAA01, 0x0A000002u, 2, 0x22, false, RMHS_LAG_ON);
    RmHsHello h_v2 = make_hello(0xAA02, 0x0A000002u, 2, 0x22, true, RMHS_LAG_ON);
    RmHsHello h_lag_off = make_hello(0xAA03, 0x0A000002u, 2, 0x22, false, RMHS_LAG_OFF);
    RmHsProvider p;
    RmHsProviderSet ps = {&p, 1}, empty_ps = {NULL, 0};
    RmHsDep d;
    RmHsFormatReq f_v2;
    RmHsEvalOptions opts;

    /* 1. NONE: keyed same id, keyed cross-id (T9), unkeyed versioned */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 2, "akumi/map/bird", "akumi");
    assert_answer_equiv_case("NONE_keyed_same_id", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_NONE);

    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 91, 2, "akumi/map/bird", "akumi");
    assert_answer_equiv_case("NONE_keyed_cross_id_T9", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_NONE);

    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 4, "");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 4, "", "mod");
    assert_answer_equiv_case("NONE_unkeyed_ver", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_NONE);

    /* 2. MISSING: required keyed & required unkeyed versioned */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
    assert_answer_equiv_case("MISSING_keyed", &d, 1, &empty_ps, NULL, NULL, &h_v1, RMHS_BLOCK, RMHS_REASON_MISSING);

    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "");
    assert_answer_equiv_case("MISSING_unkeyed_ver", &d, 1, &empty_ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_MISSING);

    /* 3. COSMETIC: missing optional, missing cosmetic, cosmetic content mismatch (keyed & unkeyed) */
    d = make_dep(RMHS_CAT_EQUIPMENT, 0, 500, 1, "akumi/wpn/opt");
    assert_answer_equiv_case("COSMETIC_missing_optional", &d, 1, &empty_ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_COSMETIC);

    d = make_dep(RMHS_CAT_EQUIPMENT, RMHS_DEP_COSMETIC, 500, 1, "akumi/wpn/fx");
    assert_answer_equiv_case("COSMETIC_missing_cosmetic", &d, 1, &empty_ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_COSMETIC);

    p = make_provider(RMHS_CAT_EQUIPMENT, RMHS_KIND_WEAPON_PIECE, 500, 0, 2, "akumi/wpn/fx", "akumi");
    assert_answer_equiv_case("COSMETIC_mismatch_keyed", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_COSMETIC);

    d = make_dep(RMHS_CAT_EQUIPMENT, RMHS_DEP_COSMETIC, 500, 1, "");
    p = make_provider(RMHS_CAT_EQUIPMENT, RMHS_KIND_WEAPON_PIECE, 500, 0, 2, "", "akumi");
    assert_answer_equiv_case("COSMETIC_mismatch_unkeyed", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_COSMETIC);

    /* 4. ADVISORY: opaque unkeyed v1 (found & missing), keyed version 0 (local & peer), unkeyed peer version 0 */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 0, "");
    assert_answer_equiv_case("ADVISORY_opaque_missing", &d, 1, &empty_ps, NULL, NULL, &h_v1, RMHS_OK,
                             RMHS_REASON_ADVISORY);

    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 0, "", "legacy");
    assert_answer_equiv_case("ADVISORY_opaque_found", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_ADVISORY);

    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 0, "akumi/map/bird");
    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 3, "akumi/map/bird", "akumi");
    assert_answer_equiv_case("ADVISORY_keyed_local_ver0", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_ADVISORY);

    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 3, "akumi/map/bird");
    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 0, "akumi/map/bird", "akumi");
    assert_answer_equiv_case("ADVISORY_keyed_peer_ver0", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK, RMHS_REASON_ADVISORY);

    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 3, "");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 0, "", "mod");
    assert_answer_equiv_case("ADVISORY_unkeyed_peer_ver0", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_OK,
                             RMHS_REASON_ADVISORY);

    /* 5. SAME_ID_DIFF_CONTENT: T8 same id diff key (ver 0 & ver!=0), same key diff ver (same id & cross id),
     *    unkeyed diff ver, optional non-cosmetic -> DEGRADE */
    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 0, "anjanath/item/scale");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 0, "gu-levels/item/ticket", "gu-levels");
    assert_answer_equiv_case("SAME_ID_DIFF_KEY_T8_ver0", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_SAME_ID_DIFF_CONTENT);

    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 1, "anjanath/item/scale");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 2, "anjanath/item/scale", "anjanath");
    assert_answer_equiv_case("SAME_KEY_DIFF_VER_same_id", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_SAME_ID_DIFF_CONTENT);

    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3510, 0, 2, "anjanath/item/scale", "anjanath");
    assert_answer_equiv_case("SAME_KEY_DIFF_VER_cross_id", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_SAME_ID_DIFF_CONTENT);

    d = make_dep(RMHS_CAT_REWARD, RMHS_DEP_REQUIRED, 3180, 1, "");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 2, "", "anjanath");
    assert_answer_equiv_case("SAME_ID_DIFF_VER_unkeyed", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_SAME_ID_DIFF_CONTENT);

    d = make_dep(RMHS_CAT_REWARD, 0, 3180, 1, "anjanath/item/scale");
    p = make_provider(RMHS_CAT_REWARD, RMHS_KIND_ITEM, 3180, 0, 2, "anjanath/item/scale", "anjanath");
    assert_answer_equiv_case("SAME_ID_DIFF_CONTENT_optional_degrade", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_SAME_ID_DIFF_CONTENT);

    /* 6. BEHAVIOR_MISMATCH: required (BLOCK), cosmetic (DEGRADE), optional (DEGRADE) */
    d = make_dep(RMHS_CAT_BEHAVIOR, RMHS_DEP_REQUIRED, 0, 1, "akumi/proto/sleep");
    p = make_provider(RMHS_CAT_BEHAVIOR, RMHS_KIND_NONE, 0, 0, 2, "akumi/proto/sleep", "akumi");
    assert_answer_equiv_case("BEHAVIOR_MISMATCH_required", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_BEHAVIOR_MISMATCH);

    d = make_dep(RMHS_CAT_BEHAVIOR, RMHS_DEP_COSMETIC, 0, 1, "akumi/proto/fx");
    p = make_provider(RMHS_CAT_BEHAVIOR, RMHS_KIND_NONE, 0, 0, 2, "akumi/proto/fx", "akumi");
    assert_answer_equiv_case("BEHAVIOR_MISMATCH_cosmetic", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_BEHAVIOR_MISMATCH);

    d = make_dep(RMHS_CAT_BEHAVIOR, 0, 0, 1, "akumi/proto/opt");
    p = make_provider(RMHS_CAT_BEHAVIOR, RMHS_KIND_NONE, 0, 0, 2, "akumi/proto/opt", "akumi");
    assert_answer_equiv_case("BEHAVIOR_MISMATCH_optional", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_DEGRADE,
                             RMHS_REASON_BEHAVIOR_MISMATCH);

    /* 7. MAPPING_CONFLICT: keyed vs unkeyed peer, category mismatch, unkeyed versioned diff peer_id */
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 2, "", "legacy");
    assert_answer_equiv_case("MAPPING_CONFLICT_keyed_vs_unkeyed", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_MAPPING_CONFLICT);

    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 0, 2, "akumi/monster/bird");
    p = make_provider(RMHS_CAT_SPECIES, RMHS_KIND_MONSTER, 0x300, 201, 2, "akumi/monster/bird", "akumi");
    assert_answer_equiv_case("MAPPING_CONFLICT_category_mismatch", &d, 1, &ps, NULL, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_MAPPING_CONFLICT);

    /* 8. Format gate (T5/T6), LagComp degrade (T11), Mapping diff advisory (T9) */
    memset(&f_v2, 0, sizeof f_v2);
    f_v2.content_v2 = true;
    f_v2.wid_min = 3;
    d = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
    p = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 2, "akumi/map/bird", "akumi");
    assert_answer_equiv_case("FORMAT_GATE_v1_peer_blocked", &d, 1, &ps, &f_v2, NULL, &h_v1, RMHS_BLOCK,
                             RMHS_REASON_FORMAT_UNSUPPORTED);
    assert_answer_equiv_case("FORMAT_GATE_v2_peer_ok", &d, 1, &ps, &f_v2, NULL, &h_v2, RMHS_OK, RMHS_REASON_NONE);

    rm_hs_eval_options_init(&opts);
    opts.local_lag_comp = false;
    opts.hit_settlement = true;
    assert_answer_equiv_case("LAG_COMP_T11_degrade", &d, 1, &ps, NULL, &opts, &h_lag_off, RMHS_DEGRADE,
                             RMHS_REASON_NONE);

    rm_hs_eval_options_init(&opts);
    opts.local_mapping_known = true;
    opts.local_mapping_version = 99;
    opts.local_mapping_digest[0] = 0x99;
    assert_answer_equiv_case("MAPPING_DIFF_T9_advisory_ok", &d, 1, &ps, NULL, &opts, &h_v1, RMHS_OK, RMHS_REASON_NONE);

    /* 9. Legacy (peer_hello == NULL) and malformed/missing answer */
    {
        RmHsPeerEval ev;
        RmHsAnswer bad;
        memset(&bad, 0, sizeof bad);
        CHECK_EQ(rm_hs_eval_with_answer(&d, 1, NULL, NULL, NULL, NULL, &ev), RMHS_ERR_OK);
        CHECK_EQ(ev.verdict, RMHS_OK);
        CHECK_EQ(ev.reasons[0], RMHS_REASON_ADVISORY);

        CHECK_EQ(rm_hs_eval_with_answer(&d, 1, &f_v2, NULL, NULL, NULL, &ev), RMHS_ERR_OK);
        CHECK_EQ(ev.verdict, RMHS_BLOCK);
        CHECK_EQ(ev.reasons[0], RMHS_REASON_NO_HANDSHAKE);

        CHECK_EQ(rm_hs_eval_with_answer(&d, 1, NULL, NULL, &h_v1, NULL, &ev), RMHS_ERR_ARG);
        CHECK_EQ(rm_hs_eval_with_answer(&d, 1, NULL, NULL, &h_v1, &bad, &ev), RMHS_ERR_MALFORMED);
        CHECK_EQ(rm_hs_eval_with_answer(&d, 1, NULL, NULL, &h_v1, &bad, NULL), RMHS_ERR_ARG);
    }

    /* 10. Duplicate identical deps in D with distinct per-index results */
    {
        RmHsDep dups[2];
        RmHsAnswer ans;
        RmHsPeerEval ev;
        dups[0] = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 2, "akumi/map/bird");
        dups[1] = dups[0];
        memset(&ans, 0, sizeof ans);
        ans.verdict = RMHS_BLOCK;
        ans.result_count = 2;
        ans.results[0].category = dups[0].category;
        ans.results[0].flags = dups[0].flags;
        ans.results[0].id = dups[0].id;
        strcpy(ans.results[0].key, dups[0].key);
        ans.results[0].reason = RMHS_REASON_NONE;
        ans.results[0].peer_id = 78;
        ans.results[0].peer_version_or_hash = 2;
        ans.results[1] = ans.results[0];
        ans.results[1].reason = RMHS_REASON_MISSING;
        ans.results[1].peer_id = 0;
        ans.results[1].peer_version_or_hash = 0;
        ans.reason_count = 1;
        ans.reasons[0] = RMHS_REASON_MISSING;
        CHECK_EQ(rm_hs_eval_with_answer(dups, 2, NULL, NULL, &h_v1, &ans, &ev), RMHS_ERR_OK);
        CHECK_EQ(ev.verdict, RMHS_BLOCK);
        CHECK_EQ(ev.results[0].reason, RMHS_REASON_NONE);
        CHECK_EQ(ev.results[1].reason, RMHS_REASON_MISSING);
    }
}

/* ---- 7. self-check (rm_hs_eval_self) ------------------------------------------------------------- */

static void test_eval_self(void) {
    RmHsHello h_v1 = make_hello(0xBB01, 0x0A000001u, 1, 0x11, false, RMHS_LAG_OFF);
    RmHsHello h_v2 = make_hello(0xBB02, 0x0A000001u, 1, 0x11, true, RMHS_LAG_OFF);
    RmHsProvider provs[2];
    RmHsProviderSet ps = {provs, 2};
    RmHsDep deps[2];
    RmHsFormatReq f_v2;
    RmHsPeerEval ev;

    provs[0] = make_provider(RMHS_CAT_QUEST, RMHS_KIND_QUEST, 0x100, 10000101, 2, "akumi/quest/q1", "akumi");
    provs[1] = make_provider(RMHS_CAT_MAP, RMHS_KIND_MAP, 0x200, 78, 3, "akumi/map/bird", "akumi");
    deps[0] = make_dep(RMHS_CAT_QUEST, RMHS_DEP_REQUIRED, 10000101, 2, "akumi/quest/q1");
    deps[1] = make_dep(RMHS_CAT_MAP, RMHS_DEP_REQUIRED, 78, 3, "akumi/map/bird");

    /* OK even when local_hello.lag_comp == RMHS_LAG_OFF (self-check disables lag degrade) */
    CHECK_EQ(rm_hs_eval_self(deps, 2, NULL, &h_v1, &ps, &ev), RMHS_ERR_OK);
    CHECK_EQ(ev.verdict, RMHS_OK);
    CHECK_EQ(ev.reason_count, 0);

    /* F requires v2: local v1 -> BLOCK(FORMAT_UNSUPPORTED), local v2 -> OK */
    memset(&f_v2, 0, sizeof f_v2);
    f_v2.content_v2 = true;
    CHECK_EQ(rm_hs_eval_self(deps, 2, &f_v2, &h_v1, &ps, &ev), RMHS_ERR_OK);
    CHECK_EQ(ev.verdict, RMHS_BLOCK);
    CHECK_EQ(ev.reasons[0], RMHS_REASON_FORMAT_UNSUPPORTED);

    CHECK_EQ(rm_hs_eval_self(deps, 2, &f_v2, &h_v2, &ps, &ev), RMHS_ERR_OK);
    CHECK_EQ(ev.verdict, RMHS_OK);

    /* Missing local required provider -> BLOCK(MISSING) */
    CHECK_EQ(rm_hs_eval_self(deps, 2, NULL, &h_v1, NULL, &ev), RMHS_ERR_OK);
    CHECK_EQ(ev.verdict, RMHS_BLOCK);
    CHECK_EQ(ev.reasons[0], RMHS_REASON_MISSING);

    /* Error args */
    CHECK_EQ(rm_hs_eval_self(deps, 2, NULL, NULL, &ps, &ev), RMHS_ERR_ARG);
    CHECK_EQ(rm_hs_eval_self(deps, 2, NULL, &h_v1, &ps, NULL), RMHS_ERR_ARG);
    h_v1.lag_comp = 9;
    CHECK_EQ(rm_hs_eval_self(deps, 2, NULL, &h_v1, &ps, &ev), RMHS_ERR_ARG);
}

int main(void) {
    test_kinds();
    test_online_parse_tolerant_and_valid();
    test_online_parse_invalid();
    test_provider_lookup();
    test_build_deps_and_format();
    test_answer_validate();
    test_answer_equivalence_table();
    test_eval_self();
    printf("handshake-deps: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
