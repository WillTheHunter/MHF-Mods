/* Hold to Gather - decision logic (MHF Forward.5). All addresses are RVAs from the F5 game module. */
#include <stdint.h>

#define RVA_PAD_HELD   0x055760C8u  /* u32: raw buttons currently held */
#define RVA_GAME       0x054ED744u  /* ptr: +0xAF8 local player index (u8) */
#define RVA_PLAYERS    0x04AD35E0u  /* player structs, 0xEE0 bytes each */
#define RVA_PAD_PRESSED 0x055760D0u /* u32: raw buttons newly pressed; the HUD picks pickaxe / net from this */
#define BTN_INTERACT   0x20000000u  /* action button in the raw pad */
#define PAD_ACTION     0x0020u      /* action button in the hunter's pad words: +0x430 held, +0x434 pressed */
#define PAD_ITEM       0x0200u      /* item-use button, same words */
#define NO_ICON        0xFFFFu      /* player +0xD5E: which interaction icon the HUD shows next to the hunter */

typedef struct { int action_button, item_button; } Options;

/* Auto-gather presses for you, so it only answers icons that mean "something to collect here".  Doors, NPCs, boxes
 * and area exits show none of these. */
enum { ICON_GATHER = 0, ICON_CARVE_SPOT = 2, ICON_MINE = 3, ICON_BUG = 4, ICON_GATHER_CARVE = 6, AUTO_GIVE_UP = 20 };
static int auto_icon(unsigned icon) {
    return icon == ICON_GATHER || icon == ICON_CARVE_SPOT || icon == ICON_MINE || icon == ICON_BUG || icon == ICON_GATHER_CARVE;
}

/* Timing: one press when the hunter can use it, never a stream.
 *  - at once when the icon shows up while the button is held
 *  - if a press starts an animation, nothing more until that animation ends
 *  - SETTLE frames after it ends, the next press; if the hunter is not quite ready for it, up to EAGER_PRESSES
 *    quick ones EAGER_GAP frames apart, so a chain does not stall
 *  - a press the game ignores is retried every RETRY frames, and after TRIES of those every SLOW frames: never
 *    given up on, because some poses (getting up after a crouched carve) refuse presses for longer */
enum { EAGER_PRESSES = 8, EAGER_GAP = 3, SETTLE = 1, ANSWER = 6, RETRY = 15, TRIES = 6, SLOW = 30, STARTUP = 10, BUSY_LIMIT = 150, FREE_ACTIONS = 0x14 };

typedef struct {
    int on, busy, wait, tries;
    unsigned action, icon;
    unsigned since;       /* frames since the last press */
    unsigned busy_for;
    int eager;            /* quick presses left after an animation of ours ended */
} Repeat;

/* one frame: returns 1 when a fresh "pressed" should be handed to the game */
static int repeat_step(Repeat *r, int held, unsigned icon, unsigned action, int playing)
{
    if (!held) { r->on = 0; return 0; }
    if (r->since < 1000) r->since++;
    if (!r->on) {
        r->on = 1; r->busy = r->wait = r->tries = r->eager = 0;
        r->action = action; r->icon = NO_ICON; r->since = 1000;
    }
    if (action != r->action) {
        /* an action that starts right after a press is the game answering it */
        if (r->busy) r->eager = EAGER_PRESSES;
        r->busy = r->since <= ANSWER && action >= FREE_ACTIONS;
        r->busy_for = 0; r->tries = 0;
        r->wait = r->busy ? 0 : SETTLE;
        r->since = 1000;
        r->action = action;
    }
    if (r->busy) {
        /* some poses keep the same action once finished: the game's own "animation running" flag says so */
        if (++r->busy_for < BUSY_LIMIT && (playing || r->busy_for <= STARTUP)) return 0;
        r->busy = 0;
        r->eager = EAGER_PRESSES;
    }
    if (icon == NO_ICON) { r->icon = icon; return 0; }
    if (icon != r->icon) { r->icon = icon; r->tries = 0; r->since = 1000; }
    if (r->wait) { r->wait--; return 0; }
    if (r->since < (r->eager ? EAGER_GAP : r->tries >= TRIES ? SLOW : RETRY)) return 0;
    if (r->eager) r->eager--;
    else if (r->tries < TRIES) r->tries++;
    r->since = 0;
    return 1;
}
