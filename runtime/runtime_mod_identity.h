// B1.2b content identity mapping: limits/types shared by runtime_mod.c, runtime_mod_identity.inc and the
// compatibility report. Internal (not public ABI/API): logical keys are declared in existing content_meta JSON.
#ifndef MHGU_RUNTIME_MOD_IDENTITY_H
#define MHGU_RUNTIME_MOD_IDENTITY_H

#include <stdint.h>

#define RM_IDENTITY_SCHEMA 1
#define RM_IDENTITY_FILE_MAX (2u * 1024u * 1024u)  // mapping.json read cap; strictly larger files are unavailable
#define RM_IDENTITY_OWNER_MAX 48                   // same limit as mod ids (name_ok)
#define RM_IDENTITY_OWNER_LEN (RM_IDENTITY_OWNER_MAX + 1)
#define RM_IDENTITY_LOCAL_MAX 64                   // [A-Za-z0-9._:-]{1,64}
#define RM_IDENTITY_KEY_MAX 128                    // <owner>/<kind>/<local>
#define RM_IDENTITY_ALIAS_MAX 8
#define RM_IDENTITY_ALIAS_LEN 128
#define RM_IDENTITY_LEGACY_MAX 8
#define RM_IDENTITY_HASH_LEN 39                    // "sha256:" + 32 lowercase hex chars (first 16 bytes)

enum { RM_IDENTITY_STATUS_ACTIVE = 0, RM_IDENTITY_STATUS_DISABLED = 1, RM_IDENTITY_STATUS_ORPHAN = 2 };

// One mapping entry. Fixed-size so snapshots are plain copies; arrays are kept sorted (aliases byte-order, legacy
// ids ascending) and entries sorted by (kind name, id) in memory and on disk.
typedef struct {
    char owner[RM_IDENTITY_OWNER_MAX + 1];
    uint8_t kind;  // content_kind() slot (canonical kind name is derived from it)
    uint32_t id;
    char key[RM_IDENTITY_KEY_MAX + 1];
    uint32_t legacy_ids[RM_IDENTITY_LEGACY_MAX];
    int nlegacy;
    char aliases[RM_IDENTITY_ALIAS_MAX][RM_IDENTITY_ALIAS_LEN + 1];
    int naliases;
    int status;
    char content_hash[RM_IDENTITY_HASH_LEN + 1];
} RmIdentityEntry;

// Parsed content_meta declaration (B1.2b). has_key=0 is the unkeyed/legacy path: aliases/aliases_ok only matter
// when an existing mapping entry for the same (kind,id,owner) is kept and updated; private/non-JSON meta leaves
// aliases_ok=0 so existing aliases are preserved. content_hash is always the raw-meta digest.
typedef struct {
    int has_key;
    char key[RM_IDENTITY_KEY_MAX + 1];
    int aliases_ok;
    char aliases[RM_IDENTITY_ALIAS_MAX][RM_IDENTITY_ALIAS_LEN + 1];
    int naliases;
    char content_hash[RM_IDENTITY_HASH_LEN + 1];
} RmIdentityDecl;

#endif
