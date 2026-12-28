/* True Raw Display (Forward.5) - manager mod.  Options (config.ini [mod]): raw=1, element_status=1 */
#include "mhf_core.h"
#include <string.h>
static const MHFCore *C; static HANDLE th; static volatile LONG stop;
#define MAXT 8
static BYTE *tpos[MAXT]; static int tidx[MAXT]; static int ntp;
static DWORD g_tbl;                                                           /* table pointer the cache belongs to */

/* The text table lives in the game's heap and is rebuilt by the game around quests.  Everything below runs on a
   background thread, so it NEVER dereferences game memory directly (no IsBadReadPtr + deref): it copies with
   ReadProcessMemory (fails cleanly, never faults, never eats guard pages) and changes one byte with WriteProcessMemory. */
static int rd(const void *src, void *dst, SIZE_T n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), src, dst, n, &got) && got == n; }
static int wr1(void *dst, BYTE v) { SIZE_T got = 0; return WriteProcessMemory(GetCurrentProcess(), dst, &v, 1, &got) && got == 1; }
static int fmt_ok(const BYTE *p, int *len) {                                  /* "...%3d0" / "...%2d0" */
    int n = 0; while (n < 63 && p[n]) n++; *len = n; if (n < 5 || n > 40 || p[n]) return 0;
    return p[n - 1] == '0' && p[n - 2] == 'd' && p[n - 4] == '%' && (p[n - 3] == '3' || p[n - 3] == '2');
}
static int read_table(DWORD *tbl_ptr, DWORD *tbl) {                           /* 1 = ok */
    DWORD base = 0, obj = 0; if (!rd((void*)(C->game_base + 0x546C578), &base, 4) || !base) return 0;
    if (!rd((void*)(base + 0x848), &obj, 4) || obj < 0x10000) return 0; *tbl_ptr = obj; return rd((void*)obj, tbl, 256 * 4);
}
/* one scan; returns number of strings changed */
static int scan(void) {
    DWORD tbl[256], tp = 0; if (!read_table(&tp, tbl)) return 0; int changed = 0;
    for (int i = 0; i < 256; i++) {
        BYTE b[64]; DWORD p = tbl[i]; if (p < 0x10000 || !rd((void*)p, b, 64)) continue; int n; if (!fmt_ok(b, &n)) continue;
        BYTE *at = (BYTE*)p + n - 1;          /* a string already patched no longer ends in '0', so it is skipped by itself */
        if (wr1(at, 0)) { int k; for (k = 0; k < ntp && tpos[k] != at; k++); if (k == ntp && ntp < MAXT) { tpos[ntp] = at; tidx[ntp++] = i; } changed++; MHF_LOG(C, "text format #%d patched", i); }
    }
    return changed;
}
/* the table changes while a quest loads/unloads: wait until it has been stable for a while, and forget what we cached */
static DWORD WINAPI worker(LPVOID x) {
    DWORD last = 0; int stable = 0;
    while (!stop) {
        DWORD tbl[256], tp = 0; int ok = read_table(&tp, tbl);
        if (!ok || tp != last) { if (last || ok) MHF_LOG(C, "text table %s (%08X -> %08X): waiting for it to settle", ok ? "changed" : "unavailable", last, ok ? tp : 0); last = ok ? tp : 0; stable = 0; ntp = 0; g_tbl = 0; }
        else if (++stable >= 3) { g_tbl = tp; scan(); }                   /* ~3 s of an unchanged table */
        for (int q = 0; q < 10 && !stop; q++) Sleep(100);
    }
    return 0;
}

/* the permanent patch hooks sprintf / vsnprintf inside mhfo.dll: with the option off, put their first bytes back while the mod runs */
static void unhook_permanent(void) {
    static const DWORD at[2] = { 0x9C72E7, 0x9C9088 };
    static const BYTE hooked[2][6] = { { 0xE9, 0x34, 0xCE, 0x01, 0x00, 0x90 }, { 0xE9, 0xAB, 0xB0, 0x01, 0x00, 0x90 } };
    static const BYTE stock[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20 };
    for (int i = 0; i < 2; i++) {
        BYTE cur[6];
        if (rd((void*)(C->game_base + at[i]), cur, 6) && !memcmp(cur, hooked[i], 6) && !MHF_PATCH(C, at[i], hooked[i], stock, 6))
            MHF_LOG(C, "element/status OFF: permanent hook %d lifted for now", i);
    }
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; int did = 0, want = 0;
    if (MHF_CFG_INT(C, "raw", 1)) {
        static const DWORD ex[11] = {480, 120, 520, 230, 140, 120, 140, 480, 520, 230, 120}; DWORD nw[11]; for (int i = 0; i < 11; i++) nw[i] = 100;
        DWORD cur[11]; want++;
        if (rd((void*)(C->game_base + 0xB75030), cur, 44) && !memcmp(cur, nw, 44)) { did++; MHF_LOG(C, "true raw: the DLL file is already patched permanently - nothing to do"); }
        else { int r = MHF_PATCH(C, 0xB75030, ex, nw, 44); if (!r) { did++; MHF_LOG(C, "true raw ON"); } else MHF_LOG(C, "raw table patch failed (%d)", r); }
    }
    else {                                                   /* option off but the DLL file is patched permanently: show the normal (inflated) values while the mod runs */
        static const DWORD ex[11] = {480, 120, 520, 230, 140, 120, 140, 480, 520, 230, 120}; DWORD nw[11], cur[11]; for (int i = 0; i < 11; i++) nw[i] = 100;
        if (rd((void*)(C->game_base + 0xB75030), cur, 44) && !memcmp(cur, nw, 44) && !MHF_PATCH(C, 0xB75030, nw, ex, 44)) MHF_LOG(C, "true raw OFF: file is patched, showing the normal values for now");
    }
    if (!MHF_CFG_INT(C, "element_status", 1)) {
        unhook_permanent();
        static const char e0 = '0', z = 0; BYTE c1 = 1, c2 = 1; rd((void*)(C->game_base + 0xC0817B), &c1, 1); rd((void*)(C->game_base + 0xC08183), &c2, 1);
        if (!c1) MHF_PATCH(C, 0xC0817B, &z, &e0, 1);
        if (!c2) MHF_PATCH(C, 0xC08183, &z, &e0, 1);
        if (!c1 || !c2) MHF_LOG(C, "element/status OFF: file is patched, showing the normal values for now");
    }
    if (MHF_CFG_INT(C, "element_status", 1)) {
        static const char e0 = '0', z = 0; want++;
        BYTE c1 = 1, c2 = 1; rd((void*)(C->game_base + 0xC0817B), &c1, 1); rd((void*)(C->game_base + 0xC08183), &c2, 1);
        int r1 = c1 == 0 ? 0 : MHF_PATCH(C, 0xC0817B, &e0, &z, 1), r2 = c2 == 0 ? 0 : MHF_PATCH(C, 0xC08183, &e0, &z, 1);
        if (!r1 || !r2) did++; else MHF_LOG(C, "format strings not as expected (%d,%d)", r1, r2);
        stop = 0; th = CreateThread(NULL, 0, worker, NULL, 0, NULL); MHF_LOG(C, "true element/status ON");
    }
    return (want && !did) ? -1 : 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {
    if (th) { stop = 1; WaitForSingleObject(th, 5000); CloseHandle(th); th = NULL; }
    DWORD tbl[256], tp = 0;                                                    /* put the text back only where the table is still the same */
    if (ntp && read_table(&tp, tbl) && tp == g_tbl) for (int k = 0; k < ntp; k++) {
        DWORD p = tbl[tidx[k]], at = (DWORD)(uintptr_t)tpos[k]; BYTE b[64];
        if (p >= 0x10000 && at > p && at - p < 64 && rd((void*)p, b, 64) && b[at - p] == 0) wr1(tpos[k], '0');
    }
    ntp = 0;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
