/* Set Decorations (Forward.5): registering an equipment set also remembers the decorations in its pieces, loading the set
 * puts them back (current ones return to the item box).  The memory of the sets is one file per server, in set_decorations_data next to the mod folder, on this PC. */
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include "mhf_core.h"
#include "set_logic.h"

#define SAVE_PTR      0xC661E4u   /* pointer to the character save block (the game moves the block around) */
#define MENU_PTR      0xDAEA54u   /* pointer to the set menu state; chosen slot = byte at +0x55 */
#define MENU_LIST     0xDB97B0u   /* the menu's copy of the ten sets, 32 bytes each */
#define F_COMMIT      0xBA110u    /* writes the menu's list into the save block */
#define F_LOAD        0xC3040u    /* wear a set (edi = its six box positions) */
#define F_LOAD_ALT    0xC3080u    /* the same for the second loadout */
#define SITE_REGISTER 0xC0FF2u
#define SITE_PREVIEW  0xC2A0Bu    /* set menu: skill calculation of the highlighted set (inside 0xC27D0) */
#define F_SKILLS      0x3DD820u
#define F_CUFF_PAIR   0x17D410u   /* which pair of cuffs is in use (0..2, -1 none); edi = save block */
#define F_BOX_PAGES   0x48E850u   /* unlocked item box pages; eax = save block */
#define GAME_PTR      0x54ED744u  /* byte +0xAF8: which hunter is the player */
#define HUNTERS       0x4AD35E0u  /* 0xEE0 bytes each; cuffs in use at +0xCF2, +0xCF4 */
#define PREVIEW_HUNTER 0xDB7910u  /* temporary hunter the menu builds for the highlighted set; display only */
static const DWORD LOAD_SITES[2] = { 0xBE9B6, 0xBFCD4 }, ALT_SITES[2] = { 0xBE9AF, 0xBFCCD };

static const MHFCore *C; static DWORD base;

static void path(char *f, const char *name) { lstrcpynA(f, C->mod_dir, MAX_PATH - 32); lstrcatA(f, name); }
static void note(const char *fmt, ...) {            /* log.txt in the mod folder (and the core log) */
    char msg[1200], f[MAX_PATH]; va_list a; va_start(a, fmt); vsnprintf(msg, sizeof msg, fmt, a); va_end(a);
    MHF_LOG(C, "%s", msg);
    path(f, "log.txt"); WIN32_FILE_ATTRIBUTE_DATA d;
    FILE *fp = fopen(f, GetFileAttributesExA(f, GetFileExInfoStandard, &d) && d.nFileSizeLow > 200000 ? "w" : "a");
    if (!fp) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(fp, "%04d-%02d-%02d %02d:%02d:%02d  %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, msg); fclose(fp);
}
static int readable(const void *p, size_t n) { return !IsBadReadPtr(p, n); }
static uint8_t *save_block(void) {
    uint8_t *sv = *(uint8_t **)(uintptr_t)(base + SAVE_PTR);
    return sv && readable(sv, SV_NEEDED) && !IsBadWritePtr(sv, SV_NEEDED) ? sv : NULL;
}
static int cuff_pair(uint8_t *sv) {          /* ask the game */
    int r; DWORD fn = base + F_CUFF_PAIR;
    __asm__ volatile("call *%1" : "=a"(r) : "r"(fn), "D"(sv) : "ecx", "edx", "cc", "memory");
    return r >= 0 && r < 3 ? r : -1;
}
static void prepare(uint8_t *sv) {            /* settings and box size, before any swap */
    DWORD pages, fn = base + F_BOX_PAGES;
    __asm__ volatile("call *%1" : "=a"(pages) : "r"(fn), "a"(sv) : "ecx", "edx", "cc", "memory");
    pages &= 0xFFFF;
    g_items_max = pages >= 1 && pages <= ITEMS_MAX / 100 ? (int)pages * 100 : 100;
    g_use_cuffs = C->cfg_int(C, "cuffs", 1);
}

/* Which server the game is connected to, so two saves on two servers never share remembered sets.
 * The address of the game's own TCP connection (web ports left out; a remote server wins over this PC). 0 = none. */
static int server_address(char *out) {
    static BYTE buf[256 * 1024]; DWORD n = sizeof buf, pid = GetCurrentProcessId(), best = 0;
    MIB_TCPTABLE_OWNER_PID *t = (MIB_TCPTABLE_OWNER_PID *)buf;
    if (GetExtendedTcpTable(t, &n, FALSE, 2 /* AF_INET */, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) != NO_ERROR) return 0;
    for (DWORD i = 0; i < t->dwNumEntries; i++) {
        const MIB_TCPROW_OWNER_PID *r = &t->table[i];
        unsigned port = (r->dwRemotePort & 0xFF) << 8 | ((r->dwRemotePort >> 8) & 0xFF);
        if (r->dwOwningPid != pid || r->dwState != MIB_TCP_STATE_ESTAB || !r->dwRemoteAddr || port == 80 || port == 443 || port == 8080) continue;
        DWORD ip = r->dwRemoteAddr, local = (ip & 0xFF) == 127, blocal = (best & 0xFF) == 127;
        if (!best || (blocal && !local) || (blocal == local && ip < best)) best = ip;
    }
    if (!best) return 0;
    wsprintfA(out, "%u.%u.%u.%u", best & 0xFF, (best >> 8) & 0xFF, (best >> 16) & 0xFF, best >> 24);
    return 1;
}
/* <mods of this game>\set_decorations_data\sets_<server>.txt : outside the mod folder, which the manager replaces on update */
static int sets_path(char *f, const char *ext) {
    char ip[24], dir[MAX_PATH];
    if (!server_address(ip)) return 0;
    lstrcpynA(dir, C->mod_dir, MAX_PATH - 80);
    int n = lstrlenA(dir);
    if (n && dir[n - 1] == '\\') dir[--n] = 0;
    while (n && dir[n - 1] != '\\') n--;
    lstrcpyA(dir + n, "set_decorations_data");
    CreateDirectoryA(dir, NULL);
    wsprintfA(f, "%s\\sets_%s.%s", dir, ip, ext);
    return 1;
}
static int load_file(void) {
    char f[MAX_PATH]; memset(g_sets, 0, sizeof g_sets);
    if (!sets_path(f, "txt")) return 0;
    FILE *fp = fopen(f, "r");
    if (fp) { sets_read(fp); fclose(fp); }
    return 1;
}
static void save_file(void) {
    char f[MAX_PATH], t[MAX_PATH];
    if (!sets_path(f, "txt") || !sets_path(t, "tmp")) return;
    FILE *fp = fopen(t, "w");
    if (!fp) { note("could not write %s", f); return; }
    sets_write(fp); fclose(fp); MoveFileExA(t, f, MOVEFILE_REPLACE_EXISTING);
    note("remembered sets written to %s", f);
}

static int __cdecl on_register(MHFRegs *r, void *u) {
    const uint8_t *menu = *(uint8_t **)(uintptr_t)(base + MENU_PTR); uint8_t *sv = save_block();
    if (!sv || !menu || !readable(menu, 0x60)) { note("set registered, but the game data was not readable"); return 0; }
    int slot = menu[0x55];
    if (slot >= NSETS) return 0;
    if (!load_file()) { note("set registered, but no server connection was found: decorations not remembered"); return 0; }
    int n = set_capture(sv, slot, (const uint8_t *)(uintptr_t)(base + MENU_LIST + 32 * slot));
    save_file();
    note("set %d registered: decorations of %d pieces remembered", slot + 1, n);
    return 0;                                        /* the game's own saving runs as usual */
}

static int __cdecl on_load(MHFRegs *r, void *u) {
    const uint8_t *rec = (const uint8_t *)(uintptr_t)r->edi; uint8_t *sv = save_block();
    DWORD off = r->edi - (base + MENU_LIST);
    if (!sv || off % 32 || off / 32 >= NSETS || !readable(rec, 12)) return 0;
    int slot = off / 32;
    if (!load_file()) { note("set %d loaded: no server connection was found, decorations left as they were", slot + 1); return 0; }
    prepare(sv);
    int write = C->cfg_int(C, "apply", 1);
    Result res; int rc = set_apply(sv, slot, rec, write, &res);
    if (rc == 1) note("set %d loaded: no decorations remembered for it yet (register it again to remember them)", slot + 1);
    else if (rc < 0) note("set %d loaded: no room in the item box, decorations left as they were", slot + 1);
    else {
        note("set %d loaded: %d of %d pieces need other decorations%s%s", slot + 1, res.changed, res.pieces,
             write ? "" : " (test mode, nothing changed)", res.detail);
        const uint8_t *game = *(uint8_t **)(uintptr_t)(base + GAME_PTR);
        if (write && res.cuffs_changed && game && readable(game, 0xAF9) && game[0xAF8] < 4) {   /* the hunter's copy of the cuffs */
            int pair = cuff_pair(sv);
            uint8_t *h = (uint8_t *)(uintptr_t)(base + HUNTERS + 0xEE0u * game[0xAF8]);
            if (pair >= 0) { p16(h + 0xCF2, res.cuff[2 * pair]); p16(h + 0xCF4, res.cuff[2 * pair + 1]); }
        }
        for (int i = 0; i < res.nmissing; i++) note("set %d: decoration or cuff (item %u) is not in your item box, that place stays empty", slot + 1, res.missing[i]);
        if (res.skipped) note("set %d: %d pieces differ from the registered ones and were left alone", slot + 1, res.skipped);
    }
    return 0;                                        /* then the game puts the set on */
}

/* The menu has just copied the pieces of a set into its temporary hunter and is about to add up the skills: give those
 * copies the decorations that loading the set would fit.  The equipment box and item box are not touched. */
static int __cdecl on_preview(MHFRegs *r, void *u) {
    static const unsigned REC[NPIECES] = { 0x410, 0x3B0, 0x3D0, 0x3E0, 0x3F0, 0x400 };  /* weapon, legs, head, body, arms, waist */
    uint8_t *hunter = (uint8_t *)(uintptr_t)(base + PREVIEW_HUNTER), *sv = save_block();
    if (!sv || r->ecx != base + PREVIEW_HUNTER || !C->cfg_int(C, "apply", 1)) return 0;
    DWORD off = *(const DWORD *)(uintptr_t)(r->esp + 0x24) - (base + MENU_LIST);       /* the set record being shown */
    if (off % 32 || off / 32 >= NSETS) return 0;                                      /* not one of the saved sets */
    const uint8_t *idx = (const uint8_t *)(uintptr_t)(r->esp + 0x14);                 /* its six box positions */
    if (!load_file()) return 0;
    prepare(sv);
    Result res; if (set_apply(sv, off / 32, idx, 0, &res)) return 0;
    if (res.has_cuffs) {
        int pair = cuff_pair(sv);
        if (pair >= 0) { p16(hunter + 0xCF2, res.cuff[2 * pair]); p16(hunter + 0xCF4, res.cuff[2 * pair + 1]); }
    }
    for (int k = 0; k < NPIECES; k++) {
        uint8_t *p = hunter + REC[k];
        if (res.swap[k] && g16(p + 2) == g_sets[off / 32].p[k].id)
            for (int d = 0; d < 3; d++) p16(p + 6 + 2 * d, res.deco[k][d]);
    }
    return 0;
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; base = C->game_base;
    int bad = MHF_HOOK_REGS(C, SITE_REGISTER, F_COMMIT, 0, on_register, NULL);
    for (int i = 0; i < 2; i++) bad |= MHF_HOOK_REGS(C, LOAD_SITES[i], F_LOAD, 0, on_load, NULL);
    for (int i = 0; i < 2; i++) bad |= MHF_HOOK_REGS(C, ALT_SITES[i], F_LOAD_ALT, 0, on_load, NULL);
    bad |= MHF_HOOK_REGS(C, SITE_PREVIEW, F_SKILLS, 0, on_preview, NULL);
    if (bad) { MHF_LOG(C, "Set Decorations: a hook did not fit (different game build?)"); return 1; }
    note("Set Decorations is running");
    return 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) { }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
