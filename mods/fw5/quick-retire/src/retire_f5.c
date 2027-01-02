/* Quick Retire (Forward.5) - based on Relial's mhfz-quick-retire.
 * Hold a bind to retire (through the game's own retire function, which also tells the party when online),
 * press a bind to skip the wait after completing a quest, and skip the end screen timers. */
#include <windows.h>
#include <string.h>
#include "mhf_core.h"
#include "qr_logic.h"

#define F5_PLAYER_INFO  0x54ED744u
#define F5_QUEST_INFO   0x54ED748u
#define SITE_UPDATE     0x2DA28Eu      /* call quest_update   (running quest, every frame) */
#define FN_UPDATE       0x3F07B0u
#define SITE_ENDING     0x2D8DD7u      /* call quest_ending   (result screens, every frame) */
#define FN_ENDING       0x2DA700u
#define FN_RETIRE       0x3EEF30u      /* the game's own "retire from quest" */
#define SITE_REWARD_A   0x42EEC3u      /* call reward_menu    (every frame of the reward screen) */
#define SITE_REWARD_B   0x42EF4Du      /* call reward_menu    (second reward screen) */
#define FN_REWARD       0x430F80u

static const MHFCore *C;
static HINSTANCE inst;
static DWORD base;
static QrState S;
static QrOptions O;
static int retire_vk, retire_pad, skip_vk, skip_pad, hint_on, corner;
static char hint_text[96];
static volatile DWORD hint_until;
static volatile LONG stop;
static HANDLE th;
static QrReward RW;
static int reward_action;
typedef int (__cdecl *RewardFn)(void);
static RewardFn reward_next_a, reward_next_b;

typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } PadState;
static DWORD (WINAPI *pad_get)(DWORD, PadState *);
#define PAD_LT 0x10000
#define PAD_RT 0x20000

static const struct { const char *name; int mask; } PADS[] = {
    {"None", 0}, {"Back / Select", 0x20}, {"Start", 0x10}, {"LB", 0x100}, {"RB", 0x200}, {"LT", PAD_LT}, {"RT", PAD_RT},
    {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}, {"Left stick click", 0x40}, {"Right stick click", 0x80},
    {"Back + B", 0x2020}, {"Back + Y", 0x8020}, {"LB + RB", 0x300}, {"LS + RS", 0xC0} };

static int key_of(const char *s) {
    if (s[0] == 'F' && s[1]) { int n = 0; for (const char *p = s + 1; *p >= '0' && *p <= '9'; p++) n = n * 10 + *p - '0'; return n >= 1 && n <= 12 ? VK_F1 + n - 1 : 0; }
    if (!strcmp(s, "Insert")) return VK_INSERT;
    if (!strcmp(s, "Delete")) return VK_DELETE;
    if (!strcmp(s, "Home")) return VK_HOME;
    if (!strcmp(s, "End")) return VK_END;
    if (!strcmp(s, "Page Up")) return VK_PRIOR;
    if (!strcmp(s, "Page Down")) return VK_NEXT;
    return 0;
}
static int pad_of(const char *s) { for (unsigned i = 0; i < sizeof PADS / sizeof *PADS; i++) if (!strcmp(PADS[i].name, s)) return PADS[i].mask; return 0; }

static int down(int vk, int pad) {
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid != GetCurrentProcessId()) return 0;
    if (vk && (GetAsyncKeyState(vk) & 0x8000)) return 1;
    if (pad && pad_get) for (DWORD i = 0; i < 4; i++) {
        PadState p;
        if (pad_get(i, &p)) continue;
        int held = p.buttons | (p.lt > 64 ? PAD_LT : 0) | (p.rt > 64 ? PAD_RT : 0);
        if ((held & pad) == pad) return 1;
    }
    return 0;
}

static int __cdecl on_update(MHFRegs *r, void *u) {
    unsigned char *q = *(unsigned char **)(base + F5_QUEST_INFO);
    int out = qr_quest_frame(&S, &O, q, down(retire_vk, retire_pad), down(skip_vk, skip_pad), GetTickCount());
    if (out & 1) { MHF_LOG(C, "quick retire: retiring"); ((void (__cdecl *)(void))(base + FN_RETIRE))(); }
    if ((out & 2) && hint_on) hint_until = GetTickCount() + 250;
    return 0;
}
static int __cdecl on_ending(MHFRegs *r, void *u) {
    qr_end_frame(&S, &O, *(unsigned char **)(base + F5_PLAYER_INFO));
    return 0;
}

static int reward(RewardFn next, int site) {
    QrRewardMem m = { (unsigned char *)(base + 0x4A724F8u), (unsigned short *)(base + 0x4A72500u),
                      (unsigned int *)(base + 0x57854A4u), (unsigned int *)(base + 0x57854B8u),
                      (unsigned char *)(base + 0x57D9E54u), (unsigned char *)(base + 0x57ACE30u),
                      *(unsigned char **)(base + F5_PLAYER_INFO) };
    qr_reward_before(&RW, reward_action, &m, site, GetTickCount());
    if (RW.injected) MHF_LOG(C, reward_action == R_SEND ? "quick retire: sending all rewards to the item box"
                                                        : "quick retire: selling all rewards");
    int left = next();
    qr_reward_after(&RW, &m);
    return left;
}
static int __cdecl on_reward_a(void) { return reward(reward_next_a, 1); }
static int __cdecl on_reward_b(void) { return reward(reward_next_b, 2); }

#include "hint.h"

static DWORD WINAPI worker(LPVOID x) {
    MSG m;
    while (!stop) {
        hint_update((int)(hint_until - GetTickCount()) > 0, hint_text, corner);
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        Sleep(50);
    }
    hint_close();
    return 0;
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    static const BYTE retire_head[] = { 0x8B, 0x15 };       /* mov edx, [player info] */
    char rk[32], rp[32], sk[32], sp[32], cn[32], ra[32];
    C = core; base = C->game_base; hint_inst = inst;
    if (memcmp((void *)(base + FN_RETIRE), retire_head, 2) || memcmp((void *)(base + FN_RETIRE + 0x1C), "\xB1\x07", 2)) {
        MHF_LOG(C, "quick retire: different game build, not loaded"); return -1;
    }
    MHF_CFG_STR(C, "retire_key", rk, sizeof rk, "None");  MHF_CFG_STR(C, "retire_pad", rp, sizeof rp, "None");
    MHF_CFG_STR(C, "skip_key", sk, sizeof sk, "Delete");      MHF_CFG_STR(C, "skip_pad", sp, sizeof sp, "None");
    MHF_CFG_STR(C, "corner", cn, sizeof cn, "Top right");
    MHF_CFG_STR(C, "reward_action", ra, sizeof ra, "Collect them myself");
    reward_action = !strncmp(ra, "Send", 4) ? R_SEND : !strncmp(ra, "Sell", 4) ? R_SELL : 0;
    retire_vk = key_of(rk); retire_pad = pad_of(rp); skip_vk = key_of(sk); skip_pad = pad_of(sp);
    O.auto_skip = MHF_CFG_INT(C, "auto_skip", 0);
    O.fast_abandon = MHF_CFG_INT(C, "fast_abandon", 1);
    hint_on = MHF_CFG_INT(C, "hint", 1) && (skip_vk || skip_pad);
    corner = !strcmp(cn, "Top left") ? 0 : !strcmp(cn, "Bottom left") ? 2 : !strcmp(cn, "Bottom right") ? 3 : 1;
    lstrcpyA(hint_text, "Skip the wait:");
    if (skip_vk) { lstrcatA(hint_text, " "); lstrcatA(hint_text, sk); }
    if (skip_vk && skip_pad) lstrcatA(hint_text, "  or");
    if (skip_pad) { lstrcatA(hint_text, " "); lstrcatA(hint_text, sp); }

    const char *dlls[] = { "xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3 && !pad_get; i++) { HMODULE h = LoadLibraryA(dlls[i]); if (h) pad_get = (void *)GetProcAddress(h, "XInputGetState"); }

    int a = MHF_HOOK_REGS(C, SITE_UPDATE, FN_UPDATE, 0, on_update, NULL);
    int b = a ? a : MHF_HOOK_REGS(C, SITE_ENDING, FN_ENDING, 0, on_ending, NULL);
    if (b) { MHF_LOG(C, "quick retire: hook failed (%d) - different game build or another mod", b); return -1; }
    if (reward_action) {
        if (MHF_HOOK_CALL(C, SITE_REWARD_A, FN_REWARD, (void *)on_reward_a, (void **)&reward_next_a) ||
            MHF_HOOK_CALL(C, SITE_REWARD_B, FN_REWARD, (void *)on_reward_b, (void **)&reward_next_b)) {
            MHF_LOG(C, "quick retire: reward screen hook failed - rewards are collected by hand");
        }
    }
    stop = 0; th = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    MHF_LOG(C, "quick retire ON");
    return 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {
    stop = 1;
    if (th) { WaitForSingleObject(th, 2000); CloseHandle(th); th = NULL; }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) { inst = h; DisableThreadLibraryCalls(h); } return TRUE; }
