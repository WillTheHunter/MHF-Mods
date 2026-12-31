/* Sharing a late Hunter Bento with the party.
 *
 * When a quest is posted the game uploads a 0x8C-byte "quest stage" block (stage binary 1.3) to the server, once.  The
 * quest record inside it - bento included - is what hunters who join read.  So a host who eats after posting has to
 * upload the block again; hunters already in the quest have to read it again (they need this mod for that).
 * Only the normal stage messages the game itself sends are used, from the game's own thread. */
#ifndef SHARE_H
#define SHARE_H
#include "bento.h"

#define RVA_STAGE_SET      0x935E40u   /* edi = connection; (stage id, len, 1, 3, data, size), callee pops */
#define RVA_STAGE_GET      0x935F60u   /* ecx = connection; (&received, dest, size, stage id, len, 1, 3), callee pops */
#define RVA_CALL_SET_BLOCK 0x98C375u   /* the host's upload of the block */
#define RVA_STAGE_RESERVE  0x935C00u   /* (job, stage id, len, ready) */
#define RVA_CALL_RESERVE   0x98B48Du   /* taking a place in a quest */
#define RVA_CONNS          0x55D73E0u
#define RVA_CONN_INDEX     0x55358FCu
#define CONN_STRIDE        0x69438u
#define BLOCK_SIZE         0x8Cu
#define BLOCK_RECORD       0x24u       /* the quest record inside the block */
#define RVA_QUEST_RECORD   (RVA_QUEST_BENTO - 0x28u)

static char host_stage[0x20], my_stage[0x20];
static BYTE host_block[BLOCK_SIZE];
typedef struct { volatile DWORD size; BYTE data[0x200]; } Reply;
static Reply *reply;                    /* never freed: an answer may arrive late */
static DWORD asked_at; static int unanswered;

static void copy_stage_id(char *dst, const char *src, DWORD len) {   /* len includes the NUL */
    dst[0] = 0;
    if (len > 1 && len <= 0x20 && rd(src, dst, len)) dst[len - 1] = 0;
}

static void share_forget(void) { host_stage[0] = my_stage[0] = 0; asked_at = 0; unanswered = 0; if (reply) reply->size = 0; }

static int __cdecl on_set_block(MHFRegs *r, void *u) {      /* we posted a quest: keep what was uploaded */
    DWORD *a = (DWORD*)r->esp + 1;                          /* id, len, 1, 3, data, size */
    if (a[5] == BLOCK_SIZE && rd((void*)a[4], host_block, BLOCK_SIZE)) {
        copy_stage_id(host_stage, (const char*)a[0], a[1]);
        lstrcpyA(my_stage, host_stage);
    }
    return 0;
}
static int __cdecl on_reserve(MHFRegs *r, void *u) {        /* we took a place in a quest */
    DWORD *a = (DWORD*)r->esp + 1;                          /* job, id, len, ready */
    copy_stage_id(my_stage, (const char*)a[1], a[2]);
    unanswered = 0; asked_at = 0; if (reply) reply->size = 0;
    return 0;
}

static DWORD connection(DWORD base) { return base + RVA_CONNS + rd32(base + RVA_CONN_INDEX) * CONN_STRIDE; }

/* The two game functions take the connection in a register (edi for sending, ecx for reading) and pop their own
 * arguments.  This pushes args[0..n-1], puts 'conn' in edi, ecx and eax and calls; every register C relies on is
 * saved and the stack is restored from ebp. */
DWORD __cdecl game_call(DWORD fn, DWORD conn, const DWORD *args, DWORD n);
__asm__(
    ".text\n\t.globl _game_call\n"
    "_game_call:\n\t"
    "pushl %ebp\n\t movl %esp, %ebp\n\t pushl %ebx\n\t pushl %esi\n\t pushl %edi\n\t"
    "movl 16(%ebp), %esi\n\t movl 20(%ebp), %ecx\n"
    "1:\n\t pushl -4(%esi,%ecx,4)\n\t decl %ecx\n\t jnz 1b\n\t"
    "movl 12(%ebp), %edi\n\t movl %edi, %ecx\n\t movl %edi, %eax\n\t"
    "call *8(%ebp)\n\t"
    "leal -12(%ebp), %esp\n\t popl %edi\n\t popl %esi\n\t popl %ebx\n\t popl %ebp\n\t ret\n");

static int stage_set(DWORD base, const char *id, const void *data, DWORD size) {
    DWORD args[6] = { (DWORD)id, (DWORD)lstrlenA(id) + 1, 1, 3, (DWORD)data, size };
    return game_call(base + RVA_STAGE_SET, connection(base), args, 6) & 0xFF;
}
static int stage_get(DWORD base, const char *id, Reply *out) {
    DWORD args[7] = { (DWORD)&out->size, (DWORD)out->data, BLOCK_SIZE, (DWORD)id, (DWORD)lstrlenA(id) + 1, 1, 3 };
    return game_call(base + RVA_STAGE_GET, connection(base), args, 7) & 0xFF;
}

/* called from the game's thread while we stand in town */
static void share_tick(const MHFCore *C, DWORD base) {
    static DWORD sent_at;
    DWORD now = GetTickCount();
    if (!my_stage[0] || !f5_quest_accepted(base)) return;
    DWORD quest = rd32(base + RVA_QUEST_BENTO);
    if (!lstrcmpA(my_stage, host_stage)) {                              /* we are the host */
        DWORD *posted = (DWORD*)(host_block + BLOCK_RECORD + 0x28);
        if (bento_valid(quest) && *posted != quest && now - sent_at > 1000) {
            DWORD old = *posted; *posted = quest; sent_at = now;
            if (stage_set(base, host_stage, host_block, BLOCK_SIZE))
                MHF_LOG(C, "bento: quest re-uploaded with %08X", (unsigned)quest);
            else { *posted = old; MHF_LOG(C, "bento: re-upload refused, trying again"); }
        }
        return;
    }
    if (late_bento || unanswered >= 5) return;                          /* a guest who cooked keeps their own */
    if (asked_at && now - asked_at < 3000) return;
    if (!reply) reply = VirtualAlloc(NULL, sizeof(Reply), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!reply) return;
    if (asked_at) {
        if (!reply->size) unanswered++;
        else {
            unanswered = 0;
            BYTE mine[7]; DWORD v = *(DWORD*)(reply->data + BLOCK_RECORD + 0x28);
            if (rd((void*)(base + RVA_QUEST_RECORD), mine, 7) && !memcmp(mine, reply->data + BLOCK_RECORD, 7)
                && bento_valid(v) && v != quest) {
                put_quest_bento(base, v);
                MHF_LOG(C, "bento: took the host's meal %08X", (unsigned)v);
            }
        }
    }
    reply->size = 0; asked_at = now ? now : 1;
    stage_get(base, my_stage, reply);
}
#endif
