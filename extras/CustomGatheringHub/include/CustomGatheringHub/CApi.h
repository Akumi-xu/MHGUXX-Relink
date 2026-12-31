#ifndef CUSTOM_GATHERING_HUB_C_API_H
#define CUSTOM_GATHERING_HUB_C_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(CGH_STATIC)
#  define CGH_EXPORT
#elif defined(_WIN32)
#  if defined(CGH_BUILD_DLL)
#    define CGH_EXPORT __declspec(dllexport)
#  else
#    define CGH_EXPORT __declspec(dllimport)
#  endif
#else
#  define CGH_EXPORT __attribute__((visibility("default")))
#endif

#define CGH_C_API_VERSION 1u

typedef struct CghApiV1 {
    uint32_t size;    /* sizeof(CghApiV1) */
    uint32_t version; /* CGH_C_API_VERSION */

    int32_t (*is_initialized)(void);
    int32_t (*register_hub_json)(const char* json_utf8);
    int32_t (*unregister_hub)(const char* hub_id);
    int32_t (*has_hub)(const char* hub_id);
    uint32_t (*hub_count)(void);

    int32_t (*is_in_gathering_hub)(void);
    int32_t (*is_current_hub_loaded)(void);
    int32_t (*is_interaction_allowed)(void);
    int32_t (*get_current_hub_id)(char* out_buf, uint32_t buf_cap);
    int32_t (*get_current_scene_id)(char* out_buf, uint32_t buf_cap);
    int32_t (*get_current_hub_state)(void);

    int32_t (*load_scene)(const char* hub_id);
    int32_t (*unload_scene)(const char* hub_id);
    int32_t (*switch_scene)(const char* target_hub_id);

    int32_t (*supports_native_dynamic_spawn)(uint32_t object_type);
    const char* (*error_to_string)(int32_t error_code);
    const char* (*get_last_error)(void);
} CghApiV1;

typedef const CghApiV1* (*CghGetApiV1Fn)(void);

CGH_EXPORT const CghApiV1* cgh_get_api_v1(void);

#ifdef __cplusplus
}
#endif

#endif /* CUSTOM_GATHERING_HUB_C_API_H */
