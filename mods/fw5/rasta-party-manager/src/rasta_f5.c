/* Rasta Party Manager (Forward.5) - manager mod.  Build with -DPUBLIC for the public edition (no legendary templates).
 * Control files in the mod folder (written by the mod's config UI):
 *   legend_slotN.bin (N=0..2, full edition)   normal_slotN.txt = "rastaIdx weaponRow armorRow"   custom_nameN.txt (N=1..3, visual name) */
#include "mhf_core.h"
#include <string.h>
#include <stdio.h>
static const MHFCore *C; static HANDLE th; static volatile LONG stop;
static BYTE recbuf[0xB8] __attribute__((aligned(16)));
#define TAB (C->game_base + 0x540ABE8)

static int read_file(const char *name, BYTE *buf, DWORD want, DWORD *got) {
    char f[MAX_PATH]; lstrcpyA(f, C->mod_dir); lstrcatA(f, name);
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD r = 0; BOOL ok = ReadFile(h, buf, want, &r, NULL); CloseHandle(h); if (got) *got = r;
    return ok && (got || r == want);
}
/* returns a replacement party record for the generator's output slot, or 0 = let the game generate (possibly with the normal-rasta queue words set) */
static DWORD choose(DWORD rec) {
    DWORD tab = TAB; int slot = (rec - tab) / 0xB8; if (rec < tab || slot < 0 || slot > 3) return 0;
    char fn[64];
#ifndef PUBLIC
    wsprintfA(fn, "legend_slot%d.bin", slot);
    if (read_file(fn, recbuf, 0xB8, NULL)) { MHF_LOG(C, "slot %d: using %s (%s)", slot + 1, fn, (char*)(recbuf + 0x18)); return (DWORD)recbuf; }
#endif
    { BYTE tb[64]; DWORD got = 0; wsprintfA(fn, "normal_slot%d.txt", slot);
      if (read_file(fn, tb, 63, &got) && got) { tb[got] = 0;
        int v[3] = {-1, -1, -1}, n = 0; char *c = (char*)tb;
        while (*c && n < 3) { while (*c && (*c < '0' || *c > '9')) c++; if (!*c) break; int x = 0; while (*c >= '0' && *c <= '9') x = x * 10 + (*c++ - '0'); v[n++] = x; }
        if (n == 3 && v[0] >= 0 && v[0] < 6 && v[1] >= 0 && v[1] < 1468 && v[2] >= 0 && v[2] < 372) {
            WORD *q = (WORD*)(C->game_base + 0x4A724E0);
            if (!IsBadWritePtr(q, 6)) { q[0] = (WORD)(v[0] + 1); q[1] = (WORD)v[1]; q[2] = (WORD)v[2]; MHF_LOG(C, "slot %d: normal rasta %d weapon %d armor %d -> game generator", slot + 1, v[0], v[1], v[2]); return 0; }
        } else MHF_LOG(C, "slot %d: bad %s", slot + 1, fn); } }
    return 0;
}
static int __cdecl on_generate(MHFRegs *r, void *u) { DWORD rec = choose(r->ebx); if (rec) { r->eax = rec; return 1; } return 0; }

/* slot 1 (your own rasta) arrives through the transfer layer's memcpy: wrap it */
typedef void *(__cdecl *memcpy_t)(void *, const void *, size_t);
static memcpy_t next_memcpy;
static void *__cdecl mc_wrap(void *d, const void *src, size_t n) {
    void *r = next_memcpy(d, src, n);
    if ((DWORD)d == TAB && n >= 0xB8) {
        static BYTE rb[0xB8];
#ifndef PUBLIC
        if (read_file("legend_slot0.bin", rb, 0xB8, NULL)) { memcpy(d, rb, 0xB8); MHF_LOG(C, "slot 1: replaced by legend_slot0.bin (%s)", (char*)(rb + 0x18)); return r; }
#endif
        char f[MAX_PATH]; lstrcpyA(f, C->mod_dir); lstrcatA(f, "normal_slot0.txt");
        if (GetFileAttributesA(f) != INVALID_FILE_ATTRIBUTES) { memset(d, 0, 0xB8); MHF_LOG(C, "slot 1: cleared -> game generator builds the normal rasta"); }
    }
    return r;
}

/* visual-only custom names: overwrite the name text of the party object while it exists */
static DWORD WINAPI names_worker(LPVOID x) {
    char cn[3][16] = {{0}, {0}, {0}}; DWORD lastread = 0;
    while (!stop) {
        Sleep(20);
        if (GetTickCount() - lastread > 700) {
            lastread = GetTickCount();
            for (int s = 0; s < 3; s++) {
                char f[64], b[64] = {0}; DWORD r = 0; wsprintfA(f, "custom_name%d.txt", s + 1); read_file(f, (BYTE*)b, 63, &r);
                int n = 0; char t[16] = {0};
                for (int i = 0; i < (int)r && n < 11; i++) { if (b[i] == '\r' || b[i] == '\n' || b[i] == 0) break; if ((BYTE)b[i] >= 0x20 && (BYTE)b[i] < 0x7F) t[n++] = b[i]; }
                if (strcmp(t, cn[s])) { memcpy(cn[s], t, 16); MHF_LOG(C, "custom name slot %d = '%s'", s + 1, t); }
            }
        }
        for (int s = 0; s < 3; s++) {
            if (!cn[s][0]) continue;
            char *p = (char*)(C->game_base + 0x4AD4FCC + s * 0xEE0);
            if (IsBadReadPtr(p, 12) || IsBadWritePtr(p, 12)) continue;
            if (p[0] == 0 || strcmp(p, cn[s]) == 0 || strlen(p) > 11) continue;
            memcpy(p, cn[s], strlen(cn[s]) + 1); MHF_LOG(C, "renamed party object %d to '%s'", s + 1, cn[s]);
        }
    }
    return 0;
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; int ok = 0;
    if (!MHF_HOOK_REGS(C, 0x9818D5, 0x428A40, 0, on_generate, NULL)) ok++; else MHF_LOG(C, "generator hook failed");
    if (!MHF_HOOK_CALL(C, 0x92B949, 0x9D1C50, (void*)mc_wrap, (void**)&next_memcpy)) ok++; else MHF_LOG(C, "slot-1 hook failed");
    stop = 0; th = CreateThread(NULL, 0, names_worker, NULL, 0, NULL);
    return ok ? 0 : -1;
}
__declspec(dllexport) void __cdecl ModShutdown(void) { if (th) { stop = 1; WaitForSingleObject(th, 5000); CloseHandle(th); th = NULL; } }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
