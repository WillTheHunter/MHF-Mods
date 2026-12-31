/* Quick Interact (Forward.5) - port of Relial's plugin: press a key to talk to an NPC / use an object in town from a distance.
 * Plus "Legendary Artisan every day", Hunter Bento with a quest accepted (bento.h) and a warning when you have none (warn.h).
 * Files in the mod folder:  binds.txt (written by the CONFIG page)   targets.txt (the saved-target list)
 *                           capture.req / fire.req (requests from the CONFIG page)   status.txt (last result, for the page) */
#include "f5.h"
#include <stdio.h>
#include <string.h>
#include "bento.h"
#include "share.h"
#include "daily.h"
#include "warn.h"
#define NBINDS 16
#define REQ_TARGET 1000      /* fire request for a saved target: REQ_TARGET + its id */
#define CAP_LIST 100         /* capture request: add to the list only */
#define ARTISAN_NPC 88
#define PLAYER_ACTION 0x1E5890u                     /* handles the talk button for one player */
static const DWORD ACTION_SITES[] = { 0x1E0AC8, 0x1E0B7A, 0x1E0C2A, 0x1E0CDA, 0x1E1724, 0x1E8013 };
#define NSITES 6
#define SPAWNER 0x21E980u                           /* creates the town NPCs on area entry */
static const DWORD SPAWN_SITES[] = { 0x262549, 0x2641F5 };

enum { T_NONE, T_NPC, T_OBJ, T_CAPTURED };
typedef struct { int vk, mods, automatic, type, id; } Bind;       /* mods: 1 shift, 2 alt */
static const MHFCore *C; static DWORD base; static HANDLE th; static volatile LONG stop;
static CRITICAL_SECTION cs;
static volatile LONG bento = 1, bentowarn = 1, corner = 1, daily = 1;
/* "is Hunter Bento allowed?" (mhfo+0x6C620): the conditional jump taken when a quest is accepted */
#define BENTO_JNE 0x6C640u
static const BYTE BENTO_ORIG[2] = { 0x75, 0x0F }, BENTO_OPEN[2] = { 0x90, 0x90 };
static int bento_on;
static Bind binds[NBINDS]; static volatile LONG artisan = 1;
static volatile LONG req_fire = -1, req_capture = -1; static volatile DWORD fire_until;
static int fire_slot = -1;
static BYTE fake[0x18];
static DWORD (__cdecl *next_action[NSITES])(DWORD);
static int day_orig = -1;

static void path(char *f, const char *name) { lstrcpyA(f, C->mod_dir); lstrcatA(f, name); }
static void status(const char *fmt, ...) {
    char msg[200], f[MAX_PATH]; va_list a; va_start(a, fmt); vsnprintf(msg, sizeof msg, fmt, a); va_end(a);
    path(f, "status.txt"); FILE *fp = fopen(f, "w"); if (fp) { fputs(msg, fp); fclose(fp); }
    MHF_LOG(C, "%s", msg);
}
static void default_binds(void) {
    memset(binds, 0, sizeof binds); artisan = 1; bento = 1; bentowarn = 1; corner = 1; daily = 1;
    for (int i = 0; i < NBINDS; i++) binds[i].automatic = 1;
    binds[0] = (Bind){ VK_F9, 0, 1, T_NPC, ARTISAN_NPC };
    binds[1] = (Bind){ VK_F10, 0, 1, T_OBJ, 0x35 };
    binds[2] = (Bind){ VK_F11, 0, 1, T_OBJ, 0x26 };
}
static void load_binds(void) {
    char f[MAX_PATH], line[128]; path(f, "binds.txt"); FILE *fp = fopen(f, "r");
    EnterCriticalSection(&cs);
    if (!fp) default_binds();
    else {
        memset(binds, 0, sizeof binds); artisan = 1; bento = 1; bentowarn = 1; corner = 1; daily = 1;
        while (fgets(line, sizeof line, fp)) {
            int n, v, m, au, t, id;
            if (sscanf(line, "artisan %d", &v) == 1) artisan = v != 0;
            else if (sscanf(line, "bento %d", &v) == 1) bento = v != 0;
            else if (sscanf(line, "daily %d", &v) == 1) daily = v != 0;
            else if (sscanf(line, "bentowarn %d", &v) == 1) bentowarn = v != 0;
            else if (sscanf(line, "corner %d", &v) == 1) corner = v & 3;
            else if (sscanf(line, "bind %d %d %d %d %d %d", &n, &v, &m, &au, &t, &id) == 6 && n >= 0 && n < NBINDS && t >= 0 && t <= T_CAPTURED)
                binds[n] = (Bind){ v, m, au, t, id };
        }
    }
    LeaveCriticalSection(&cs);
    if (fp) fclose(fp);
}
static void save_binds(void) {
    char f[MAX_PATH], line[96]; path(f, "binds.txt"); FILE *fp = fopen(f, "w"); if (!fp) return;
    wsprintfA(line, "artisan %d\nbento %d\nbentowarn %d\ncorner %d\ndaily %d\n", (int)artisan, (int)bento, (int)bentowarn, (int)corner, (int)daily); fputs(line, fp);
    for (int i = 0; i < NBINDS; i++) {
        Bind b = binds[i]; if (!b.vk && !b.type) continue;
        wsprintfA(line, "bind %d %d %d %d %d %d\n", i, b.vk, b.mods, b.automatic, b.type, b.id); fputs(line, fp);
    }
    fclose(fp);
}
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* targets.txt, one per line:  "<id> npc <type>"   or   "<id> obj <area> <48 hex digits>" */
static int read_target(int want, int *type, int *id, int *area, BYTE *entry) {
    char f[MAX_PATH], line[160]; path(f, "targets.txt"); FILE *fp = fopen(f, "r"); if (!fp) return 0;
    int found = 0;
    while (!found && fgets(line, sizeof line, fp)) {
        int tid, v, ar; char hex[64] = {0};
        if (sscanf(line, "%d npc %d", &tid, &v) == 2) { if (tid == want) { *type = T_NPC; *id = v; found = 1; } }
        else if (sscanf(line, "%d obj %d %48s", &tid, &ar, hex) == 3 && tid == want && strlen(hex) == 48) {
            found = 1;
            for (int i = 0; i < 0x18; i++) { int h = hexv(hex[2 * i]), l = hexv(hex[2 * i + 1]); if (h < 0 || l < 0) found = 0; else entry[i] = (BYTE)(h * 16 + l); }
            if (found) { *type = T_OBJ; *id = *(WORD*)(entry + 2); *area = ar; }
        }
    }
    fclose(fp); return found;
}
/* appends "npc 88" / "obj ..." to the list unless it is already there; returns its id (0 = could not write) */
static int add_target(const char *desc) {
    char f[MAX_PATH], line[160], all[8192]; path(f, "targets.txt"); int top = 0, len = 0;
    FILE *fp = fopen(f, "r");
    if (fp) {
        while (fgets(line, sizeof line, fp)) {
            int tid; if (sscanf(line, "%d", &tid) != 1) continue;
            if (tid > top) top = tid;
            int n = (int)strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
            char *d = strchr(line, ' ');
            if (d && !strcmp(d + 1, desc)) { fclose(fp); return tid; }
            if (len + n + 2 >= (int)sizeof all) { fclose(fp); return 0; }
            memcpy(all + len, line, n); len += n; all[len++] = '\n';
        }
        fclose(fp);
    }
    if (len + (int)strlen(desc) + 16 >= (int)sizeof all) return 0;
    wsprintfA(all + len, "%d %s\n", top + 1, desc);
    fp = fopen(f, "w"); if (!fp) return 0; fputs(all, fp); fclose(fp);
    return top + 1;
}
static int in_town(void) {
    WORD a = f5_area(base); if (!a) return 0;
    for (int i = 0; i < 40; i++) if (rd16(base + F5_TOWN_AREAS + 2 * i) == a) return 1;
    return 0;
}
static DWORD find_npc(int id) {
    DWORD list = rd32(base + F5_NPCS); if (!list) return 0;
    for (int i = 0; i < F5_NPC_COUNT; i++) { DWORD p = list + i * F5_NPC_SIZE; if (rd8(p) && rd8(p + 0x500) == id) return p; }
    return 0;
}
/* boxes, extra box, departure, town entrance, partner box: usable from any town area (same list as the original + equipment box) */
static int anywhere(int kind) { return kind == 0x11 || kind == 0x26 || kind == 0x29 || kind == 0x35 || kind == 0x18; }

static void do_capture(int n, DWORD pl) {                       /* n = bind that gets the target, or CAP_LIST */
    DWORD t = *(DWORD*)(pl + PL_TARGET); char out[128];
    if (!t) { status("Nothing is targeted - stand next to the NPC or object so its prompt shows"); return; }
    if (t == pl) {
        int sel = *(int*)(pl + PL_OBJ_SEL);
        DWORD obj = (sel > 0 && sel <= 8) ? *(DWORD*)(pl + PL_OBJ_MORE + (sel - 1) * 4) : *(DWORD*)(pl + PL_OBJ);
        BYTE e[0x18];
        if (!obj || !rd((void*)obj, e, 0x18)) { status("Could not read the targeted object"); return; }
        int k = wsprintfA(out, "obj %d ", f5_area(base)); for (int i = 0; i < 0x18; i++) k += wsprintfA(out + k, "%02x", e[i]);
    } else {
        DWORD list = rd32(base + F5_NPCS);
        if (!list || t < list || t >= list + F5_NPC_COUNT * F5_NPC_SIZE) { status("That target is not an NPC or object"); return; }
        wsprintfA(out, "npc %d", rd8(t + 0x500));
    }
    int tid = add_target(out);
    if (!tid) { status("Could not save the target (list full or folder not writable)"); return; }
    if (n >= 0 && n < NBINDS) {
        EnterCriticalSection(&cs);
        binds[n].type = T_CAPTURED; binds[n].id = tid; save_binds();
        LeaveCriticalSection(&cs);
        status("Saved target %d and put it on bind %d", tid, n + 1);
    } else status("Saved target %d is in the list", tid);
}
static Bind get_bind(int code) {
    Bind b = { 0, 0, 1, T_CAPTURED, code - REQ_TARGET };
    if (code < REQ_TARGET) { EnterCriticalSection(&cs); b = binds[code]; LeaveCriticalSection(&cs); }
    return b;
}

/* returns 1 if the talk button must be pressed for this call; 'done' ends the request */
static void set_bento(int on) {
    BYTE now[2]; if (on == bento_on || !rd((void*)(base + BENTO_JNE), now, 2)) return;
    if (memcmp(now, on ? BENTO_ORIG : BENTO_OPEN, 2)) return;      /* not the bytes we know: leave it alone */
    if (!C->write_mem((void*)(base + BENTO_JNE), on ? BENTO_OPEN : BENTO_ORIG, 2)) bento_on = on;
}
static int apply_bind(int n, DWORD pl, int *done) {
    Bind b = get_bind(n);
    int type = b.type, id = b.id, area = -1; BYTE e[0x18] = {0}; *done = 1;
    if (type == T_CAPTURED && !read_target(b.id, &type, &id, &area, e)) { status("That saved target no longer exists"); return 0; }
    if (type == T_NONE) return 0;
    if (rd32(base + F5_INTERACT_STATE) != 0) return 0;                  /* a menu / dialogue is already open */
    if (type == T_NPC) {
        DWORD npc = find_npc(id);
        if (!npc) {
            if (id == ARTISAN_NPC) status("Legendary Artisan is not in this area (go to the smithy; re-enter it if you just switched the mod on)");
            else status("NPC type %d is not in this area", id);
            return 0;
        }
        *(DWORD*)(pl + PL_OBJ) = 0; *(DWORD*)(pl + PL_TARGET) = npc;
    } else {
        if (area < 0) *(WORD*)(e + 2) = (WORD)id;                      /* preset object */
        int kind = *(WORD*)(e + 2), qa = f5_quest_accepted(base);
        if (!anywhere(kind) && area != f5_area(base)) { status("That object only works in the area where you saved it"); return 0; }
        if (kind == 0x11 && !qa) { status("Departure needs an accepted quest"); return 0; }
        if (kind == 0x39 && qa) { status("The clan entrance is blocked while a quest is accepted (softlock)"); return 0; }
        memcpy(fake, e, 0x18);
        *(DWORD*)(pl + PL_OBJ) = (DWORD)fake; *(DWORD*)(pl + PL_TARGET) = pl;
    }
    *(DWORD*)(pl + PL_OBJ_SEL) = 0; memset((void*)(pl + PL_OBJ_MORE), 0, 8 * 4);
    *done = !b.automatic;                                               /* without auto interact: hold the target while the key is held */
    if (b.automatic) { if (n < REQ_TARGET) status("Bind %d: used", n + 1); else status("Saved target %d: used", n - REQ_TARGET); }
    return b.automatic;
}

static DWORD action(int site, DWORD pl) {
    int press = 0; DWORD info = rd32(base + F5_PLAYER_INFO);
    if (info && pl == base + F5_PLAYERS + rd8(info + 0xAF8) * F5_PLAYER_SIZE && in_town()) {
        LONG c = InterlockedExchange(&req_capture, -1); if (c >= 0) do_capture(c, pl);
        LONG f = InterlockedExchange(&req_fire, -1); if (f >= 0) { fire_slot = f; fire_until = GetTickCount() + 400; }
        if (fire_slot >= 0) {
            if ((LONG)(GetTickCount() - fire_until) > 0) fire_slot = -1;
            else { int done; press = apply_bind(fire_slot, pl, &done); if (done && !press) fire_slot = -1; }
        }
        DWORD obj = *(DWORD*)(pl + PL_OBJ);                             /* clan entrance with a quest accepted softlocks the game */
        if (obj && rd16(obj + 2) == 0x39 && f5_quest_accepted(base)) { *(DWORD*)(pl + PL_OBJ) = 0; *(DWORD*)(pl + PL_TARGET) = 0; }
    }
    if (bento && info && pl == base + F5_PLAYERS + rd8(info + 0xAF8) * F5_PLAYER_SIZE && in_town()) share_tick(C, base);
    if (daily && info && pl == base + F5_PLAYERS + rd8(info + 0xAF8) * F5_PLAYER_SIZE && in_town()) daily_tick(C, base);
    volatile DWORD *btn = (volatile DWORD*)(base + F5_BUTTONS); int added = 0;
    if (press && !(*btn & F5_BTN_TALK)) { *btn |= F5_BTN_TALK; added = 1; }
    DWORD r = next_action[site](pl);
    if (added) *btn &= ~F5_BTN_TALK;
    if (press && rd32(base + F5_INTERACT_STATE) != 0) fire_slot = -1;   /* it opened */
    else if (press && fire_slot >= 0) { Bind b = get_bind(fire_slot); if (b.type == T_OBJ || b.type == T_CAPTURED) fire_slot = -1; }  /* objects: one press */
    return r;
}
#define SITE(n) static DWORD __cdecl action##n(DWORD p) { return action(n, p); }
SITE(0) SITE(1) SITE(2) SITE(3) SITE(4) SITE(5)

/* Legendary Artisan: the game only creates him (and enables his dialogue) while the day flag is 1 */
static void force_day(void) {
    DWORD s = rd32(base + F5_LOBBY_STATE); if (!s) return;
    BYTE v; if (!rd((void*)(s + 0x9EB8), &v, 1)) return;
    if (artisan) { if (v != 1) { day_orig = v; BYTE one = 1; SIZE_T g; WriteProcessMemory(GetCurrentProcess(), (void*)(s + 0x9EB8), &one, 1, &g); } }
    else if (day_orig >= 0) { BYTE o = (BYTE)day_orig; SIZE_T g; if (v == 1) WriteProcessMemory(GetCurrentProcess(), (void*)(s + 0x9EB8), &o, 1, &g); day_orig = -1; }
}
static int __cdecl on_spawn(MHFRegs *r, void *u) { force_day(); return 0; }

static int __cdecl on_bento_use(MHFRegs *r, void *u) {       /* quest start: the game is about to read the quest's bento */
    DWORD v = late_bento;
    if (bento && v) put_quest_bento(base, v);
    MHF_LOG(C, "bento: quest start, quest's %08X (cooked late %08X)", (unsigned)rd32(base + RVA_QUEST_BENTO), (unsigned)v);
    return 0;
}

static int game_focused(void) { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }
static int down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
/* request files from the page, consumed here:  fire.req "b <bind>" or "t <target id>",  capture.req "c <bind, or -1 = list only>" */
static int take_request(const char *name) {
    char f[MAX_PATH], b[16] = {0}; path(f, name); FILE *fp = fopen(f, "r"); if (!fp) return -1;
    size_t got = fread(b, 1, 15, fp); fclose(fp); if (!got) return -1; DeleteFileA(f);
    int v;
    if (sscanf(b, "b %d", &v) == 1) return v >= 0 && v < NBINDS ? v : -1;
    if (sscanf(b, "t %d", &v) == 1) return v > 0 ? REQ_TARGET + v : -1;
    if (sscanf(b, "c %d", &v) == 1) return v >= 0 && v < NBINDS ? v : CAP_LIST;
    return -1;
}
static DWORD WINAPI worker(LPVOID x) {
    int was[NBINDS] = {0}; DWORD last = 0;
    while (!stop) {
        Sleep(15);
        if (GetTickCount() - last > 250) {
            last = GetTickCount(); load_binds(); force_day(); set_bento(bento);
            int n = take_request("fire.req"); if (n >= 0) InterlockedExchange(&req_fire, n);
            n = take_request("capture.req"); if (n >= 0) InterlockedExchange(&req_capture, n);
        }
        int warn = bento_tick(C, base, in_town(), bento);
        { static DWORD drawn; MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
          if (GetTickCount() - drawn > 100) { drawn = GetTickCount(); warn_update(warn && bentowarn, corner); } }
        int focus = game_focused();
        for (int i = 0; i < NBINDS; i++) {
            Bind b = binds[i]; int ctrl = down(VK_CONTROL);
            int held = focus && b.vk && down(b.vk) && down(VK_SHIFT) == ((b.mods & 1) != 0) && down(VK_MENU) == ((b.mods & 2) != 0);
            if (held && !was[i]) InterlockedExchange(ctrl ? &req_capture : &req_fire, i);
            else if (held && !ctrl && !b.automatic) InterlockedExchange(&req_fire, i);
            was[i] = held;
        }
    }
    warn_close();
    return 0;
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; base = C->game_base; InitializeCriticalSection(&cs); load_binds();
    void *h[NSITES] = { action0, action1, action2, action3, action4, action5 };
    for (int i = 0; i < NSITES; i++)
        if (MHF_HOOK_CALL(C, ACTION_SITES[i], PLAYER_ACTION, h[i], (void**)&next_action[i])) { MHF_LOG(C, "hook %d failed (different game build?)", i); return -1; }
    for (int i = 0; i < 2; i++) if (MHF_HOOK_REGS(C, SPAWN_SITES[i], SPAWNER, 0, on_spawn, NULL)) MHF_LOG(C, "NPC spawn hook %d failed", i);
    if (MHF_HOOK_REGS(C, RVA_BENTO_USE, RVA_BENTO_FN, 0, on_bento_use, NULL)) MHF_LOG(C, "bento hook failed: a late bento may not apply");
    if (MHF_HOOK_REGS(C, RVA_CALL_SET_BLOCK, RVA_STAGE_SET, 0x18, on_set_block, NULL) ||
        MHF_HOOK_REGS(C, RVA_CALL_RESERVE, RVA_STAGE_RESERVE, 0x10, on_reserve, NULL)) MHF_LOG(C, "quest hooks failed: a late bento stays with you");
    stop = 0; th = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    status("Quick Interact is running");
    return 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {
    if (th) { stop = 1; WaitForSingleObject(th, 5000); CloseHandle(th); th = NULL; }
    artisan = 0; force_day(); set_bento(0);                              /* put the day flag and the bento check back */
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) { warn_inst = h; DisableThreadLibraryCalls(h); } return TRUE; }
