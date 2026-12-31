/* Daily quests that stop showing up.
 *
 * The game reads your daily quest count from the server once, at log in.  After that it guesses: +1 when you claim the
 * daily bonus, -1 when you use one.  A server that gives more than one (or a claim the game misses) leaves the guess
 * too low and the quest disappears until you log in again.  This asks the server for the real numbers while you are in
 * town, with the same message the game sends at log in, and puts them where the game keeps them. */
#ifndef DAILY_H
#define DAILY_H
#include "share.h"

#define RVA_REPLY_SLOT     0x92B6C0u   /* ecx = connection + 0x1C; (opcode, dest, size) -> handle, callee pops */
#define RVA_REPLY_CHECK    0x92BBC0u   /* ecx = connection + 0x1C; (handle, &length, &status, free), callee pops */
#define RVA_COUNTS_STORE   0x93E240u   /* eax = the counters; (bonus, daily, promo), callee pops */
#define RVA_COUNTS_READ    0x93E0C0u   /* ecx = key, edx = stored value */
#define RVA_COUNTS         0x56AA89Cu  /* bonus, daily, promo, key */
#define RVA_UPD_PENDING    0x56AA888u  /* an update the server has not answered yet */
#define RVA_UPD_STATE      0x56AA890u  /* 1 = an update waiting to be sent */
#define OP_GET_ETC_POINTS  0x00DEu

static BYTE *counts_buf;               /* never freed: an answer may arrive late */
static DWORD counts_handle, counts_asked;
static int counts_lost;

static DWORD be32(const BYTE *p) { return (DWORD)p[0] << 24 | (DWORD)p[1] << 16 | (DWORD)p[2] << 8 | p[3]; }

static void daily_tick(const MHFCore *C, DWORD base) {
    DWORD now = GetTickCount(), conn = connection(base);
    int busy = rd32(base + RVA_UPD_PENDING) != 0 || rd32(base + RVA_UPD_STATE) == 1;
    if (!rd32(base + RVA_COUNTS + 12)) return;                          /* log in not finished */
    if (counts_handle) {
        DWORD len = 0; BYTE status = 0;
        DWORD args[4] = { counts_handle, (DWORD)&len, (DWORD)&status, 1 };
        if (game_call(base + RVA_REPLY_CHECK, conn + 0x1C, args, 4) & 0xFF) {
            counts_handle = 0; counts_lost = 0;
            if (status || counts_buf[0] != 3 || busy) return;
            DWORD v[3] = { be32(counts_buf + 1), be32(counts_buf + 5), be32(counts_buf + 9) };
            if (v[0] > 1000 || v[1] > 1000) return;
            static DWORD seen = 0xFFFFFFFFu;
            if (v[1] != seen) { seen = v[1]; MHF_LOG(C, "daily: the server says %u daily, %u bonus", (unsigned)v[1], (unsigned)v[0]); }
            game_call(base + RVA_COUNTS_STORE, base + RVA_COUNTS, v, 3);
        } else if (now - counts_asked > 30000) { counts_handle = 0; counts_lost++; }
        return;
    }
    if (busy || counts_lost >= 3 || (counts_asked && now - counts_asked < 5000)) return;
    BYTE *out = (BYTE*)rd32(conn + 0x0C);                               /* where the next message goes */
    if (!out) return;
    if (!counts_buf) counts_buf = VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!counts_buf) return;
    memset(counts_buf, 0, 16);
    DWORD slot[3] = { OP_GET_ETC_POINTS, (DWORD)counts_buf, 0x10000 };
    DWORD h = game_call(base + RVA_REPLY_SLOT, conn + 0x1C, slot, 3);
    counts_asked = now ? now : 1;
    if (!h) return;
    BYTE msg[6] = { 0, OP_GET_ETC_POINTS, (BYTE)(h >> 24), (BYTE)(h >> 16), (BYTE)(h >> 8), (BYTE)h };
    memcpy(out, msg, 6);
    *(DWORD*)(conn + 0x0C) = (DWORD)(out + 6);
    counts_handle = h;
}
#endif
