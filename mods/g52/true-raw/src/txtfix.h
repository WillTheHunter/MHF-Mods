/* G5.2 element / status text, shared by the stalker (dinput8.dll) and the True Raw mod.  The including file provides
 * rd(src,dst,n) and wr(dst,src,n) -> 1 on success.  "...%3d0" is trimmed to "...%3d" and the byte after the old terminator is set to 1,
 * so the change can be told apart from a format that never had the 0, and undone.  Both bytes are inside the original string. */
#define TXT_EVENT "Local\\MHFTrueRawBloatText"   /* exists while the mod wants the game's original numbers: the stalker then leaves the text alone */
static int txt_kind(const BYTE *p, int n) { return n >= 3 && p[n-1] == 'd' && (p[n-2] == '3' || p[n-2] == '2') && p[n-3] == '%'; }
/* str = address of one string; restore = 0: trim, 1: undo.  Returns 1 if it was changed. */
static int txt_fix(DWORD str, int restore) {
    BYTE b[64]; if (str < 0x10000 || (str & 0x80000000) || !rd((void*)(uintptr_t)str, b, sizeof b)) return 0;
    int n = 0; while (n < 41 && b[n]) n++; if (n > 40) return 0;
    if (!restore) {
        if (n < 4 || b[n-1] != '0' || !txt_kind(b, n - 1)) return 0;
        BYTE mark[2] = { 0, 1 }; return wr((void*)(uintptr_t)(str + n - 1), mark, 2);
    }
    if (!txt_kind(b, n) || b[n+1] != 1) return 0;
    BYTE back[2] = { '0', 0 }; return wr((void*)(uintptr_t)(str + n), back, 2);
}
