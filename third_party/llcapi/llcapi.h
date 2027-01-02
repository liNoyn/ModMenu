/* SPDX-License-Identifier: MIT
 * LeviLamina C API, version 1: a bidirectional shared hub between LeviLamina client mods.
 *
 *     Mod A  <==>  LeviLaminaCAPI.dll  <==>  Mod B
 *
 * Plain C11 ABI, discovered at run time. Mods never link against LeviLaminaCAPI.lib
 * and keep working when the LeviLamina C API is not installed:
 *
 *     LLCAPITable const* api = LLCAPI_Find(1);
 *     LLCAPIMod me = 0;
 *     if (api && api->open("MyMod", "1.0.0", &me) == LLCAPI_OK) { ... }
 *     ...
 *     api->close(me);   // in disable(), before your DLL can be unloaded
 *
 * Rules:
 *  - Every registered name is "<namespace>:<path>", e.g. "mymod:pack.changed".
 *    The namespace is the mod name given to open(), lower-cased, with any
 *    character outside [a-z0-9_.-] replaced by '_' ("My Mod" ->
 *    "my_mod"). Paths use [a-z0-9_.-/].
 *  - A mod may register/publish/mutate under its own namespace only; any mod
 *    may read, subscribe, hook, acquire resources, borrow services, trigger or
 *    rebind keys, and read/write settings.
 *  - Strings are UTF-8. Inputs are copied unless documented otherwise (service
 *    function tables are borrowed and must stay valid until remove()/close()).
 *  - All functions are thread-safe and reentrant. Callbacks run with no hub
 *    lock held.
 *  - remove() and close() wait until any in-flight removed callback or active
 *    service lease on another thread finishes, so the owning DLL can safely
 *    unload afterwards. Do not hold a lock taken by your own callback when
 *    calling remove() or close().
 *  - A lease counts for the thread that acquired it. remove() and close() do
 *    not wait for leases of the calling thread: the removal is complete, but
 *    they return LLCAPI_E_BUSY, and the service table must stay valid until
 *    those leases are released.
 *  - The function table stays valid until the process exits, even when the
 *    LeviLamina C API mod is unloaded.
 *  - Pointers passed into callbacks are valid only for the duration of the call.
 *  - Versioned structs begin with structSize; initialize it to sizeof(*s).
 *    Fields that the installed LeviLamina C API does not know are ignored; check api->version
 *    before relying on a newer one.
 *  - Future ABI versions only append functions, struct fields, and enum values.
 */
#ifndef LLCAPI_H
#define LLCAPI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LLCAPI_VERSION 1u

typedef uint64_t LLCAPIMod; /* opened mod handle; 0 is never valid */
typedef uint64_t LLCAPIId;  /* registration handle; 0 is never valid */

typedef int32_t LLCAPIStatus;
enum {
    LLCAPI_OK          = 0,
    LLCAPI_E_ARGUMENT  = 1, /* NULL, malformed name, bad structSize or type */
    LLCAPI_E_MOD       = 2, /* mod handle is not open */
    LLCAPI_E_OWNER     = 3, /* name or id belongs to another mod */
    LLCAPI_E_EXISTS    = 4, /* already registered */
    LLCAPI_E_NOT_FOUND = 5, /* target not found */
    LLCAPI_E_REJECTED  = 6, /* out of range, read-only, or owner callback refused / threw */
    LLCAPI_E_FULL      = 7, /* main-thread queue is full, host disabled, or events nested 16 deep */
    LLCAPI_E_CANCELLED = 8, /* event was cancelled by a hook */
    LLCAPI_E_INTERNAL  = 9,
    LLCAPI_E_BUSY      = 10 /* removed, but the calling thread still holds a lease on the service */
};

enum {
    LLCAPI_LOG_ERROR = 1,
    LLCAPI_LOG_WARN  = 2,
    LLCAPI_LOG_INFO  = 3,
    LLCAPI_LOG_DEBUG = 4
};

typedef void (*LLCAPITaskFn)(void* user);

typedef struct LLCAPIModInfo {
    uint32_t    structSize;
    uint32_t    reserved;
    char const* name;
    char const* version;
    char const* nameSpace;
} LLCAPIModInfo;
typedef void (*LLCAPIReadModFn)(void* user, LLCAPIModInfo const* mod);

typedef struct LLCAPIStats {
    uint32_t structSize;
    uint32_t modCount;
    uint32_t subscriptionCount;
    uint32_t resourceCount;
    uint32_t providerCount;
    uint32_t serviceCount;
    uint32_t hudLineCount;
    uint32_t keyCount;
    uint32_t settingCount;
    uint32_t reserved;
    uint64_t eventsDispatched;
    uint64_t hudRevision;
} LLCAPIStats;

/* ---- events ------------------------------------------------------------- */

/* Built-in lifecycle events. Payload is the relevant name, NUL-terminated
 * (size includes the NUL byte), except hub.shutting_down which has size 0. */
#define LLCAPI_EVENT_MOD_OPENED        "llcapi:mod.opened"
#define LLCAPI_EVENT_MOD_CLOSED        "llcapi:mod.closed"
#define LLCAPI_EVENT_RESOURCE_CHANGED  "llcapi:resource.changed"
#define LLCAPI_EVENT_RESOURCE_REMOVED  "llcapi:resource.removed"
#define LLCAPI_EVENT_SERVICE_ADDED     "llcapi:service.added"
#define LLCAPI_EVENT_SERVICE_REMOVED   "llcapi:service.removed"
#define LLCAPI_EVENT_HUD_CHANGED       "llcapi:hud.changed"
#define LLCAPI_EVENT_KEY_ADDED         "llcapi:key.added"
#define LLCAPI_EVENT_KEY_CHANGED       "llcapi:key.changed"
#define LLCAPI_EVENT_KEY_REMOVED       "llcapi:key.removed"
#define LLCAPI_EVENT_SETTING_ADDED     "llcapi:setting.added"
#define LLCAPI_EVENT_SETTING_CHANGED   "llcapi:setting.changed"
#define LLCAPI_EVENT_SETTING_REMOVED   "llcapi:setting.removed"
#define LLCAPI_EVENT_HUB_SHUTTING_DOWN "llcapi:hub.shutting_down"

/* Event dispatch flags. */
#define LLCAPI_EVENT_CANCELLABLE 1u /* synchronous hooks may cancel the event */
#define LLCAPI_EVENT_MUTABLE     2u /* synchronous hooks may rewrite event data */

/* Subscription flags. */
#define LLCAPI_SUB_ON_MAIN_THREAD    1u /* deliver asynchronously on client thread */
#define LLCAPI_SUB_RECEIVE_CANCELLED 2u /* invoke even after an earlier hook cancelled */

typedef struct LLCAPIEvent {
    uint32_t    structSize;
    uint32_t    flags;
    char const* name;
    char const* sender;    /* publishing mod name */
    void const* data;      /* 16-byte aligned; NULL when size == 0 */
    uint32_t    size;      /* byte length of data */
    int32_t     cancelled; /* nonzero if cancelled */
} LLCAPIEvent;

/* Opaque context passed to synchronous event hooks (NULL for async main-thread
 * deliveries). Valid only until the callback returns. */
typedef struct LLCAPIEventCtx LLCAPIEventCtx;

typedef void (*LLCAPIEventFn)(void* user, LLCAPIEvent const* event, LLCAPIEventCtx* ctx);

typedef struct LLCAPISubscribeDesc {
    uint32_t       structSize;
    uint32_t       flags;
    int32_t        priority; /* higher runs first; default 0 */
    uint32_t       reserved;
    char const*    pattern;  /* exact name, prefix ending with '*', or "*" */
    LLCAPIEventFn callback;
    void*          user;
} LLCAPISubscribeDesc;

typedef struct LLCAPIDispatchReq {
    uint32_t    structSize;
    uint32_t    flags; /* LLCAPI_EVENT_CANCELLABLE | LLCAPI_EVENT_MUTABLE */
    char const* name;
    void const* data;
    uint32_t    size;
    uint32_t    reserved;
} LLCAPIDispatchReq;

/* Result of dispatchEvent(). If handle != NULL, release with
 * releaseDispatchResult(). */
typedef struct LLCAPIDispatchResult {
    uint32_t    structSize;
    int32_t     cancelled; /* nonzero if cancelled by a hook */
    int32_t     modified;  /* nonzero if rewritten by a hook */
    uint32_t    size;      /* byte length of final data (valid when modified != 0) */
    void const* data;      /* 16-byte aligned final data (valid when modified != 0) */
    void*       handle;    /* private */
} LLCAPIDispatchResult;

/* ---- resources ---------------------------------------------------------- */

/* Immutable, ref-counted block of bytes (texture, language table, shader state,
 * etc.). Stays valid until releaseResource(), even if replaced or cleared. */
typedef struct LLCAPIResource {
    uint32_t    structSize;
    uint32_t    reserved;
    void const* data;     /* 16-byte aligned */
    uint64_t    size;
    char const* type;     /* agreed media/schema type, e.g. "image/png" */
    uint64_t    revision; /* monotonically increases on every update */
    void*       handle;   /* private */
} LLCAPIResource;

typedef struct LLCAPIResourceInfo {
    uint32_t    structSize;
    uint32_t    reserved;
    char const* name;
    char const* type;
    uint64_t    size;
    uint64_t    revision;
} LLCAPIResourceInfo;
typedef void (*LLCAPIReadResourceFn)(void* user, LLCAPIResourceInfo const* info);

typedef struct LLCAPIReply LLCAPIReply;
/* Produces a resource on demand: call api->replyResource() (revision = 0,
 * unversioned) or api->replyResourceVersioned() (provider-owned revision)
 * once, or skip both if no such resource exists (allowing broader providers
 * to fall back). Runs on the requesting thread. */
typedef void (*LLCAPIProvideFn)(void* user, char const* name, LLCAPIReply* reply);

/* ---- typed services ----------------------------------------------------- */

typedef struct LLCAPIServiceInfo {
    uint32_t    structSize;
    uint32_t    version;
    char const* name;
    char const* owner;
} LLCAPIServiceInfo;
typedef void (*LLCAPIReadServiceFn)(void* user, LLCAPIServiceInfo const* info);

/* Scoped borrow of a typed service table. While held, the owning mod's
 * remove()/close() waits for releaseService(), guaranteeing unload safety even
 * across threads. Pair every successful acquireService() with releaseService(). */
typedef struct LLCAPIServiceLease {
    uint32_t    structSize;
    uint32_t    version;
    void const* table;
    void*       handle; /* private */
} LLCAPIServiceLease;

/* ---- HUD ---------------------------------------------------------------- */

/* A line of HUD text. The LeviLamina C API does not draw; HUD mods read and render lines. */
typedef struct LLCAPIHudLine {
    uint32_t    structSize;
    uint32_t    color; /* 0xAARRGGBB; 0 = HUD mod's default */
    int32_t     order; /* lower first; ties sorted by name */
    uint32_t    reserved;
    char const* name;
    char const* group; /* optional category/group; may be NULL */
    char const* text;
} LLCAPIHudLine;
typedef void (*LLCAPIReadHudFn)(void* user, LLCAPIHudLine const* line);

/* ---- keys --------------------------------------------------------------- */

/* Where a key works. Keys used inside a screen do not disturb a key
 * that only works while playing. */
#define LLCAPI_KEY_IN_GAME   1u /* while playing, no screen open */
#define LLCAPI_KEY_IN_SCREEN 2u /* while a screen is open */

/* A keybind action. The owning mod detects its own input; the LeviLamina C API tracks all
 * actions, detects conflicts (using canonical chord comparison), and lets
 * other mods rebind or trigger them. */
typedef struct LLCAPIKey {
    uint32_t    structSize;
    uint32_t    conflicts; /* out: how many keys of other mods clash with this one */
    char const* name;
    char const* label;
    char const* keys; /* e.g. "LEFT_CONTROL,C"; "" when unbound */
    void (*onPress)(void* user);                 /* may be NULL */
    int (*onBind)(void* user, char const* keys); /* nonzero accepts; NULL = read-only */
    void* user;
    uint32_t contexts; /* LLCAPI_KEY_IN_GAME | LLCAPI_KEY_IN_SCREEN; 0 = both */
    uint32_t reserved;
} LLCAPIKey;
/* Callback and user fields are NULL during enumeration. */
typedef void (*LLCAPIReadKeyFn)(void* user, LLCAPIKey const* key);

/* ---- settings ----------------------------------------------------------- */

enum {
    LLCAPI_VAL_BOOL   = 1,
    LLCAPI_VAL_INT    = 2,
    LLCAPI_VAL_FLOAT  = 3,
    LLCAPI_VAL_ENUM   = 4,
    LLCAPI_VAL_STRING = 5
};

typedef struct LLCAPIValue {
    uint32_t structSize;
    uint32_t type;
    int64_t  i; /* BOOL (0/1), INT, ENUM (0-based index) */
    double   f; /* FLOAT */
    /* STRING: on get, caller provides buffer and byte capacity (truncated and
     * NUL-terminated). On set, NUL-terminated input string; capacity ignored. */
    char*    text;
    uint32_t capacity;
    uint32_t reserved;
} LLCAPIValue;

#define LLCAPI_SETTING_HIDDEN    1u /* hide from settings UI */
#define LLCAPI_SETTING_READ_ONLY 2u /* cannot be modified via setSetting() */

typedef struct LLCAPISetting {
    uint32_t    structSize;
    uint32_t    type;
    uint32_t    flags;
    uint32_t    reserved;
    char const* name;
    char const* tab;     /* NULL -> "General" */
    char const* label;   /* NULL -> path portion of name */
    char const* tooltip; /* may be NULL */
    double      min;     /* INT/FLOAT; min == max means unbounded */
    double      max;
    double      step;    /* FLOAT; <= 0 means continuous */
    char const* choices; /* ENUM: double-NUL terminated ("Low\0High\0") */
    void (*get)(void* user, LLCAPIValue* out);        /* copy strings into out->text */
    int (*set)(void* user, LLCAPIValue const* value); /* nonzero accepts; may be NULL */
    void* user;
} LLCAPISetting;
/* get, set, and user are NULL during enumeration. */
typedef void (*LLCAPIReadSettingFn)(void* user, LLCAPISetting const* setting);

/* ---- the function table ------------------------------------------------- */

typedef struct LLCAPITable {
    uint32_t version;
    uint32_t structSize;

    /* Lifecycle & host */
    LLCAPIStatus (*open)(char const* name, char const* version, LLCAPIMod* out);
    LLCAPIStatus (*close)(LLCAPIMod mod);
    LLCAPIStatus (*remove)(LLCAPIMod mod, LLCAPIId id);
    LLCAPIStatus (*log)(LLCAPIMod mod, int32_t level, char const* text);
    LLCAPIStatus (*readMods)(LLCAPIReadModFn read, void* user);
    LLCAPIStatus (*getModInfo)(char const* nameOrNamespace, LLCAPIReadModFn read, void* user);
    LLCAPIStatus (*getStats)(LLCAPIStats* out);
    LLCAPIStatus (*runOnMainThread)(LLCAPIMod mod, LLCAPITaskFn fn, void* user);
    int32_t (*isMainThread)(void);

    /* Event bus */
    LLCAPIStatus (*subscribe)(LLCAPIMod mod, LLCAPISubscribeDesc const* desc, LLCAPIId* out);
    LLCAPIStatus (*publish)(LLCAPIMod mod, char const* event, void const* data, uint32_t size);
    LLCAPIStatus (*dispatchEvent)(LLCAPIMod mod, LLCAPIDispatchReq const* req, LLCAPIDispatchResult* result);
    void (*releaseDispatchResult)(LLCAPIDispatchResult* result);
    LLCAPIStatus (*cancelEvent)(LLCAPIEventCtx* ctx);
    LLCAPIStatus (*rewriteEvent)(LLCAPIEventCtx* ctx, void const* data, uint32_t size);

    /* Shared resources */
    LLCAPIStatus (*setResource)(LLCAPIMod mod, char const* name, char const* type, void const* data, uint64_t size);
    LLCAPIStatus (*clearResource)(LLCAPIMod mod, char const* name);
    LLCAPIStatus (*provideResources)(LLCAPIMod mod, char const* prefix, LLCAPIProvideFn fn, void* user,
                                      LLCAPIId* out);
    LLCAPIStatus (*replyResource)(LLCAPIReply* reply, char const* type, void const* data, uint64_t size);
    LLCAPIStatus (*replyResourceVersioned)(LLCAPIReply* reply, char const* type, void const* data, uint64_t size,
                                            uint64_t revision);
    LLCAPIStatus (*acquireResource)(char const* name, LLCAPIResource* out);
    void (*releaseResource)(LLCAPIResource* resource);
    LLCAPIStatus (*readResources)(char const* prefix, LLCAPIReadResourceFn read, void* user);
    uint64_t (*resourceRevision)(char const* name);

    /* Typed services */
    LLCAPIStatus (*addService)(LLCAPIMod mod, char const* name, uint32_t version, void const* table, LLCAPIId* out);
    LLCAPIStatus (*getService)(char const* name, uint32_t minVersion, void const** table, uint32_t* outVersion);
    LLCAPIStatus (*acquireService)(char const* name, uint32_t minVersion, LLCAPIServiceLease* out);
    void (*releaseService)(LLCAPIServiceLease* lease);
    LLCAPIStatus (*readServices)(char const* prefix, LLCAPIReadServiceFn read, void* user);

    /* HUD hub */
    LLCAPIStatus (*setHudLine)(LLCAPIMod mod, LLCAPIHudLine const* line);
    LLCAPIStatus (*clearHudLine)(LLCAPIMod mod, char const* name);
    LLCAPIStatus (*readHud)(LLCAPIReadHudFn read, void* user);
    uint64_t (*hudRevision)(void);

    /* Keybind hub */
    LLCAPIStatus (*addKey)(LLCAPIMod mod, LLCAPIKey const* key, LLCAPIId* out);
    LLCAPIStatus (*updateKey)(LLCAPIMod mod, char const* name, char const* keys);
    LLCAPIStatus (*bindKey)(char const* name, char const* keys);
    LLCAPIStatus (*pressKey)(char const* name);
    LLCAPIStatus (*readKeys)(LLCAPIReadKeyFn read, void* user);

    /* Settings hub */
    LLCAPIStatus (*addSetting)(LLCAPIMod mod, LLCAPISetting const* setting, LLCAPIId* out);
    LLCAPIStatus (*setOnSave)(LLCAPIMod mod, LLCAPITaskFn fn, void* user);
    LLCAPIStatus (*notifySettingsSaved)(char const* modNameOrNull);
    LLCAPIStatus (*getSetting)(char const* name, LLCAPIValue* value);
    LLCAPIStatus (*setSetting)(char const* name, LLCAPIValue const* value);
    LLCAPIStatus (*readSettings)(char const* prefix, LLCAPIReadSettingFn read, void* user);

    /* The keys of other mods that clash with this one: the same chord in the
     * same context. CONTROL, SHIFT and ALT without a side match both sides. */
    LLCAPIStatus (*readKeyConflicts)(char const* name, LLCAPIReadKeyFn read, void* user);
} LLCAPITable;

/* Exported by LeviLaminaCAPI.dll. Returns NULL if the LeviLamina C API is older than minVersion. */
typedef LLCAPITable const* (*LLCAPI_GetApiFn)(uint32_t minVersion);

/* Zero-initializes a versioned struct and sets its structSize:
 *     LLCAPIHudLine line = LLCAPI_ZERO_INIT(LLCAPIHudLine);
 * Works identically in C11 and C++20. */
#define LLCAPI_ZERO_INIT(Type) { (uint32_t)sizeof(Type) }

/* ABI probing helpers for forward/backward compatibility across versions. */
#define LLCAPI_HAS(api, field)                                                                                    \
    ((api) != NULL && (api)->structSize >= (uint32_t)(offsetof(LLCAPITable, field) + sizeof((api)->field)) &&           \
     (api)->field != NULL)

#define LLCAPI_STRUCT_HAS(ptr, Type, field)                                                                           \
    ((ptr) != NULL && (ptr)->structSize >= (uint32_t)(offsetof(Type, field) + sizeof(((Type const*)0)->field)))

/* Human-readable name for any LLCAPIStatus value (for logging/diagnostics). */
static inline char const* LLCAPI_StatusString(LLCAPIStatus status) {
    switch (status) {
    case LLCAPI_OK:          return "LLCAPI_OK";
    case LLCAPI_E_ARGUMENT:  return "LLCAPI_E_ARGUMENT";
    case LLCAPI_E_MOD:       return "LLCAPI_E_MOD";
    case LLCAPI_E_OWNER:     return "LLCAPI_E_OWNER";
    case LLCAPI_E_EXISTS:    return "LLCAPI_E_EXISTS";
    case LLCAPI_E_NOT_FOUND: return "LLCAPI_E_NOT_FOUND";
    case LLCAPI_E_REJECTED:  return "LLCAPI_E_REJECTED";
    case LLCAPI_E_FULL:      return "LLCAPI_E_FULL";
    case LLCAPI_E_CANCELLED: return "LLCAPI_E_CANCELLED";
    case LLCAPI_E_INTERNAL:  return "LLCAPI_E_INTERNAL";
    case LLCAPI_E_BUSY:      return "LLCAPI_E_BUSY";
    default:                  return "LLCAPI_E_UNKNOWN";
    }
}

#ifdef __cplusplus
}
#endif

/* Runtime discovery helper; returns NULL when LeviLaminaCAPI.dll is not loaded. */
#if defined(_WIN32) && !defined(LLCAPI_NO_FIND)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
static inline LLCAPITable const* LLCAPI_Find(uint32_t minVersion) {
    HMODULE          dll = GetModuleHandleW(L"LeviLaminaCAPI.dll");
    LLCAPI_GetApiFn get = dll ? (LLCAPI_GetApiFn)(void*)GetProcAddress(dll, "LLCAPI_GetApi") : NULL;
    return get ? get(minVersion) : NULL;
}
#endif

#endif /* LLCAPI_H */
