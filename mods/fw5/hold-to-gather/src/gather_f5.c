/* Hold to Gather for Monster Hunter Frontier Forward.5.
 * A key can also switch Auto-Gather on: collecting starts by itself whenever a gathering, mining, bug or carving
 * icon shows up, with nothing held.
 * While the action or item button is held and the HUD shows an interaction icon next to the hunter, the game
 * is handed a fresh button press. It then does what that press normally does, with all of its own checks,
 * and does it again as soon as the hunter is free. Changes nothing on disk or on the server. */
#include <windows.h>
#include "mhf_core.h"
#include "gather_logic.h"
#include "indicator.h"

#define RVA_FRAME_CALL   0x003C8EFEu   /* right after the pad has been read */
#define RVA_FRAME_TARGET 0x002E2010u

#define U8(p)  (*(const uint8_t *)(p))
#define U16(p) (*(const uint16_t *)(p))
#define U32(p) (*(const uint32_t *)(p))

static const MHFCore *core;
static Options opt;
static Repeat rep;
static unsigned last_area = ~0u, stale;      /* buttons held through an area change wait for a release */

static volatile LONG auto_on, stop;
static int key_vk, show_indicator, corner, fruitless;
static HANDLE worker;

/* the toggle key and the indicator live on their own thread, away from the game's */
static DWORD WINAPI watch_key(LPVOID unused)
{
    (void)unused;
    int was = 1;                                /* a key already down when we start does not count */
    while (!stop) {
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        int down = key_vk && (GetAsyncKeyState(key_vk) & 0x8000) != 0;
        if (down && !was && pid == GetCurrentProcessId()) {
            InterlockedExchange(&auto_on, !auto_on);
        }
        was = down;
        ind_update(show_indicator && auto_on, corner);
        MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        Sleep(30);
    }
    ind_close();
    return 0;
}

static int key_from_name(const char *n)
{
    static const struct { const char *name; int vk; } keys[] = {
        {"End", VK_END}, {"Delete", VK_DELETE}, {"Insert", VK_INSERT}, {"Home", VK_HOME}, {"Page Up", VK_PRIOR},
        {"Page Down", VK_NEXT}, {"Scroll Lock", VK_SCROLL}, {"Pause", VK_PAUSE}, {"None", 0} };
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++) if (!lstrcmpiA(n, keys[i].name)) return keys[i].vk;
    if ((n[0] == 'F' || n[0] == 'f') && n[1]) {
        int k = 0; for (const char *c = n + 1; *c >= '0' && *c <= '9'; c++) k = k * 10 + *c - '0';
        if (k >= 1 && k <= 12) return VK_F1 + k - 1;
    }
    return VK_END;
}

static int __cdecl on_frame(MHFRegs *regs, void *user)
{
    (void)regs; (void)user;
    uint8_t *base = (uint8_t *)(uintptr_t)core->game_base;
    const uint8_t *game = (const uint8_t *)(uintptr_t)U32(base + RVA_GAME);
    if (!game) return 0;
    unsigned me = U8(game + 0xAF8);
    if (me >= 100) return 0;
    uint8_t *p = base + RVA_PLAYERS + me * 0xEE0;

    unsigned held = U16(p + 0x430);
    unsigned icon = U16(p + 0xD5E), action = U8(p + 0x14) | (unsigned)U8(p + 0x15) << 8;

    /* going through an area exit with the button still down must not take the hunter straight back */
    unsigned area = U16(p + 0x7F8);
    if (area != last_area) { if (last_area != ~0u) stale |= held & (PAD_ACTION | PAD_ITEM); last_area = area; }
    stale &= held;

    unsigned want = held & ~stale & ((opt.action_button ? PAD_ACTION : 0) | (opt.item_button ? PAD_ITEM : 0));
    /* Auto-gather is a virtual hold of the action button, blind to every icon that is not a collecting one.
     * If presses go nowhere (no pickaxe, say) it leaves that spot alone until you step away and back. */
    int by_auto = auto_on && !want, press;
    if (icon == NO_ICON) fruitless = 0;
    press = repeat_step(&rep, want || by_auto, by_auto && !auto_icon(icon) ? NO_ICON : icon, action, U32(p + 0x1E4) != 0);
    if (rep.busy) fruitless = 0;
    if (press && by_auto) {
        if (fruitless >= AUTO_GIVE_UP) press = 0;
        else { fruitless++; want = PAD_ACTION; }
    }
    if (press) {
        if (want & PAD_ACTION) {
            /* exactly what a real press looks like, so the game chooses the tool the way it normally does */
            *(uint16_t *)(p + 0x434) |= PAD_ACTION;
            *(uint32_t *)(base + RVA_PAD_HELD) |= BTN_INTERACT;
            *(uint32_t *)(base + RVA_PAD_PRESSED) |= BTN_INTERACT;
        } else
            *(uint16_t *)(p + 0x434) |= PAD_ITEM;
    }
    return 0;
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *c)
{
    core = c;
    ZeroMemory(&rep, sizeof rep);
    last_area = ~0u; stale = 0;
    auto_on = stop = 0; fruitless = 0;
    {
        char name[24], where[24];
        MHF_CFG_STR(c, "auto_key", name, sizeof name, "End");
        MHF_CFG_STR(c, "indicator_corner", where, sizeof where, "Top right");
        key_vk = key_from_name(name);
        show_indicator = MHF_CFG_INT(c, "indicator", 1);
        corner = (strstr(where, "right") ? 1 : 0) | (strstr(where, "Bottom") ? 2 : 0);
    }
    opt.action_button = MHF_CFG_INT(c, "action_button", 1);
    opt.item_button = MHF_CFG_INT(c, "item_button", 1);
    if (MHF_HOOK_REGS(c, RVA_FRAME_CALL, RVA_FRAME_TARGET, 0, on_frame, NULL) != 0) {
        MHF_LOG(c, "hold to gather: could not hook the game (different build or another mod) - disabled");
        return 1;
    }
    worker = CreateThread(NULL, 0, watch_key, NULL, 0, NULL);
    if (!worker) MHF_LOG(c, "hold to gather: no auto-gather key (thread failed)");
    MHF_LOG(c, "hold to gather 1.1.0 ready");
    return 0;
}

__declspec(dllexport) void __cdecl ModShutdown(void)
{
    stop = 1; auto_on = 0;
    if (worker) { WaitForSingleObject(worker, 2000); CloseHandle(worker); worker = NULL; }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID reserved)
{
    (void)reserved;
    if (why == DLL_PROCESS_ATTACH) ind_inst = h;
    return TRUE;
}
