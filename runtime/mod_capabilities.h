// Runtime Mods v18 capability IDs (stable, never reused). Shared by Native, Lua and WASM.
//
// A capability answers "does this host provide the interface, and at what version?", not "is the
// subsystem's resource usable right now?" (resource readiness is queried separately, e.g. mod
// readiness or subsystem status). IDs are high16 subsystem | low16 feature; 0 is invalid.
#ifndef MHGU_MOD_CAPABILITIES_H
#define MHGU_MOD_CAPABILITIES_H

#include <stdint.h>

#define RM_CAP_LIFECYCLE_V1 0x0001u  // lifecycle callbacks (RmLifecycleOpsV1) + stage/readiness query
#define RM_CAP_ENVIRONMENT_V1 0x0002u // environment query (RmEnvironmentV1; client now, server/headless reserved for U30)
#define RM_CAP_CONTENT32_V1 0x0003u  // RESERVED placeholder for >0xffff content IDs (U28b); supported=0
// U29 (supported=1, version=1, flags=0): u16 icon slots 128..65535 (host claim range + GU icon registry/draw/
// weapon type/native weapon icon chain are u16; WPN9 register_icon(u8) and native slots 0..127 are unchanged).
#define RM_CAP_ICON16_V1 0x0004u
#define RM_CAP_RENDER_EFFECTS_V1 0x0005u // experimental: optional Effekseer playback export (rm_native_effects_v1)
// U28a (supported=1, version=1, flags=0): host-side u32 catalog IDs for the 8 catalog-only kinds
// (item/equipment/trait/monster/quest/map/recipe/custom; 0x100..0xffffffff, custom 1..0xffffffff). Guest-bound
// kinds (weapon_piece/style_id/model_id/weapon_type) keep their u16 ranges and still reject >0xffff; icon_slot is
// 128..65535 since U29 (u16, capability 0x0004; no save/network/format-v2 change).
// Distinct from CONTENT32_V1 (0x0003), which stays reserved for the full format-v2 U28b (guest/save/network IDs).
#define RM_CAP_CONTENT32_CATALOG_V1 0x0006u

// RmCapabilityQueryV1.flags bits.
#define RM_CAP_FLAG_EXPERIMENTAL 0x1u

#endif
