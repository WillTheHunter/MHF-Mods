/* Quick Retire: what to change each frame.  No Windows calls here, so it can be tested on its own. */
#ifndef QR_LOGIC_H
#define QR_LOGIC_H
/* quest info */
#define Q_STATE   0x00            /* u8: 0 = running, 1 = completed */
#define Q_STEP    0x01            /* u8: step inside the state */
#define Q_TIMER   0x10            /* u32: frames left of the current wait */
#define Q_WAIT_STEP 5             /* completed quest: from this step on the game is only waiting */
/* player info */
#define PI_TIMER1 0x04            /* u16: result screen timers */
#define PI_TIMER2 0x06
#define PI_END    0xAFE           /* u8: how the quest ends for you; 7 = retired */
#define END_RETIRED 7
#define HOLD_MS   1000            /* retire: how long the bind must be held */

typedef struct { int auto_skip, fast_abandon; } QrOptions;
typedef struct { int skipping, held, fired; unsigned long since; } QrState;

/* Running-quest frame.  Returns bit 0: call the game's retire function; bit 1: a skippable wait is on screen. */
static int qr_quest_frame(QrState *s, const QrOptions *o, unsigned char *quest,
                          int retire_down, int skip_down, unsigned long now) {
    int out = 0;
    if (!quest) return 0;
    if (!retire_down) { s->held = 0; s->fired = 0; }
    else if (quest[Q_STATE] == 0 && !s->fired) {
        if (!s->held) { s->held = 1; s->since = now; }
        else if (now - s->since >= HOLD_MS) { s->fired = 1; out |= 1; }
    }
    if (quest[Q_STATE] == 0) s->skipping = 0;
    if (quest[Q_STATE] == 1 && quest[Q_STEP] >= Q_WAIT_STEP) {
        if (o->auto_skip || skip_down) s->skipping = 1;
        if (s->skipping) *(unsigned int *)(quest + Q_TIMER) = 0;
        else out |= 2;
    }
    return out;
}

/* Quest-ending frame: finish the result screen timers at once after a skip or a retire. */
static void qr_end_frame(const QrState *s, const QrOptions *o, unsigned char *info) {
    if (!info) return;
    if (s->skipping || (o->fast_abandon && info[PI_END] == END_RETIRED)) {
        *(unsigned short *)(info + PI_TIMER1) = 0xC0;
        *(unsigned short *)(info + PI_TIMER2) = 0x96;
    }
}

/* Quest reward screen.  The game's menu handler is a small state machine; to act for the player we put it on the
 * Yes/No confirmation of the wanted option and press "Yes" once, so the game does the sending / selling itself. */
#define R_SEND  1
#define R_SELL  2
#define RW_DELAY 45               /* frames the screen is shown before acting; any button press keeps the items */
#define IN_OK    0x20
#define IN_REPEAT 0x3C00
typedef struct {
    unsigned char *menu;          /* +0 stage, +1 option, +2 step, +3 mode, +0xA list owner, +0xC confirm cursor (0 = Yes) */
    unsigned short *timer;        /* frames left on the screen */
    unsigned int *pressed, *repeat;
    unsigned char *mouse;         /* bit 0x40: click */
    unsigned char *list_flag;     /* +0: set while confirming, +2 (u16): message id */
    unsigned char *player;        /* player info; 48 reward slots of 8 bytes at +0x3C (u16 item, s16 count) */
} QrRewardMem;
typedef struct { int frames, done; unsigned short last_timer; unsigned long last; int site;
                 unsigned int saved_pressed, saved_repeat; int injected; } QrReward;

static int qr_has_rewards(const unsigned char *player) {
    for (int i = 0; i < 48; i++) if (*(const unsigned short *)(player + 0x3C + 8 * i)) return 1;
    return 0;
}
/* call before the game's handler */
static void qr_reward_before(QrReward *r, int action, const QrRewardMem *m, int site, unsigned long now) {
    r->injected = 0;
    if (!action || !m->player) return;
    if (site != r->site || now - r->last > 500 || *m->timer > r->last_timer) { r->frames = 0; r->done = 0; }   /* a new screen */
    r->site = site; r->last = now; r->last_timer = *m->timer;
    if (r->done || m->menu[0] != 0) { r->done = 1; return; }      /* the player is already inside a menu */
    r->frames++;
    if (r->frames > 5 && ((*m->pressed & 0xFFFF) || (*m->repeat & IN_REPEAT) || (*m->mouse & 0x40))) { r->done = 1; return; }
    if (r->frames < RW_DELAY || !qr_has_rewards(m->player)) return;
    m->menu[0] = 1;                                   /* confirmation stage */
    m->menu[1] = action == R_SEND ? 2 : 3;            /* Send All to Item Box / Sell Items & Exit */
    m->menu[2] = 0; m->menu[3] = 0;
    m->menu[0xA] = 0xFF;
    m->menu[0xC] = 0;                                 /* Yes */
    m->list_flag[0] = 1; *(unsigned short *)(m->list_flag + 2) = action == R_SEND ? 8 : 3;
    r->saved_pressed = *m->pressed; r->saved_repeat = *m->repeat;
    *m->pressed = IN_OK; *m->repeat = r->saved_repeat & ~IN_REPEAT;
    r->injected = 1;
}
/* call after the game's handler */
static void qr_reward_after(QrReward *r, const QrRewardMem *m) {
    if (!r->injected) return;
    *m->pressed = r->saved_pressed; *m->repeat = r->saved_repeat;
    if (m->menu[0] != 1) r->done = 1;                 /* accepted */
    else { m->menu[0] = 0; m->list_flag[0] = 0; r->frames = RW_DELAY; }   /* input is blocked: undo, try again */
    r->injected = 0;
}
#endif
