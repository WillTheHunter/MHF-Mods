/* Hold to Gather for Monster Hunter Frontier Forward.5.
 * While the action or item button is held and the HUD shows an interaction icon next to the hunter, the game
 * is handed a fresh button press. It then does what that press normally does, with all of its own checks,
 * and does it again as soon as the hunter is free. Changes nothing on disk or on the server. */
#include <windows.h>
#include "mhf_core.h"
#include "gather_logic.h"

#define RVA_FRAME_CALL   0x003C8EFEu   /* right after the pad has been read */
#define RVA_FRAME_TARGET 0x002E2010u
#define LOG_LINES 300

#define U8(p)  (*(const uint8_t *)(p))
#define U16(p) (*(const uint16_t *)(p))
#define U32(p) (*(const uint32_t *)(p))

static const MHFCore *core;
static Options opt;
static Repeat rep;
static int lines, watch;
static unsigned watched;
static unsigned last_area = ~0u, stale;      /* buttons held through an area change wait for a release */

static int __cdecl on_frame(MHFRegs *regs, void *user)
{
    (void)regs; (void)user;
    uint8_t *base = (uint8_t *)(uintptr_t)core->game_base;
    const uint8_t *game = (const uint8_t *)(uintptr_t)U32(base + RVA_GAME);
    if (!game) return 0;
    unsigned me = U8(game + 0xAF8);
    if (me >= 100) return 0;
    uint8_t *p = base + RVA_PLAYERS + me * 0xEE0;

    unsigned held = U16(p + 0x430), own = U16(p + 0x434) & (PAD_ACTION | PAD_ITEM);
    unsigned icon = U16(p + 0xD5E), action = U8(p + 0x14) | (unsigned)U8(p + 0x15) << 8;

    /* going through an area exit with the button still down must not take the hunter straight back */
    unsigned area = U16(p + 0x7F8);
    if (area != last_area) { if (last_area != ~0u) stale |= held & (PAD_ACTION | PAD_ITEM); last_area = area; }
    stale &= held;

    /* diagnostics: what was on screen on your own presses, and what the game did next */
    if (own && lines < LOG_LINES) {
        lines++; watch = 45; watched = action;
        MHF_LOG(core, "press %X: icon %X action %X item %X", own, icon, action,
                (unsigned)U16(p + 0xA08 + (U16(p + 0xAC0) % 20) * 8));
    } else if (watch > 0) {
        watch--;
        if (action != watched && lines < LOG_LINES) {
            lines++; watched = action;
            MHF_LOG(core, "  then action %X (icon %X)", action, icon);
        }
    }

    unsigned want = held & ~stale & ((opt.action_button ? PAD_ACTION : 0) | (opt.item_button ? PAD_ITEM : 0));
    if (repeat_step(&rep, want != 0, icon, action, U32(p + 0x1E4) != 0)) {
        if (lines < LOG_LINES) { lines++; MHF_LOG(core, "fed %X: icon %X action %X", want, icon, action); }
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
    lines = watch = 0;
    last_area = ~0u; stale = 0;
    opt.action_button = MHF_CFG_INT(c, "action_button", 1);
    opt.item_button = MHF_CFG_INT(c, "item_button", 1);
    if (MHF_HOOK_REGS(c, RVA_FRAME_CALL, RVA_FRAME_TARGET, 0, on_frame, NULL) != 0) {
        MHF_LOG(c, "hold to gather: could not hook the game (different build or another mod) - disabled");
        return 1;
    }
    MHF_LOG(c, "hold to gather 1.0.0 (both buttons) ready");
    return 0;
}

__declspec(dllexport) void __cdecl ModShutdown(void) { }
