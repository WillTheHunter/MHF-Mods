/* MHF Mod Manager - core API for native mods (32-bit, MinGW/MSVC).
 * A mod is a DLL exporting:
 *     int  __cdecl ModInit(const MHFCore *core);   // return 0 = ok, anything else = failed (message via core->log)
 *     void __cdecl ModShutdown(void);              // stop your threads; hooks/patches registered through the core are removed automatically
 * Everything that changes game code/data should go through core->patch / core->hook_regs / core->hook_call so the core can
 * detect conflicts and MERGE several mods that hook the same place. */
#ifndef MHF_CORE_H
#define MHF_CORE_H
#include <windows.h>
#define MHF_CORE_API_VERSION 1

typedef struct MHFRegs { DWORD edi, esi, ebp, esp, ebx, edx, ecx, eax; } MHFRegs;   /* pushad order; esp = value BEFORE the hook, [esp] = return address */
/* regs hook callback: return 0 = continue (next mod's callback, then the original function),
 * return non-zero = "handled": the original function is skipped, regs->eax (and other regs you changed) are used as the result. */
typedef int (__cdecl *MHFRegsCb)(MHFRegs *regs, void *user);

struct MHFCore;
typedef struct MHFCore {
    DWORD size, api_version;
    DWORD game_base;               /* base address of the game module (mhfo.dll / mhfo-hd.dll) */
    const char *game_version;      /* "F5", "G5", "ZZ", "Z" */
    const char *mod_id;
    const char *mod_dir;           /* ends with a backslash */
    const char *config_path;       /* config.ini, section [mod] (written by the manager) */
    void (__cdecl *log)(const struct MHFCore *c, const char *fmt, ...);
    /* write n bytes at game_base+rva. 'expect' (may be NULL) is verified first.
     * 0 ok, -1 expected bytes differ (different game build), -2 conflict with another mod's patch, -3 memory error.
     * Identical patches by two mods are shared; removing one mod keeps the other's. */
    int  (__cdecl *patch)(const struct MHFCore *c, DWORD rva, const void *expect, const void *data, DWORD n);
    /* hook a "call rel32" instruction (E8 xx xx xx xx) at game_base+call_site_rva.  expect_target_rva (0 = don't care) is the
     * function the call must currently go to.  arg_bytes = stack bytes the original function pops (stdcall), used when a callback handles the call.
     * Any number of mods can hook the same site; callbacks run in load order. */
    int  (__cdecl *hook_regs)(const struct MHFCore *c, DWORD call_site_rva, DWORD expect_target_rva, int arg_bytes, MHFRegsCb cb, void *user);
    /* replace the call target by 'handler' (same signature as the original function). *next receives the function to call for the
     * original behaviour (the previous mod's handler or the game's function). Several mods chain automatically. */
    int  (__cdecl *hook_call)(const struct MHFCore *c, DWORD call_site_rva, DWORD expect_target_rva, void *handler, void **next);
    int  (__cdecl *write_mem)(void *addr, const void *data, DWORD n);    /* raw runtime-address write (VirtualProtect handled) */
    int  (__cdecl *cfg_int)(const struct MHFCore *c, const char *key, int def);
    int  (__cdecl *cfg_str)(const struct MHFCore *c, const char *key, char *out, int outlen, const char *def);
} MHFCore;
/* convenience wrappers: pass your MHFCore pointer (stored in ModInit) */
#define MHF_LOG(c, ...)            ((c)->log((c), __VA_ARGS__))
#define MHF_PATCH(c, rva, e, d, n) ((c)->patch((c), (rva), (e), (d), (n)))
#define MHF_HOOK_REGS(c, s, t, ab, cb, u) ((c)->hook_regs((c), (s), (t), (ab), (cb), (u)))
#define MHF_HOOK_CALL(c, s, t, h, nx)     ((c)->hook_call((c), (s), (t), (h), (nx)))
#define MHF_CFG_INT(c, k, d)       ((c)->cfg_int((c), (k), (d)))
#define MHF_CFG_STR(c, k, o, n, d) ((c)->cfg_str((c), (k), (o), (n), (d)))
#endif
