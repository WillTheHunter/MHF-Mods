/* Forward.5 mhfo.dll addresses (offsets from the module base), shared by both mods. */
#ifndef F5_H
#define F5_H
#include "mhf_core.h"
#define F5_PLAYER_INFO   0x54ED744u   /* ptr: +0x14 u16 area, +0xAF8 u8 own player index */
#define F5_PLAYERS       0x4AD35E0u   /* player structs */
#define F5_PLAYER_SIZE   0xEE0u
#define F5_LOBBY_STATE   0x0C7A8E4u   /* ptr: +0x9EB3 quest accepted, +0x9EB8 day flag (1 = Legendary Artisan in town) */
#define F5_NPCS          0x57AEE88u   /* ptr to 40 NPC structs: +0 alive, +0x500 type */
#define F5_NPC_SIZE      0xD80u
#define F5_NPC_COUNT     40
#define F5_INTERACT_STATE 0x5896880u  /* 0 = free */
#define F5_BUTTONS       0x55760D0u
#define F5_BTN_TALK      0x10000000u
#define F5_TOWN_AREAS    0x0BC4270u   /* u16[40] */
/* player struct */
#define PL_IDX      0x00C
#define PL_TARGET   0x45C             /* NPC pointer, or the player itself for an object */
#define PL_OBJ      0xAB0             /* pointer to a 0x18-byte interaction entry */
#define PL_OBJ_SEL  0xC54
#define PL_OBJ_MORE 0xD80             /* 8 pointers */

static int rd(const void *src, void *dst, SIZE_T n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), src, dst, n, &got) && got == n; }
static DWORD rd32(DWORD a) { DWORD v = 0; rd((void*)a, &v, 4); return v; }
static WORD rd16(DWORD a) { WORD v = 0; rd((void*)a, &v, 2); return v; }
static BYTE rd8(DWORD a) { BYTE v = 0; rd((void*)a, &v, 1); return v; }
static WORD f5_area(DWORD base) { DWORD i = rd32(base + F5_PLAYER_INFO); return i ? rd16(i + 0x14) : 0; }
static int f5_quest_accepted(DWORD base) { DWORD s = rd32(base + F5_LOBBY_STATE); return s && rd8(s + 0x9EB3) != 0; }
#endif
