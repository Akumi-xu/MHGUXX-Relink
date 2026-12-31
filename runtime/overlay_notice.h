// SPDX-License-Identifier: MulanPSL-2.0
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Any thread. A new notice replaces the previous one. No renderer types needed by callers.
void overlay_notice(const char *title, const char *text);  // 7 s
void overlay_notice_for(const char *title, const char *text, uint32_t ms);  // at least 1000 ms
void overlay_notice_replace(const char *title, const char *text, uint32_t ms);  // replace the same title

#ifdef __cplusplus
}
#endif
