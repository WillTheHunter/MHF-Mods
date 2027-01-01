/* "Auto-Gather ON" in a corner of the game window: a small click-through window that follows the game.
 * If another overlay already sits in that corner it goes under it (above it in the bottom corners).
 * Everything here runs on the mod's worker thread. */
#ifndef INDICATOR_H
#define INDICATOR_H
#include <windows.h>

#define IND_CLASS "HoldToGatherIndicator"
#define IND_KEY   RGB(1, 0, 1)                 /* this colour is see-through */
#define IND_TEXT  "Auto-Gather ON"

static HWND ind_wnd, ind_game;
static HINSTANCE ind_inst;
static int ind_px = 18, ind_right;
static RECT ind_last;

typedef struct { HWND best; long area; } Found;
static BOOL CALLBACK ind_find(HWND w, LPARAM p) {
    Found *f = (Found*)p; DWORD pid = 0; RECT r;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || w == ind_wnd || !IsWindowVisible(w) || !GetClientRect(w, &r)) return TRUE;
    if (r.right > 300 && r.right * r.bottom > f->area) { f->area = r.right * r.bottom; f->best = w; }
    return TRUE;
}

typedef struct { RECT want, hit; long limit; int found; } Block;
static BOOL CALLBACK ind_blocker(HWND w, LPARAM p) {
    Block *b = (Block*)p; RECT r, x;
    if (w == ind_wnd || w == ind_game || !IsWindowVisible(w) || IsIconic(w)) return TRUE;
    if (!(GetWindowLongA(w, GWL_EXSTYLE) & WS_EX_TOPMOST) || !GetWindowRect(w, &r)) return TRUE;
    if ((r.right - r.left) * (r.bottom - r.top) > b->limit) return TRUE;     /* a see-through full-screen layer */
    if (IntersectRect(&x, &r, &b->want)) { b->hit = r; b->found = 1; return FALSE; }
    return TRUE;
}

static HFONT ind_font(void) {
    return CreateFontA(-ind_px, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
}

static LRESULT CALLBACK ind_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; GetClientRect(w, &r);
        HBRUSH key = CreateSolidBrush(IND_KEY); FillRect(dc, &r, key); DeleteObject(key);
        HFONT f = ind_font(), old = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT);
        UINT fmt = DT_SINGLELINE | DT_VCENTER | (ind_right ? DT_RIGHT : DT_LEFT);
        SetTextColor(dc, RGB(0, 0, 0));
        for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) {
            RECT o = r; OffsetRect(&o, x, y); InflateRect(&o, -3, 0); DrawTextA(dc, IND_TEXT, -1, &o, fmt);
        }
        RECT t = r; InflateRect(&t, -3, 0); SetTextColor(dc, RGB(120, 255, 120)); DrawTextA(dc, IND_TEXT, -1, &t, fmt);
        SelectObject(dc, old); DeleteObject(f); EndPaint(w, &ps); return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

static void ind_hide(void) { if (ind_wnd && IsWindowVisible(ind_wnd)) ShowWindow(ind_wnd, SW_HIDE); }

/* corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right */
static void ind_update(int want, int corner) {
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (!want || pid != GetCurrentProcessId()) { ind_hide(); return; }
    if (!ind_wnd) {
        WNDCLASSA c = {0}; c.lpfnWndProc = ind_proc; c.hInstance = ind_inst; c.lpszClassName = IND_CLASS;
        RegisterClassA(&c);
        ind_wnd = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                  IND_CLASS, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, ind_inst, NULL);
        if (!ind_wnd) return;
        SetLayeredWindowAttributes(ind_wnd, IND_KEY, 0, LWA_COLORKEY);
    }
    if (!IsWindow(ind_game) || !IsWindowVisible(ind_game)) {
        Found f = {0}; EnumWindows(ind_find, (LPARAM)&f); ind_game = f.best;
    }
    RECT r; POINT p = {0, 0};
    if (!ind_game || IsIconic(ind_game) || !GetClientRect(ind_game, &r) || !ClientToScreen(ind_game, &p)) { ind_hide(); return; }
    ind_px = r.bottom / 40 < 15 ? 15 : r.bottom / 40;
    HDC dc = GetDC(ind_wnd); HFONT f = ind_font(), old = SelectObject(dc, f);
    SIZE s; GetTextExtentPoint32A(dc, IND_TEXT, lstrlenA(IND_TEXT), &s);
    SelectObject(dc, old); DeleteObject(f); ReleaseDC(ind_wnd, dc);
    int w = s.cx + 8, h = s.cy + 8, m = ind_px / 2;
    int x = p.x + ((corner & 1) ? r.right - w - m : m), y = p.y + ((corner & 2) ? r.bottom - h - m : m);

    Block b; b.limit = r.right * r.bottom / 5 * 3;
    int home = y;
    for (int i = 0; i < 8; i++) {                                  /* step past whatever is already there */
        SetRect(&b.want, x, y, x + w, y + h); b.found = 0; EnumWindows(ind_blocker, (LPARAM)&b);
        if (!b.found) break;
        y = (corner & 2) ? b.hit.top - h - 4 : b.hit.bottom + 4;
    }
    if (y < p.y || y + h > p.y + r.bottom) y = home;               /* no room left: stay in the corner */

    RECT now = { x, y, w, h };
    if (!IsWindowVisible(ind_wnd) || memcmp(&ind_last, &now, sizeof now)) {
        ind_last = now; ind_right = corner & 1;
        SetWindowPos(ind_wnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(ind_wnd, NULL, FALSE);
    }
}

static void ind_close(void) {
    if (ind_wnd) { DestroyWindow(ind_wnd); ind_wnd = NULL; }
    UnregisterClassA(IND_CLASS, ind_inst);
}
#endif
