// Minimal multiplayer handshake dependency model (B4-min slice 2a): pure-C `online` declaration parser, provider
// snapshot lookup, dependency (D) / format (F) builders, answer-derived evaluation and self-check.
//
// Scope: pure data model + evaluation glue on top of `mod_handshake.h`. No OS, network, socket, clock, game, file or
// UI dependency; no global mutable state; no heap allocation (callers pass arrays/structs). This module does NOT send
// or receive packets, does NOT wire into the runtime host / game / report, and does NOT implement the gate state
// machine. See docs/RUNTIME-MODS-ABI-V18-HANDSHAKE.md §4.4 for the model, limits and open questions.
//
// Model in one paragraph: a content item (quest, map, monster, behavior, item, equipment, ...) may declare an optional
// top-level `online` object in its existing content_meta JSON. `online.guest_id`/`online.version` identify the
// declaring content item in the guest ID space and its explicit content version; `online.requires[]` lists the
// task/session dependencies (quest/map/species/behavior/equipment/reward) and `online.provides[]` lists behavior
// protocols the item provides; `online.formats` is the declaring item's own format requirement; `online.hit_settlement`
// overrides the "task involves hit/settlement" heuristic. Absent `online` means unkeyed/opaque: dependencies built from
// task info stay unkeyed and version 0, so the core evaluation yields ADVISORY (never a false BLOCK).
//
// Requester path (pure): parse each owner's content_meta -> rm_hs_build_deps() (D) -> rm_hs_build_format() (F) ->
// rm_hs_online_hit_settlement() -> rm_hs_eval_peers()/rm_hs_eval_self() at depart time, or rm_hs_eval_with_answer()
// per ANSWER for join/midjoin. Answerer path (pure): rm_hs_eval_self() or rm_hs_eval_peer() with a provider lookup
// and `fmt = NULL` -> rm_hs_answer_from_eval(). The answer-derived lookup (rm_hs_eval_with_answer) reproduces, for
// every reason the answerer can emit, the same reason the requester would get by evaluating D against the answerer's
// provider snapshot directly; see tests/test_handshake_deps.c for the table-driven equivalence tests.
#ifndef RM_MOD_HANDSHAKE_DEPS_H
#define RM_MOD_HANDSHAKE_DEPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mod_handshake.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- limits -------------------------------------------------------------------------------------- */

#define RMHS_ONLINE_MAX_REQUIRES RMHS_MAX_DEPS      /* 64: online.requires[] items */
#define RMHS_ONLINE_MAX_PROVIDES 32u                /* online.provides[] items */
#define RMHS_ONLINE_JSON_MAX 65536u                 /* content_meta JSON bytes scanned; larger -> treated as non-JSON */
#define RMHS_ONLINE_JSON_DEPTH 24u                  /* nested object/array depth cap; deeper -> treated as non-JSON */
#define RMHS_MAX_LEGACY_IDS 8u                      /* provider legacy catalog ids (same limit as the identity mapping) */
#define RMHS_TASK_MAX_SPECIES 16u                   /* task info species ids accepted by the D builder */
#define RMHS_ONLINE_FMT_U8_MAX 255u                 /* wid_min/save_min/icon_min are u8 (0..255) */

/* ---- content kinds (canonical names from RUNTIME-MODS-ABI-V18-IDENTITY.md §2.1) ------------------- */

/* `RMHS_KIND_NONE` (0) means "no content kind": used by behavior providers, which are protocol declarations with a
 * key+version and no catalog/guest id. `online` strings use the canonical identity kind names. */
enum {
    RMHS_KIND_NONE = 0,
    RMHS_KIND_ITEM,
    RMHS_KIND_EQUIPMENT,
    RMHS_KIND_TRAIT,
    RMHS_KIND_MONSTER,
    RMHS_KIND_QUEST,
    RMHS_KIND_MAP,
    RMHS_KIND_RECIPE,
    RMHS_KIND_CUSTOM,
    RMHS_KIND_WEAPON_PIECE,
    RMHS_KIND_STYLE_ID,
    RMHS_KIND_WEAPON_TYPE,
    RMHS_KIND_MODEL_ID,
    RMHS_KIND_ICON_SLOT
};

/* Canonical kind name ("item", ..., "icon_slot") or "?" for invalid values. */
const char *rm_hs_kind_name(uint8_t kind);
/* Parse a canonical kind name (exact, case-sensitive; "behavior" is NOT a content kind). Returns false on NULL/unknown. */
bool rm_hs_kind_from_name(const char *name, uint8_t *out);

/* ---- online declaration (parsed from content_meta JSON top-level "online") ------------------------ */

/* One `online.requires[]` entry. After a successful parse:
 *   - `category` is RMHS_CAT_*;
 *   - `flags` holds RMHS_DEP_REQUIRED and/or RMHS_DEP_COSMETIC (never both; RMHS_DEP_KEY_RESOLVED is derived by the
 *     builder from the resolved key, never stored here) -- default RMHS_DEP_REQUIRED; `"required":false` gives 0;
 *     `"cosmetic":true` requires `"required":false` (flags=2);
 *   - `key` is "" when absent (mapping key, same syntax as RmHsDep.key), `guest_id`/`id` are 0 when absent, `kind` is
 *     RMHS_KIND_NONE when absent, `version` is 0 when absent/unknown.
 * Behavior requires must carry key + version >= 1 and must not carry guest_id/id/kind. Non-behavior requires need at
 * least one of key/guest_id/id; `id` is a host catalog id (or one of the provider's legacy ids) and needs a kind
 * (derived for quest/map/species, explicit for equipment/reward). `"flags"` is an optional wire-style integer bitmask
 * (bit0 required, bit1 cosmetic, bit2 key_resolved; bits 3..7 invalid); required/cosmetic booleans, when both they and
 * `flags` are present, must agree. See HANDSHAKE §4.4. */
typedef struct RmHsOnlineReq {
    uint8_t category;
    uint8_t flags;
    uint8_t kind;
    char key[RMHS_KEY_MAX + 1];
    uint32_t guest_id;
    uint32_t id;
    uint32_t version;
} RmHsOnlineReq;

/* One `online.provides[]` entry: a behavior protocol provided by the declaring content. v1 only allows
 * `category:"behavior"`; key 1..128; version 1..0xffffffff. */
typedef struct RmHsOnlineProvide {
    uint8_t category; /* always RMHS_CAT_BEHAVIOR */
    char key[RMHS_KEY_MAX + 1];
    uint32_t version;
} RmHsOnlineProvide;

/* Parsed `online` declaration. Zero-initialised = absent/no declaration (present=false). `guest_id`/`version` describe
 * the declaring content item (guest_id 0 = none, version 0 = unknown -> advisory); `formats` is the declaring item's
 * own format requirement; `has_hit_settlement` distinguishes an explicit `false` override from "not declared". */
typedef struct RmHsOnline {
    bool present;
    uint32_t guest_id;
    uint32_t version;
    bool has_hit_settlement;
    bool hit_settlement;
    RmHsFormatReq formats;
    uint8_t requires_count;
    RmHsOnlineReq requires[RMHS_ONLINE_MAX_REQUIRES];
    uint8_t provides_count;
    RmHsOnlineProvide provides[RMHS_ONLINE_MAX_PROVIDES];
} RmHsOnline;

/* Parse the top-level optional `"online"` object out of a content_meta JSON document.
 *   - `out` is always zeroed first; NULL `out` -> RMHS_ERR_ARG. NULL `meta_json` -> present=false, OK.
 *   - Tolerant: non-JSON, truncated/trailing text, a non-object root, a document larger than RMHS_ONLINE_JSON_MAX,
 *     nesting deeper than RMHS_ONLINE_JSON_DEPTH, or no top-level "online" -> present=false, return 0.
 *   - Valid JSON with `"online"` that is not an object -> RMHS_ERR_MALFORMED. Unknown fields anywhere are ignored
 *     (including nested objects/arrays/escapes/numbers/booleans; forward compatible). Known-field type/length/range
 *     errors, duplicate known fields (including duplicate top-level "online"), >64 requires, >32 provides, bad keys,
 *     bad categories/kinds, behavior without key+version>=1, flags conflicts -> RMHS_ERR_MALFORMED and `out` is
 *     zeroed. On error the caller should treat the declaration as invalid (not as "absent"): a broken `online` must
 *     not silently become an opaque/unkeyed dependency set if the owner intended explicit deps.
 * Recognised known fields: top-level `guest_id` (1..0xffffffff), `version` (0..0xffffffff), `requires[]`, `provides[]`,
 * `formats{content_v2,wid_min,save_min,icon_min}`, `hit_settlement` (bool). See HANDSHAKE §4.4. */
int rm_hs_online_parse(const char *meta_json, RmHsOnline *out);

/* ---- provider snapshot --------------------------------------------------------------------------- */

/* Provider status. Only RMHS_PROVIDER_ACTIVE providers are visible to lookups and builders. The snapshot is supplied
 * by the caller: slice 2b is expected to build it from active claims + content_meta/logical keys + identity mapping
 * entries with effective status `active` (disabled/orphan entries excluded or marked here; they are ignored either
 * way). Zero-initialised provider = active, category 0, kind NONE, no ids/key; always set `category`/`kind` (and
 * `status` only to mark non-active entries). */
enum {
    RMHS_PROVIDER_ACTIVE = 0,
    RMHS_PROVIDER_DISABLED = 1,
    RMHS_PROVIDER_ORPHAN = 2
};

/* One provider in a caller-owned snapshot.
 *   - `category`: wire category (RMHS_CAT_QUEST/MAP/SPECIES/BEHAVIOR/EQUIPMENT/REWARD); for content providers it must
 *     agree with `kind` (quest->quest, map->map, species->monster; equipment/reward carry the content kind). Behavior
 *     providers use category BEHAVIOR, kind NONE, key=protocol key, version=protocol version.
 *   - `kind`: content kind (RMHS_KIND_*); required for quest/map/species and for `(kind,id)` matching.
 *   - `catalog_id`: host catalog/claim id (0 = none). `guest_id`: guest-visible id (0 = none/unknown).
 *   - `key`: logical mapping key ("" = unkeyed); `owner`: diagnostic owner mod id ("" = unknown).
 *   - `version`: explicit content version (0 = unknown); `formats`: the provider content's own format requirement.
 *   - `legacy_ids[0..legacy_count)`: older catalog ids (never the primary catalog id). */
typedef struct RmHsProvider {
    uint8_t category;
    uint8_t kind;
    uint8_t status;
    uint32_t catalog_id;
    uint32_t guest_id;
    uint32_t version;
    char key[RMHS_KEY_MAX + 1];
    char owner[RMHS_OWNER_MAX + 1];
    RmHsFormatReq formats;
    uint32_t legacy_ids[RMHS_MAX_LEGACY_IDS];
    size_t legacy_count;
} RmHsProvider;

/* Caller-owned provider array ("active list"). Lookups scan in array order; when two active providers match the same
 * step the first one wins, so callers should order the snapshot deterministically and avoid duplicate keys/guest ids
 * within a category. NULL set or count 0 = empty provider set. */
typedef struct RmHsProviderSet {
    const RmHsProvider *items;
    size_t count;
} RmHsProviderSet;

/* Provider lookup usable directly as RmHsLookupFn (`ctx` is a `const RmHsProviderSet *`; NULL ctx = empty set).
 * Resolution order for a dependency `dep` (matching HANDSHAKE §4.4, frozen for slice 2a):
 *   1. guest id: active provider with the same wire category and `guest_id == dep->id` (skipped for behavior deps and
 *      for dep->id == 0); quest/map/species additionally require kind quest/map/monster;
 *   2. key: active provider with `key == dep->key` (any category; category mismatch is left to the core evaluator,
 *      which turns it into MAPPING_CONFLICT);
 *   3. catalog/legacy: active provider with the same wire category, matching kind (quest/map/species derived; any
 *      kind for equipment/reward), and `catalog_id == dep->id` or `dep->id` in `legacy_ids`.
 * The returned peer view carries the provider's category/key/id/version/owner. `id` is the provider's dependency-facing
 * numeric id: `guest_id` when non-zero, else `catalog_id`. `mapping_conflict` is never set here: provider-level
 * mismatches (keyed request vs unkeyed provider, different key at the same id, different id, category mismatch) are
 * classified by the core evaluator. Returns false when no active provider matches. */
bool rm_hs_provider_lookup(void *ctx, const RmHsDep *dep, RmHsPeerDep *out);

/* ---- task info, D and F builders ----------------------------------------------------------------- */

/* Task info supplied by the caller for the concrete task/session being started. Guest IDs come from the game/task
 * data (host cannot enumerate quest->map/species on its own); 0 = unknown, and `species_count` <=
 * RMHS_TASK_MAX_SPECIES (larger -> RMHS_ERR_ARG). Zero-initialised = empty task info. */
typedef struct RmHsTaskInfo {
    uint32_t quest_id; /* guest quest id (0 = none) */
    uint32_t map_id;   /* guest map id (0 = unknown) */
    uint32_t species[RMHS_TASK_MAX_SPECIES]; /* guest species/monster ids */
    size_t species_count;
} RmHsTaskInfo;

/* Diagnostic counters for the D builder (optional; never affects the built deps). `needed` is the total number of
 * dependencies the inputs produce (also when it exceeds RMHS_MAX_DEPS / out_cap); `truncated` is true exactly when the
 * builder returned RMHS_ERR_BOUNDS for that reason. `unresolved_requires` counts non-behavior requires entries for
 * which no local provider was found (key-only / guest-id-only declarations are kept as built, never dropped). */
typedef struct RmHsBuildDiag {
    size_t needed;
    size_t requires_used;
    size_t unresolved_requires;
    size_t implicit_map;
    size_t implicit_species;
    bool truncated;
} RmHsBuildDiag;

/* Build the local dependency set D for a task/session.
 *
 * Inputs: the parsed `online` declaration of the task/quest content item (NULL = no declaration: no requires, no
 * version, no formats, hit_settlement not overridden); task info (NULL = empty); local provider snapshot (NULL/empty
 * = nothing resolves locally).
 *
 * Composition, in this deterministic order (core does not require an order, but results/digests do):
 *   1. quest item: `task.quest_id` (or `online.guest_id` when task.quest_id is 0 and an active quest provider has that
 *      guest id), resolved against the local quest provider for key/version. Required. `version` = online.version when
 *      non-zero, else the quest provider's version, else 0.
 *   2. `online.requires[]`, grouped by canonical category order quest -> map -> species -> behavior -> equipment ->
 *      reward, preserving declaration order within each category.
 *   3. Task map/species: `task.map_id` and `task.species[]` are folded in so the concrete task's map and target
 *      species are always covered:
 *        - a map requires entry that resolved to no id takes `task.map_id` (first unresolved map entry only);
 *        - species requires entries with no id take the unused `task.species[]` ids in declaration order;
 *        - any still-unused `task.map_id` / `task.species[]` id produces an implicit required dep (map first, then
 *          species in task order) from task info + the matching local provider (key/version if any; otherwise
 *          unkeyed version 0 = opaque/advisory). Implicit map/species deps are emitted before declared requires of
 *          the same category (quest item, then map group, then species group, then behavior, equipment, reward).
 *   4. Per-entry resolution (non-behavior): guest_id -> provider; else key -> provider (any category); else
 *      (kind,id) -> provider by catalog id or legacy id. Behavior entries resolve directly from the declaration.
 *      Dep fields: `id` = requires.guest_id if given, else provider guest_id if non-zero, else provider catalog_id,
 *      else requires.id, else 0 (key-only), with the task fallbacks above; `key` = requires.key if given, else the
 *      resolved provider's key; `version_or_hash` = requires.version if non-zero, else provider version, else 0
 *      (quest item: online.version first); flags = required/cosmetic | RMHS_DEP_KEY_RESOLVED when the dep is keyed.
 *      No match -> the declaration is kept as built: guest_id-only stays unkeyed with version 0/declared version
 *      (never dropped), key-only stays keyed (for self-check / peer MISSING detection), (kind,id) stays unkeyed with
 *      id = requires.id.
 *
 * Validation: task species_count > RMHS_TASK_MAX_SPECIES -> RMHS_ERR_ARG; NULL out/out_count -> RMHS_ERR_ARG;
 * provider keys/ids that would produce an invalid RmHsDep (bad key, category, flags, or id==0 && key empty) ->
 * RMHS_ERR_ARG. `out` is untouched on error except that *out_count is set to 0.
 * Capacity: more than RMHS_MAX_DEPS (64) dependencies, or more than out_cap, -> RMHS_ERR_BOUNDS (never truncated);
 * `diag` (when non-NULL) reports needed/truncated. On success *out_count is the number of deps written (0..64) and
 * diag.truncated=false. Deterministic: identical inputs produce byte-identical deps; no allocation, no globals. */
int rm_hs_build_deps(const RmHsOnline *online, const RmHsTaskInfo *task, const RmHsProviderSet *providers,
                     RmHsDep *out, size_t out_cap, size_t *out_count, RmHsBuildDiag *diag);

/* Build the required v2 format set F for the task/session:
 *   F = online.formats (when `online` is non-NULL) combined with the formats of the local providers resolved for every
 *   dependency in `deps[]` that has the REQUIRED flag (optional/cosmetic deps never raise F; behavior providers have
 *   zero formats). Combine rule: `content_v2` OR-ed; `wid_min`/`save_min`/`icon_min` max-ed; defaults zero. A dep
 *   whose local provider is missing or resolves to a different wire category contributes nothing (online.formats
 *   still applies). NULL online = zero declaration; NULL deps with dep_count 0 allowed; invalid dep_count/pointer ->
 *   RMHS_ERR_ARG. `out` always zeroed first. */
int rm_hs_build_format(const RmHsOnline *online, const RmHsDep *deps, size_t dep_count,
                       const RmHsProviderSet *providers, RmHsFormatReq *out);

/* Hit/settlement helper: `true` when the task involves hit/settlement. An explicit `online.hit_settlement` overrides
 * the heuristic; otherwise the task is a hit/settlement task iff D contains a species dependency. NULL online or
 * absent hit_settlement -> heuristic; deps NULL/0 -> false. */
bool rm_hs_online_hit_settlement(const RmHsOnline *online, const RmHsDep *deps, size_t dep_count);

/* ---- answer validation and answer-derived evaluation ---------------------------------------------- */

/* Validate an ANSWER against the local dependency set D before using it for answer-derived evaluation.
 * Checks: answer != NULL; answer->verdict <= RMHS_BLOCK; reason_count <= 8 and top-level reasons are 1..8, strictly
 * ascending, and none is FORMAT_UNSUPPORTED or NO_HANDSHAKE; result_count == dep_count; each result echoes the local
 * dep's category/flags/id/key exactly; each result reason is 0..8 and not FORMAT_UNSUPPORTED/NO_HANDSHAKE; reason
 * consistency: MISSING requires the required flag, COSMETIC requires the required flag to be clear, BEHAVIOR_MISMATCH
 * requires category behavior. peer_id/peer_version_or_hash are NOT cross-checked against the reason (the answerer's
 * observed ids are what they are; the mapping below is total for every valid reason). Returns 0, RMHS_ERR_ARG (NULL
 * answer, bad dep_count/deps), or RMHS_ERR_MALFORMED (echo/format/reason invalid -> drop the answer). */
int rm_hs_answer_validate(const RmHsAnswer *answer, const RmHsDep *deps, size_t dep_count);

/* Answer-derived lookup rules (HANDSHAKE §4.4). For a validated result `r` of local dep `d`:
 *   NONE               -> found: key=d.key, id=r.peer_id, version=r.peer_version.
 *   MISSING            -> not found (required -> MISSING, non-required -> COSMETIC; opaque unkeyed v1 -> ADVISORY).
 *   COSMETIC           -> r.peer_id==0 (optional/cosmetic missing) -> not found; else found with the local key and the
 *                         answerer's mismatch fields (id=r.peer_id, version=r.peer_version or a guaranteed-different
 *                         fallback).
 *   ADVISORY           -> r.peer_id==0 && unkeyed && d.version==0 -> not found (opaque v1); else found with
 *                         key=d.key, id=r.peer_id ? r.peer_id : d.id, version=0 (so the core yields ADVISORY).
 *   SAME_ID_DIFF_CONTENT -> found. Keyed: when r.peer_id == d.id the peer's key is unknown, so a valid different
 *                         key ("x") is synthesized with id=r.peer_id; otherwise (same-key content mismatch across
 *                         different ids) the local key is kept with a mismatched version. Unkeyed: key empty,
 *                         id=r.peer_id, mismatched version.
 *   BEHAVIOR_MISMATCH  -> found: key=d.key, id=r.peer_id, mismatched version.
 *   MAPPING_CONFLICT   -> found with mapping_conflict=true and category=d.category (always BLOCK).
 * "Mismatched version" = r.peer_version when non-zero and different from d.version, else d.version^1 (or 2 when
 * d.version==1 so the synthesized version is always non-zero and different; 1 when d.version==0).
 * FORMAT_UNSUPPORTED/NO_HANDSHAKE never reach the mapping (answer validation drops them). */

/* Evaluate D against a peer that answered with `answer`.
 *   - peer_hello == NULL: no valid HELLO (legacy/timeout) -> equivalent to rm_hs_eval_peer() with has_hello=false and
 *     no lookup; `answer` is ignored (may be NULL). v1 tasks -> OK+ADVISORY, v2 tasks -> BLOCK(NO_HANDSHAKE).
 *   - peer_hello != NULL: `answer` must be non-NULL (else RMHS_ERR_ARG) and must pass rm_hs_answer_validate() (else
 *     RMHS_ERR_MALFORMED); evaluation uses the answer-derived lookup, the supplied peer HELLO (format gate, lag and
 *     mapping advisories) and `opts` (NULL = defaults; `enabled=false` forces legacy but the answer is still validated
 *     when a HELLO is supplied). `fmt == NULL` means v1 only, as in the core. Returns 0 or RMHS_ERR_ARG /
 *     RMHS_ERR_MALFORMED; on error `out` is unspecified. The returned verdict/reasons/item reasons match a direct
 *     rm_hs_eval_peer() over the same answerer provider snapshot, except that for ADVISORY/unknown-version cases the
 *     peer_version_or_hash echo is 0 (the answer is not trusted for the unknown version; the reason is unchanged). */
int rm_hs_eval_with_answer(const RmHsDep *deps, size_t dep_count, const RmHsFormatReq *fmt,
                           const RmHsEvalOptions *opts, const RmHsHello *peer_hello, const RmHsAnswer *answer,
                           RmHsPeerEval *out);

/* Self-check helper: evaluate the local D against the local provider snapshot with the local HELLO, as if the local
 * side were its own peer. Options are fixed to `enabled=true, local_lag_comp=true, hit_settlement=false,
 * local_mapping_known=false` (self-check is a content/format consistency check; peer-lag and mapping-difference
 * advisories are not applied). `fmt` is the local F (so if F requires v2 and `local_hello` does not declare v2, the
 * format gate yields BLOCK(FORMAT_UNSUPPORTED) -- local format v2 capability matters); `local_hello` must be non-NULL
 * (RMHS_ERR_ARG otherwise) and its lag_comp must be valid (0..2, core rule); `providers` NULL/empty means nothing
 * resolves. Returns 0 or RMHS_ERR_ARG. */
int rm_hs_eval_self(const RmHsDep *deps, size_t dep_count, const RmHsFormatReq *fmt, const RmHsHello *local_hello,
                    const RmHsProviderSet *providers, RmHsPeerEval *out);

#ifdef __cplusplus
}
#endif

#endif /* RM_MOD_HANDSHAKE_DEPS_H */
