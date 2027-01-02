/* Yellow hint text in a corner of the game window: a small click-through window that follows the game.
 * Everything here runs on the mod's worker thread. */
#ifndef HINT_H
#define HINT_H
#include <windows.h>

#define HINT_KEY RGB(1, 0, 1)                 /* this colour is see-through */
static const char *hint_msg = "";

static HWND hint_wnd, hint_game;
static HINSTANCE hint_inst;
static int hint_font_px = 20, hint_right;

static BOOL CALLBACK hint_find(HWND w, LPARAM best) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    RECT r;
    if (pid != GetCurrentProcessId() || w == hint_wnd || !IsWindowVisible(w) || !GetClientRect(w, &r)) return TRUE;
    static long area;
    if (!*(HWND*)best) area = 0;
    if (r.right * r.bottom > area && r.right > 300) { area = r.right * r.bottom; *(HWND*)best = w; }
    return TRUE;
}

static HFONT hint_font(void) {
    return CreateFontA(-hint_font_px, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
}

static LRESULT CALLBACK hint_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; GetClientRect(w, &r);
        HBRUSH key = CreateSolidBrush(HINT_KEY); FillRect(dc, &r, key); DeleteObject(key);
        HFONT f = hint_font(), old = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT);
        UINT fmt = DT_SINGLELINE | DT_VCENTER | (hint_right ? DT_RIGHT : DT_LEFT);
        SetTextColor(dc, RGB(0, 0, 0));
        for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) {
            RECT o = r; OffsetRect(&o, x, y); InflateRect(&o, -3, 0); DrawTextA(dc, hint_msg, -1, &o, fmt);
        }
        RECT t = r; InflateRect(&t, -3, 0); SetTextColor(dc, RGB(255, 225, 40)); DrawTextA(dc, hint_msg, -1, &t, fmt);
        SelectObject(dc, old); DeleteObject(f); EndPaint(w, &ps); return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

static void hint_hide(void) { if (hint_wnd && IsWindowVisible(hint_wnd)) ShowWindow(hint_wnd, SW_HIDE); }

/* corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right */
static void hint_update(int want, const char *text, int corner) {
    hint_msg = text;
    HWND fg = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(fg, &pid);
    if (!want || pid != GetCurrentProcessId()) { hint_hide(); return; }
    if (!hint_wnd) {
        WNDCLASSA c = {0}; c.lpfnWndProc = hint_proc; c.hInstance = hint_inst; c.lpszClassName = "QuickRetireHint";
        RegisterClassA(&c);
        hint_wnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                   c.lpszClassName, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, hint_inst, NULL);
        if (!hint_wnd) return;
        SetLayeredWindowAttributes(hint_wnd, HINT_KEY, 0, LWA_COLORKEY);
    }
    if (!IsWindow(hint_game) || !IsWindowVisible(hint_game)) { hint_game = NULL; EnumWindows(hint_find, (LPARAM)&hint_game); }
    RECT r; POINT p = {0, 0};
    if (!hint_game || IsIconic(hint_game) || !GetClientRect(hint_game, &r) || !ClientToScreen(hint_game, &p)) { hint_hide(); return; }
    int px = r.bottom / 36 < 16 ? 16 : r.bottom / 36;
    HDC dc = GetDC(hint_wnd); hint_font_px = px; HFONT f = hint_font(), old = SelectObject(dc, f);
    SIZE s; GetTextExtentPoint32A(dc, hint_msg, lstrlenA(hint_msg), &s);
    SelectObject(dc, old); DeleteObject(f); ReleaseDC(hint_wnd, dc);
    int w = s.cx + 8, h = s.cy + 8, m = px / 2;
    int x = p.x + ((corner & 1) ? r.right - w - m : m), y = p.y + ((corner & 2) ? r.bottom - h - m : m);
    static RECT last; RECT now = { x, y, w, h };
    if (!IsWindowVisible(hint_wnd) || memcmp(&last, &now, sizeof now)) {
        last = now; hint_right = corner & 1;
        SetWindowPos(hint_wnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(hint_wnd, NULL, FALSE);
    }
}

static void hint_close(void) {
    if (hint_wnd) { DestroyWindow(hint_wnd); hint_wnd = NULL; UnregisterClassA("QuickRetireHint", hint_inst); }
}
#endif
