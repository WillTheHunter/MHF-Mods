/* Hunter Bento after accepting a quest, and the "no bento" warning.
 *
 * The game keeps the bento you cooked in the player info (+0x11E0, two words) and copies it into the quest when the
 * quest is accepted; at quest start only the quest's copy is read (mhfo+0x6C8B0, called from +0x3CDB81).  A bento cooked
 * after accepting never reaches that copy.  So: remember it, and put it into the quest's copy where the game reads it. */
#ifndef BENTO_H
#define BENTO_H
#include "f5.h"

#define PI_BENTO        0x11E0u       /* player info: two words, the bento you cooked (0 = none) */
#define RVA_QUEST_BENTO 0x5404244u    /* the accepted quest's copy, same two words */
#define LS_MEAL         0x9EB5u       /* lobby state: 1 = you ate a meal instead, the game then refuses a bento */
#define RVA_BENTO_USE   0x3CDB81u     /* quest start: "give the hunter the bento" */
#define RVA_BENTO_FN    0x6C8B0u

static volatile DWORD late_bento;     /* cooked while a quest was accepted: low word, high word */
static int covered;                   /* the accepted quest has your bento */
static void share_forget(void);

static int bento_valid(DWORD v) { WORD a = LOWORD(v); return a == 0xFFFF || a == 0xFFFE || (a && HIWORD(v)); }

static void put_quest_bento(DWORD base, DWORD v) {
    SIZE_T got; WriteProcessMemory(GetCurrentProcess(), (void*)(base + RVA_QUEST_BENTO), &v, 4, &got);
}

/* called every few milliseconds; returns 1 while the warning should show */
static int bento_tick(const MHFCore *C, DWORD base, int in_town, int fix) {
    static DWORD last_has, last_mine, free_since, at_accept; static int was_accepted, had_quest;
    DWORD info = rd32(base + F5_PLAYER_INFO), lobby = rd32(base + F5_LOBBY_STATE), now = GetTickCount();
    if (!info || !lobby) return 0;
    DWORD mine = rd32(info + PI_BENTO);
    int has = bento_valid(mine), accepted = rd8(lobby + 0x9EB3) != 0;
    if (has) { last_has = now ? now : 1; if (!accepted) last_mine = mine; }
    if (accepted) had_quest = 1;
    if (!accepted) {
        was_accepted = 0;
        covered = 0;
        if (!in_town) free_since = 0;
        else if (!free_since) free_since = now ? now : 1;
        else if (now - free_since > 1000) {                        /* quest given up or finished */
            late_bento = 0;
            if (had_quest) { had_quest = 0; share_forget(); }
        }
        return 0;
    }
    free_since = 0;
    if (!was_accepted) {                                            /* just accepted: was there a bento to copy? */
        was_accepted = 1;
        covered = has || (last_has && now - last_has < 3000);
        at_accept = !covered ? 0 : has ? mine : last_mine;
        MHF_LOG(C, "bento: quest accepted, yours %08X, quest's %08X", (unsigned)mine, (unsigned)rd32(base + RVA_QUEST_BENTO));
    }
    if (has && fix && mine != at_accept && mine != late_bento) {    /* cooked after accepting (or cooked again) */
        late_bento = mine;
        put_quest_bento(base, mine);
        MHF_LOG(C, "bento: cooked with the quest accepted (%08X), added to the quest", (unsigned)mine);
    }
    if (has || bento_valid(rd32(base + RVA_QUEST_BENTO))) covered = 1;   /* yours, or the host's */
    return in_town && !covered && rd8(lobby + LS_MEAL) != 1;
}
#endif
