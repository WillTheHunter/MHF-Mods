/* Box Swap (Forward.5) - port of Relial's plugin (original by Pax).
 * In town with no quest accepted, using the ITEM box opens the EQUIPMENT box.
 * One 4-byte change: the entry for object type 0x26 in the game's interaction jump table. */
#include "f5.h"
#define TABLE_ENTRY_26 (0x1E7494u + (0x26 - 1) * 4)
#define H_ITEM_BOX     0x1E700Cu
#define H_EQUIP_BOX    0x1E6FF1u
#define AREA_EXCLUDED  205           /* the original plugin excludes this area */
static const MHFCore *C;
static DWORD base, item_box, equip_box;
static volatile LONG always;
DWORD box_dest;

int box_pick(void) {
    int swap = f5_area(base) != AREA_EXCLUDED && (always || !f5_quest_accepted(base));
    box_dest = swap ? equip_box : item_box;
    return swap;
}
__attribute__((naked)) static void box_stub(void) {
    __asm__ volatile("pushfl\n pushal\n call _box_pick\n popal\n popfl\n jmp *_box_dest\n");
}

__declspec(dllexport) int __cdecl ModInit(const MHFCore *core) {
    C = core; base = C->game_base; item_box = base + H_ITEM_BOX; equip_box = base + H_EQUIP_BOX;
    always = MHF_CFG_INT(C, "with_quest", 0);
    DWORD expect = item_box, repl = (DWORD)box_stub;
    int r = MHF_PATCH(C, TABLE_ENTRY_26, &expect, &repl, 4);
    if (r) { MHF_LOG(C, "box swap: patch failed (%d) - different game build or another mod", r); return -1; }
    MHF_LOG(C, "box swap ON (%s)", always ? "always" : "only without a quest");
    return 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
