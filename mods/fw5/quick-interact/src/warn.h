/* Yellow warning text in a corner of the game window: a small click-through window that follows the game.
 * Everything here runs on the mod's worker thread. */
#ifndef WARN_H
#define WARN_H
#include <windows.h>

#define WARN_KEY RGB(1, 0, 1)                 /* this colour is see-through */
#define WARN_TEXT "No Hunter Bento!  Eat one before you depart."

static HWND warn_wnd, warn_game;
static HINSTANCE warn_inst;
static int warn_font_px = 20, warn_right;

static BOOL CALLBACK warn_find(HWND w, LPARAM best) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    RECT r;
    if (pid != GetCurrentProcessId() || w == warn_wnd || !IsWindowVisible(w) || !GetClientRect(w, &r)) return TRUE;
    static long area;
    if (!*(HWND*)best) area = 0;
    if (r.right * r.bottom > area && r.right > 300) { area = r.right * r.bottom; *(HWND*)best = w; }
    return TRUE;
}

static HFONT warn_font(void) {
    return CreateFontA(-warn_font_px, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
}

static LRESULT CALLBACK warn_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; GetClientRect(w, &r);
        HBRUSH key = CreateSolidBrush(WARN_KEY); FillRect(dc, &r, key); DeleteObject(key);
        HFONT f = warn_font(), old = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT);
        UINT fmt = DT_SINGLELINE | DT_VCENTER | (warn_right ? DT_RIGHT : DT_LEFT);
        SetTextColor(dc, RGB(0, 0, 0));
        for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) {
            RECT o = r; OffsetRect(&o, x, y); InflateRect(&o, -3, 0); DrawTextA(dc, WARN_TEXT, -1, &o, fmt);
        }
        RECT t = r; InflateRect(&t, -3, 0); SetTextColor(dc, RGB(255, 225, 40)); DrawTextA(dc, WARN_TEXT, -1, &t, fmt);
        SelectObject(dc, old); DeleteObject(f); EndPaint(w, &ps); return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

static void warn_hide(void) { if (warn_wnd && IsWindowVisible(warn_wnd)) ShowWindow(warn_wnd, SW_HIDE); }

/* corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right */
static void warn_update(int want, int corner) {
    HWND fg = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(fg, &pid);
    if (!want || pid != GetCurrentProcessId()) { warn_hide(); return; }
    if (!warn_wnd) {
        WNDCLASSA c = {0}; c.lpfnWndProc = warn_proc; c.hInstance = warn_inst; c.lpszClassName = "QuickInteractWarn";
        RegisterClassA(&c);
        warn_wnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                   c.lpszClassName, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, warn_inst, NULL);
        if (!warn_wnd) return;
        SetLayeredWindowAttributes(warn_wnd, WARN_KEY, 0, LWA_COLORKEY);
    }
    if (!IsWindow(warn_game) || !IsWindowVisible(warn_game)) { warn_game = NULL; EnumWindows(warn_find, (LPARAM)&warn_game); }
    RECT r; POINT p = {0, 0};
    if (!warn_game || IsIconic(warn_game) || !GetClientRect(warn_game, &r) || !ClientToScreen(warn_game, &p)) { warn_hide(); return; }
    int px = r.bottom / 36 < 16 ? 16 : r.bottom / 36;
    HDC dc = GetDC(warn_wnd); warn_font_px = px; HFONT f = warn_font(), old = SelectObject(dc, f);
    SIZE s; GetTextExtentPoint32A(dc, WARN_TEXT, lstrlenA(WARN_TEXT), &s);
    SelectObject(dc, old); DeleteObject(f); ReleaseDC(warn_wnd, dc);
    int w = s.cx + 8, h = s.cy + 8, m = px / 2;
    int x = p.x + ((corner & 1) ? r.right - w - m : m), y = p.y + ((corner & 2) ? r.bottom - h - m : m);
    static RECT last; RECT now = { x, y, w, h };
    if (!IsWindowVisible(warn_wnd) || memcmp(&last, &now, sizeof now)) {
        last = now; warn_right = corner & 1;
        SetWindowPos(warn_wnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(warn_wnd, NULL, FALSE);
    }
}

static void warn_close(void) {
    if (warn_wnd) { DestroyWindow(warn_wnd); warn_wnd = NULL; UnregisterClassA("QuickInteractWarn", warn_inst); }
}
#endif
