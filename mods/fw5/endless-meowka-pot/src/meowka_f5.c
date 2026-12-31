/* Endless Meowka Pot (Forward.5): using a pot no longer takes a use off the rented Lucky / Super Meowka Pot.
 * The uses left are one byte (character data + 0x12289).  The game lowers it in two places when you collect
 * from pots 3-6; both instructions are replaced with NOPs.  Buying, pot count and pots 1-2 are unchanged. */
#include "mhf_core.h"

#define SITE_A 0x64D94u   /* sub al, 1                      */
#define SITE_B 0x64E94u   /* add byte [eax+0x12289], -1     */
static const BYTE ORIG_A[] = { 0x2C, 0x01 };
static const BYTE ORIG_B[] = { 0x80, 0x80, 0x89, 0x22, 0x01, 0x00, 0xFF };
static const BYTE NOPS[]   = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };

__declspec(dllexport) int __cdecl ModInit(const MHFCore *c) {
    int a = MHF_PATCH(c, SITE_A, ORIG_A, NOPS, sizeof ORIG_A);
    int b = a ? a : MHF_PATCH(c, SITE_B, ORIG_B, NOPS, sizeof ORIG_B);
    if (b) { MHF_LOG(c, "meowka pot: patch failed (%d) - different game build or another mod", b); return -1; }
    MHF_LOG(c, "endless meowka pot ON");
    return 0;
}
__declspec(dllexport) void __cdecl ModShutdown(void) {}   /* the core restores the patched bytes */
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { if (r == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
