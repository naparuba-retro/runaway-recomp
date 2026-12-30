/* Steam Deck test, step 0 of docs/design-tactile.md: shows and logs what a Windows program receives from the touch screen */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define LINES 18
static wchar_t lines[LINES][128];
static int nlines, mx = -100, my = -100, down, repeat, lastmsg;
static int cdown, cup, cmove, cdbl, cright, cpointer;
static FILE* logf_;
static DWORD t0;
static char wine[64] = "non (Windows)";

static const wchar_t* name(UINT m) {
    switch (m) {
    case WM_MOUSEMOVE: return L"deplacement";
    case WM_LBUTTONDOWN: return L"APPUI";
    case WM_LBUTTONUP: return L"RELACHEMENT";
    case WM_LBUTTONDBLCLK: return L"DOUBLE APPUI";
    case WM_RBUTTONDOWN: return L"appui DROIT";
    case WM_RBUTTONUP: return L"relachement DROIT";
    case 0x246: return L"pointeur : pose";
    case 0x247: return L"pointeur : leve";
    case 0x240: return L"toucher brut";
    }
    return L"?";
}

static RECT quit_box(HWND w) { RECT r; GetClientRect(w, &r); RECT q = { r.right - 260, r.bottom - 130, r.right - 20, r.bottom - 20 }; return q; }

static void note(HWND w, UINT m, int x, int y) {
    DWORD t = GetTickCount() - t0;
    int touch = (GetMessageExtraInfo() & 0xFFFFFF00) == 0xFF515700;
    if (logf_) { fprintf(logf_, "%7lu ms  %-18ls x=%d y=%d%s\n", t, name(m), x, y, touch ? "  (doigt)" : ""); fflush(logf_); }
    if (m == WM_MOUSEMOVE && lastmsg == (int)m && nlines) repeat++;
    else {
        if (nlines == LINES) { memmove(lines[0], lines[1], sizeof lines[0] * (LINES - 1)); nlines--; }
        nlines++; repeat = 1;
    }
    lastmsg = m;
    swprintf(lines[nlines - 1], 128, repeat > 1 ? L"%6.1f s   %s  x=%d y=%d   (x%d)" : L"%6.1f s   %s  x=%d y=%d", t / 1000.0, name(m), x, y, repeat);
    InvalidateRect(w, 0, FALSE);
}

static void text(HDC dc, int x, int y, const wchar_t* s, COLORREF c) { SetTextColor(dc, c); TextOutW(dc, x, y, s, (int)wcslen(s)); }

static void paint(HWND w, HDC out) {
    RECT r; GetClientRect(w, &r);
    HDC dc = CreateCompatibleDC(out); HBITMAP bm = CreateCompatibleBitmap(out, r.right, r.bottom); HGDIOBJ old = SelectObject(dc, bm);
    FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    HFONT f = CreateFontW(28, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"); HGDIOBJ oldf = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT);
    wchar_t s[200]; int i;
    text(dc, 20, 12, L"1) toucher bref   2) maintenir 2 s   3) glisser d'un bord à l'autre   4) toucher deux fois vite", RGB(255, 210, 90));
    swprintf(s, 200, L"écran %d x %d    Wine/Proton : %hs", (int)r.right, (int)r.bottom, wine); text(dc, 20, 52, s, RGB(150, 190, 255));
    swprintf(s, 200, L"appuis %d   relâchements %d   déplacements %d   doubles %d   droits %d   pointeur %d", cdown, cup, cmove, cdbl, cright, cpointer); text(dc, 20, 86, s, RGB(150, 190, 255));
    for (i = 0; i < nlines; i++) text(dc, 20, 134 + i * 32, lines[i], RGB(235, 235, 235));
    RECT q = quit_box(w); HBRUSH b = CreateSolidBrush(RGB(120, 40, 30)); FillRect(dc, &q, b); DeleteObject(b);
    SetTextColor(dc, RGB(255, 255, 255)); DrawTextW(dc, L"QUITTER", -1, &q, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    HPEN pen = CreatePen(PS_SOLID, 5, down ? RGB(255, 210, 90) : RGB(255, 255, 255)); HGDIOBJ oldp = SelectObject(dc, pen); SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, mx - 40, my - 40, mx + 40, my + 40);
    SelectObject(dc, oldp); DeleteObject(pen); SelectObject(dc, oldf); DeleteObject(f);
    BitBlt(out, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    static int pressed_quit;
    POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
    switch (m) {
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: case WM_RBUTTONUP:
        if (m == WM_MOUSEMOVE && p.x == mx && p.y == my) return 0;
        mx = p.x; my = p.y;
        if (m == WM_MOUSEMOVE) cmove++;
        if (m == WM_LBUTTONDOWN) { cdown++; down = 1; }
        if (m == WM_LBUTTONDBLCLK) { cdbl++; down = 1; }
        if (m == WM_LBUTTONUP) { cup++; down = 0; }
        if (m == WM_RBUTTONDOWN) cright++;
        note(w, m, p.x, p.y);
        { RECT q = quit_box(w);
          if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) pressed_quit = PtInRect(&q, p);
          if (m == WM_LBUTTONUP && pressed_quit && PtInRect(&q, p)) DestroyWindow(w); }
        return 0;
    case 0x246: case 0x247: ScreenToClient(w, &p); cpointer++; note(w, m, p.x, p.y); break;
    case WM_KEYDOWN: if (wp == VK_ESCAPE) DestroyWindow(w); return 0;
    case WM_PAINT: { PAINTSTRUCT ps; paint(w, BeginPaint(w, &ps)); EndPaint(w, &ps); return 0; }
    case WM_PRINTCLIENT: paint(w, (HDC)wp); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    char path[MAX_PATH]; char* slash; MSG msg; WNDCLASSW wc = { 0 };
    int hidden = strstr(cmd, "--cache") != 0;                 /* automatic check on the PC: off screen, never takes the focus */
    const char* (__cdecl *ver)(void) = (const char* (__cdecl *)(void))GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version");
    if (ver) snprintf(wine, sizeof wine, "oui, %s", ver());
    GetModuleFileNameA(0, path, MAX_PATH); slash = strrchr(path, '\\'); if (slash) slash[1] = 0; strcat(path, "essai_toucher.log");
    logf_ = fopen(path, "w"); t0 = GetTickCount();
    if (logf_) fprintf(logf_, "ecran %d x %d, wine : %s\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), wine);
    wc.style = CS_DBLCLKS; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.hCursor = LoadCursor(0, IDC_ARROW); wc.lpszClassName = L"EssaiToucher";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(hidden ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0, L"EssaiToucher", L"Essai du toucher", WS_POPUP,
                             hidden ? -4000 : 0, 0, hidden ? 1280 : GetSystemMetrics(SM_CXSCREEN), hidden ? 800 : GetSystemMetrics(SM_CYSCREEN), 0, 0, inst, 0);
    ShowWindow(w, hidden ? SW_SHOWNOACTIVATE : SW_SHOW);
    while (GetMessageW(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (logf_) { fprintf(logf_, "fin : appuis %d, relachements %d, deplacements %d, doubles %d, droits %d, pointeur %d\n", cdown, cup, cmove, cdbl, cright, cpointer); fclose(logf_); }
    return 0;
}
