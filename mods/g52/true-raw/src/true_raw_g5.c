/* True Raw Display (Frontier G5 / G5.2) - manager mod.  Options (config.ini [mod]): raw=1, element_status=1.
 * G5.2's mhfo.dll is packed, so nothing is hard-coded that could not be verified: the element/status format strings are checked at their
 * file position and found by pattern otherwise, the raw multiplier table is found by pattern in the running (unpacked) module. Every step is logged. */
#include "mhf_core.h"
#include <string.h>
static const MHFCore *C;
static DWORD image_size(void) { const BYTE *b = (const BYTE*)C->game_base; const IMAGE_DOS_HEADER *d = (const IMAGE_DOS_HEADER*)b; const IMAGE_NT_HEADERS32 *n = (const IMAGE_NT_HEADERS32*)(b + d->e_lfanew); return n->OptionalHeader.SizeOfImage; }
static int rd(const void *src, void *dst, SIZE_T n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), src, dst, n, &got) && got == n; }
/* search the module for 'pat' (n bytes, aligned to 'al'); returns number of matches, first RVA in *first (matches in readable committed pages only) */
static int find(const BYTE *pat, int n, int al, DWORD *first, int maxlist, DWORD *list) {
    DWORD base = C->game_base, size = image_size(), a = base; int cnt = 0; static BYTE buf[0x10000 + 64];
    while (a < base + size) {
        MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery((void*)a, &mi, sizeof mi)) break;
        DWORD ra = (DWORD)(uintptr_t)mi.BaseAddress, re = ra + (DWORD)mi.RegionSize; if (ra < a) ra = a; if (re > base + size) re = base + size;
        if (mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
            for (DWORD p = ra; p < re; ) {
                DWORD chunk = re - p; if (chunk > 0x10000) chunk = 0x10000; DWORD got = chunk + (n - 1 <= re - p - chunk ? n - 1 : re - p - chunk);
                if (!rd((void*)p, buf, got)) break;
                for (DWORD i = 0; i + n <= got; i++) if (((p + i) % al) == 0 && buf[i] == pat[0] && !memcmp(buf + i, pat, n)) {
                    if (i >= chunk) continue;                        /* belongs to the next chunk */
                    if (cnt == 0 && first) *first = p + i - base; if (list && cnt < maxlist) list[cnt] = p + i - base; cnt++;
                }
                p += chunk;
            }
        }
        a = re;
    }
    return cnt;
}
#define RVA_RAWOBJ 0x510F6DC     /* [game+RVA] -> object; [object+0xB0] -> table of weapon-class raw multipliers (loaded from the game data at runtime) */
#define RVA_TXTOBJ 0x510F6E4     /* [game+RVA] -> object; [object+0x8FC] -> array of text format pointers */
#define NRAW 12
static const DWORD RAW_EX[NRAW] = {480, 120, 520, 230, 140, 120, 140, 480, 520, 230, 120, 180};
static int wr(void *dst, const void *src, SIZE_T n) { SIZE_T got = 0; return WriteProcessMemory(GetCurrentProcess(), dst, src, n, &got) && got == n; }
static DWORD g_rawtbl;                                  /* address of the table we changed */
static int raw_table(DWORD *addr) {
    DWORD obj = 0, t = 0; if (!rd((void*)(C->game_base + RVA_RAWOBJ), &obj, 4) || obj < 0x10000) return 0;
    if (!rd((void*)(obj + 0xB0), &t, 4) || t < 0x10000) return 0; *addr = t; return 1;
}
/* text format strings (heap) */
#define MAXT 8
static BYTE *tpos[MAXT]; static DWORD tptr[MAXT]; static int ntp; static DWORD g_txt;
static int fmt_ok(const BYTE *p, int *len) {
    int n = 0; while (n < 63 && p[n]) n++; *len = n; if (n < 5 || n > 40 || p[n]) return 0;
    return p[n - 1] == '0' && p[n - 2] == 'd' && p[n - 4] == '%' && (p[n - 3] == '3' || p[n - 3] == '2');
}
static int txt_table(DWORD *tp, DWORD *tbl) {
    DWORD obj = 0, t = 0; if (!rd((void*)(C->game_base + RVA_TXTOBJ), &obj, 4) || obj < 0x10000) return 0;
    if (!rd((void*)(obj + 0x8FC), &t, 4) || t < 0x10000) return 0; *tp = t; memset(tbl, 0, 256 * 4); static const int cn[] = {256, 128, 64, 48, 32}; for (int k = 0; k < 5; k++) if (rd((void*)t, tbl, cn[k] * 4)) return 1; return 0;
}
static int scan_txt(int logall) {
    DWORD tbl[256], tp = 0; if (!txt_table(&tp, tbl)) return 0; int changed = 0, shown = 0;
    for (int i = 0; i < 256; i++) {
        BYTE b[64]; DWORD p = tbl[i]; if (p < 0x10000 || (p & 0x80000000) || !rd((void*)p, b, 64)) continue; b[63] = 0; int n;
        if (logall && shown < 40) { int j, has = 0; for (j = 0; j < 60 && b[j]; j++) if (b[j] == '%') has = 1; if (has) { shown++; char t[48]; for (j = 0; j < 40 && b[j]; j++) t[j] = (b[j] >= 32 && b[j] < 127) ? (char)b[j] : '.'; t[j] = 0; MHF_LOG(C, "  text[%d] = %s", i, t); } }
        if (!fmt_ok(b, &n)) continue;
        BYTE *at = (BYTE*)p + n - 1; BYTE z = 0;
        if (wr(at, &z, 1)) { if (ntp < MAXT) { tpos[ntp] = at; tptr[ntp++] = p; } changed++; MHF_LOG(C, "text format #%d patched", i); }
    }
    return changed;
}
#include "txtfix.h"
static volatile LONG stop; static HANDLE th; static int g_raw_on, g_txt_on, g_bloat; static DWORD g_bloated;
static HANDLE g_ev;                                     /* element/status OFF: tells an older permanent loader to leave the text alone */
static DWORD WINAPI worker(LPVOID x) {
    DWORD lastraw = 0, lasttxt = 0; int stable = 0;
    while (!stop) {
        if (g_raw_on) {
            DWORD t = 0, cur[NRAW];
            if (raw_table(&t) && rd((void*)t, cur, sizeof cur)) {
                if (!memcmp(cur, RAW_EX, sizeof cur)) { DWORD nw[NRAW]; for (int i = 0; i < NRAW; i++) nw[i] = 100; if (wr((void*)t, nw, sizeof nw)) { g_rawtbl = t; if (t != lastraw) MHF_LOG(C, "true raw ON: multiplier table at %08X set to 100", t); lastraw = t; } }
            }
        }
        if (g_bloat) {                                  /* raw switch OFF while the permanent patch sets true raw: show the game's multiplied numbers again */
            DWORD t = 0, cur[NRAW];
            if (raw_table(&t) && rd((void*)t, cur, sizeof cur)) { int all = 1; for (int i = 0; i < NRAW; i++) if (cur[i] != 100) all = 0; if (all && wr((void*)t, RAW_EX, sizeof RAW_EX)) { if (t != g_bloated) MHF_LOG(C, "bloated raw: multiplier table at %08X put back to the game's numbers", t); g_bloated = t; } }
        }
        if (g_txt_on) {
            DWORD tbl[256], tp = 0; int ok = txt_table(&tp, tbl);
            if (!ok || tp != lasttxt) { if (lasttxt || ok) MHF_LOG(C, "text table %s (%08X -> %08X): waiting for it to settle", ok ? "changed" : "unavailable", lasttxt, ok ? tp : 0); lasttxt = ok ? tp : 0; stable = 0; ntp = 0; g_txt = 0; }
            else if (++stable == 3) { g_txt = tp; MHF_LOG(C, "text table %08X settled, scanning", tp); scan_txt(1); }
            else if (stable > 3 && stable % 3 == 0) scan_txt(0);
        }
        if (!g_txt_on) {                                /* element/status OFF while the permanent patch trimmed the text: put the 0 back */
            DWORD tbl[256], tp = 0; if (txt_table(&tp, tbl)) { int n = 0; for (int i = 0; i < 256; i++) n += txt_fix(tbl[i], 1); if (n) MHF_LOG(C, "bloated element/status: %d text formats put back", n); }
        }
        for (int q = 0; q < 10 && !stop; q++) Sleep(100);
    }
    return 0;
}
static int patch_raw(void) { g_raw_on = 1; return 1; }
static int patch_fmt(void) {
    static const char e0 = '0', z = 0; static const BYTE pat[] = "%3d0\0\0\0\0%2d0\0"; DWORD at = 0; int ok = 0;
    BYTE c1 = 1, c2 = 1; rd((void*)(C->game_base + 0x1032D93), &c1, 1); rd((void*)(C->game_base + 0x1032D9B), &c2, 1);
    int r1 = c1 == 0 ? 0 : MHF_PATCH(C, 0x1032D93, &e0, &z, 1), r2 = c2 == 0 ? 0 : MHF_PATCH(C, 0x1032D9B, &e0, &z, 1);
    if (!r1 && !r2) { MHF_LOG(C, "format strings patched at the known G5.2 position"); return 1; }
    int n = find(pat, 12, 1, &at, 1, NULL);
    if (n == 1) { r1 = MHF_PATCH(C, at + 3, &e0, &z, 1); r2 = MHF_PATCH(C, at + 11, &e0, &z, 1); MHF_LOG(C, "format strings found by pattern at RVA %08X: %d,%d", at, r1, r2); ok = !r1 && !r2; }
    else MHF_LOG(C, "format strings not found (%d matches, known position gave %d,%d)", n, r1, r2);
    return ok;
}
/* mhfo.dll replaced by the permanently patched copy: a switch that is OFF puts the game's own instructions back in memory (the manager undoes this on unload) */
static const BYTE HOOK_STOCK[6] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20};
static const struct { DWORD rva; BYTE now[6]; } HOOKS[2] = { {0xD01036, {0xE9, 0x25, 0xBA, 0xD8, 0x04, 0x90}}, {0xD030B6, {0xE9, 0xBD, 0x99, 0xD8, 0x04, 0x90}} };   /* sprintf, vsnprintf */
static const DWORD RAW_SITES[12] = {0x3B65F, 0x3FFD61, 0x460843, 0x460A01, 0x46CDAB, 0x47274E, 0x472A6B, 0x50969D, 0x51EBA1, 0x51F264, 0x5C66F8, 0xB367BB};
static int file_is_patched(void) { BYTE b[6]; return rd((void*)(C->game_base + HOOKS[0].rva), b, 6) && !memcmp(b, HOOKS[0].now, 6); }
static void unpatch_raw(void) {
    static const BYTE mulA[4] = {0x0F, 0xAF, 0x0C, 0x90}, mulB[4] = {0x0F, 0xAF, 0x0C, 0x82}, mul100[4] = {0x6B, 0xC9, 0x64, 0x90};   /* imul ecx,[table] <-> imul ecx,ecx,100 */
    static const BYTE movS[3] = {0x8B, 0x34, 0x88}, s100[3] = {0x6A, 0x64, 0x5E}, movC[3] = {0x8B, 0x0C, 0xBA}, c100[3] = {0x6A, 0x64, 0x59};   /* mov reg,[table] <-> push 100; pop reg */
    int bad = 0;
    for (int i = 0; i < 12; i++) {
        DWORD r = RAW_SITES[i];
        if (r == 0x47274E || r == 0x472A6B) bad += MHF_PATCH(C, r, s100, movS, 3) != 0;
        else if (r == 0xB367BB) bad += MHF_PATCH(C, r, c100, movC, 3) != 0;
        else bad += MHF_PATCH(C, r, mul100, (r == 0x460A01 || r == 0x46CDAB || r == 0x50969D || r == 0x51F264 || r == 0x5C66F8) ? mulB : mulA, 4) != 0;
    }
    MHF_LOG(C, "bloated raw: patched file, %d of 12 places put back to the game's own code", 12 - bad);
}
static void unpatch_text(void) {
    int bad = 0; for (int i = 0; i < 2; i++) bad += MHF_PATCH(C, HOOKS[i].rva, HOOKS[i].now, HOOK_STOCK, 6) != 0;
    MHF_LOG(C, "bloated element/status: patched file, %d of 2 text functions put back", 2 - bad);
}
__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; int did = 0, want = 0;
    MHF_LOG(C, "True Raw G5 starting, game base %08X, image size %08X", C->game_base, image_size());
    if (MHF_CFG_INT(C, "raw", 1)) { want++; if (patch_raw()) { did++; MHF_LOG(C, "true raw ON"); } }
    if (MHF_CFG_INT(C, "element_status", 1)) { want++; if (patch_fmt()) MHF_LOG(C, "static format strings patched"); g_txt_on = 1; did++; MHF_LOG(C, "true element/status ON (also watching the in-game text table)"); }
    if (!MHF_CFG_INT(C, "element_status", 1)) {              /* DLL file patched permanently but the option is off: show the normal values while the mod runs */
        static const char e0 = '0', z = 0; BYTE c1 = 1, c2 = 1; rd((void*)(C->game_base + 0x1032D93), &c1, 1); rd((void*)(C->game_base + 0x1032D9B), &c2, 1);
        if (!c1) MHF_PATCH(C, 0x1032D93, &z, &e0, 1);
        if (!c2) MHF_PATCH(C, 0x1032D9B, &z, &e0, 1);
        if (!c1 || !c2) MHF_LOG(C, "element/status OFF: file is patched, showing the normal values for now");
    }
    if (file_is_patched()) { if (!g_raw_on) unpatch_raw(); if (!g_txt_on) unpatch_text(); }
    g_bloat = !g_raw_on;
    if (!g_txt_on) g_ev = CreateEventA(NULL, TRUE, TRUE, TXT_EVENT);
    if (g_raw_on || g_txt_on || g_bloat || g_ev) { stop = 0; th = CreateThread(NULL, 0, worker, NULL, 0, NULL); }
    return (want && !did) ? -1 : 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {
    if (th) { stop = 1; WaitForSingleObject(th, 5000); CloseHandle(th); th = NULL; }
    DWORD t = 0, cur[NRAW]; if (g_rawtbl && raw_table(&t) && t == g_rawtbl && rd((void*)t, cur, sizeof cur)) { int all = 1; for (int i = 0; i < NRAW; i++) if (cur[i] != 100) all = 0; if (all) wr((void*)t, RAW_EX, sizeof RAW_EX); }
    { DWORD t2 = 0, c2[NRAW]; if (g_bloated && raw_table(&t2) && t2 == g_bloated && rd((void*)t2, c2, sizeof c2) && !memcmp(c2, RAW_EX, sizeof c2)) { DWORD nw[NRAW]; for (int i = 0; i < NRAW; i++) nw[i] = 100; wr((void*)t2, nw, sizeof nw); } g_bloated = 0; }
    DWORD tbl[256], tp = 0; if (ntp && txt_table(&tp, tbl) && tp == g_txt) for (int k = 0; k < ntp; k++) { BYTE b[64]; DWORD p = tptr[k], at = (DWORD)(uintptr_t)tpos[k]; if (at > p && at - p < 64 && rd((void*)p, b, 64) && b[at - p] == 0) { BYTE c = '0'; wr(tpos[k], &c, 1); } }
    ntp = 0; g_rawtbl = 0;
    if (g_ev) { CloseHandle(g_ev); g_ev = NULL; }          /* an older permanent loader trims the text again within seconds */
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
