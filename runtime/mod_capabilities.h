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
#define RM_CAP_ICON16_V1 0x0004u     // RESERVED placeholder for u16 icon slots (U29); supported=0
#define RM_CAP_RENDER_EFFECTS_V1 0x0005u // experimental: optional Effekseer playback export (rm_native_effects_v1)
// RESERVED/PROPOSED for U28a (catalog-only 32-bit IDs; not advertised in B1.1, supported=0): distinct from
// CONTENT32_V1 (0x0003) which stays reserved for the full format-v2 U28b; see IDENTITY doc.
#define RM_CAP_CONTENT32_CATALOG_V1 0x0006u

// RmCapabilityQueryV1.flags bits.
#define RM_CAP_FLAG_EXPERIMENTAL 0x1u

#endif
