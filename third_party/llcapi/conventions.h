/* SPDX-License-Identifier: MIT
 * Shared naming and media-type conventions for mods that use the LeviLamina C API.
 * Header-only constants; optional to include.
 */
#ifndef LLCAPI_CONVENTIONS_H
#define LLCAPI_CONVENTIONS_H

/* Common resource media / schema types */
#define LLCAPI_TYPE_OCTET_STREAM "application/octet-stream"
#define LLCAPI_TYPE_JSON         "application/json"
#define LLCAPI_TYPE_TEXT_PLAIN   "text/plain"
#define LLCAPI_TYPE_PNG          "image/png"
#define LLCAPI_TYPE_RGBA8        "image/x-rgba8"
#define LLCAPI_TYPE_LANG_MAP     "llcapi.lang.v1"

/* Common HUD group suggestions */
#define LLCAPI_HUD_GROUP_GENERAL "General"
#define LLCAPI_HUD_GROUP_PERF    "Performance"
#define LLCAPI_HUD_GROUP_WORLD   "World"
#define LLCAPI_HUD_GROUP_PACKS   "Packs"
#define LLCAPI_HUD_GROUP_SHADER  "Shader"

/* Common event hook priorities */
#define LLCAPI_PRIORITY_HIGHEST  1000
#define LLCAPI_PRIORITY_HIGH     100
#define LLCAPI_PRIORITY_NORMAL   0
#define LLCAPI_PRIORITY_LOW      -100
#define LLCAPI_PRIORITY_MONITOR  -1000

/* Copies a UTF-8 string into a LLCAPIValue STRING output buffer. A string that
 * does not fit is cut between two characters. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline void LLCAPI_WriteStringValue(char* dst, uint32_t capacity, char const* src) {
    if (!dst || capacity == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= (size_t)capacity) {
        len = (size_t)capacity - 1u;
        while (len > 0 && ((unsigned char)src[len] & 0xC0u) == 0x80u) --len;
    }
    if (len > 0) {
        memcpy(dst, src, len);
    }
    dst[len] = '\0';
}

#endif /* LLCAPI_CONVENTIONS_H */
