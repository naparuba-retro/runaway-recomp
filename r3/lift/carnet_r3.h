/* The hint notebook in Runaway 3 (carnet/carnet.h).  Included by safe.c.
   The button is drawn into the picture just before it is shown; opening it takes a copy of that picture, then the notebook draws on the window itself
   while the game waits inside its Present.  Where the game's state is: carnet_state.h. */
#include "../../carnet/carnet.h"
#include "carnet_state.h"

#define VT(o, i) ((*(void***)(o))[i])
typedef HRESULT (WINAPI* Fn0)(void*);
typedef ULONG (WINAPI* RelFn)(void*);
static void* n_dev;
static HWND n_hwnd;
static int n_want, n_down;
static unsigned* n_pic;      /* the picture under the notebook, 1280x720 */
static HBITMAP n_bmp;
static void* n_tex[2]; static void* n_tex_dev;      /* the button: at rest, pressed */
#define N_X 1232
#define N_Y 48
#define N_R 30
#define N_TS 64

static void n_release(void* o) { if (o) ((RelFn)VT(o, 2))(o); }

static int n_grab(void* dc) {
    if (!n_bmp) return 0;
    { HDC m = CreateCompatibleDC((HDC)dc); HGDIOBJ old = SelectObject(m, n_bmp); BitBlt((HDC)dc, 0, 0, GAME_W, GAME_H, m, 0, 0, SRCCOPY); SelectObject(m, old); DeleteDC(m); }
    return 1;
}
static void n_show(void* dc) {
    RECT r; HDC w = GetDC(n_hwnd);
    GetClientRect(n_hwnd, &r);
    SetStretchBltMode(w, HALFTONE); SetBrushOrgEx(w, 0, 0, 0);
    StretchBlt(w, 0, 0, r.right, r.bottom, (HDC)dc, 0, 0, GAME_W, GAME_H, SRCCOPY);
    ReleaseDC(n_hwnd, w);
}
static void n_map(int* x, int* y) {
    RECT r; GetClientRect(n_hwnd, &r);
    if (r.right > 0 && r.bottom > 0) { *x = *x * GAME_W / r.right; *y = *y * GAME_H / r.bottom; }
}
static Carnet* n_host(void) {
    static Carnet c;
    c.game = 3; c.w = GAME_W; c.h = GAME_H; c.top = 0; c.hwnd = n_hwnd; c.finger = touch;
    c.chapter = r3_chapter; c.has_name = r3_has_name; c.grab = n_grab; c.show = n_show; c.map = n_map;
    return &c;
}
static int n_shown(void) { return n_hwnd && r3_in_scene() && carnet_ready(n_host()); }

/* the back buffer into n_bmp: through a surface in system memory */
static int n_capture(void* dev) {
    void* bb = 0; void* mem = 0; u32 desc[8]; struct { int pitch; void* bits; } lr; int y, ok = 0;
    if (((HRESULT (WINAPI*)(void*, UINT, UINT, int, void**))VT(dev, 18))(dev, 0, 0, 0, &bb) < 0) return 0;
    if (((HRESULT (WINAPI*)(void*, u32*))VT(bb, 12))(bb, desc) >= 0 && desc[6] == GAME_W && desc[7] == GAME_H && (desc[0] == 21 || desc[0] == 22) && !desc[4] &&
        ((HRESULT (WINAPI*)(void*, UINT, UINT, u32, u32, void**, HANDLE*))VT(dev, 36))(dev, GAME_W, GAME_H, desc[0], 2, &mem, 0) >= 0 &&
        ((HRESULT (WINAPI*)(void*, void*, void*))VT(dev, 32))(dev, bb, mem) >= 0 &&
        ((HRESULT (WINAPI*)(void*, void*, const RECT*, DWORD))VT(mem, 13))(mem, &lr, 0, 16) >= 0) {
        if (!n_bmp) {
            BITMAPINFO bi; memset(&bi, 0, sizeof bi);
            bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = GAME_W; bi.bmiHeader.biHeight = -GAME_H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            n_bmp = CreateDIBSection(0, &bi, DIB_RGB_COLORS, (void**)&n_pic, 0, 0);
        }
        if (n_bmp) { for (y = 0; y < GAME_H; y++) memcpy(n_pic + y * GAME_W, (char*)lr.bits + y * lr.pitch, GAME_W * 4); ok = 1; }
        ((Fn0)VT(mem, 14))(mem);
    } else printf("safe: carnet: cannot copy the picture (%ux%u format %u, samples %u)\n", desc[6], desc[7], desc[0], desc[4]);
    n_release(mem); n_release(bb);
    return ok;
}

/* the button: drawn once by GDI over black and over white, which gives its transparency */
static void* n_texture(void* dev, int lit) {
    static unsigned px[2][N_TS * N_TS]; void* tex = 0; struct { int pitch; void* bits; } lr; int i, k;
    BITMAPINFO bi; unsigned* bits; HDC m = CreateCompatibleDC(0); HBITMAP b; HGDIOBJ old;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = N_TS; bi.bmiHeader.biHeight = -N_TS; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    b = CreateDIBSection(0, &bi, DIB_RGB_COLORS, (void**)&bits, 0, 0); old = SelectObject(m, b);
    for (k = 0; k < 2; k++) { RECT r = { 0, 0, N_TS, N_TS }; FillRect(m, &r, (HBRUSH)GetStockObject(k ? WHITE_BRUSH : BLACK_BRUSH)); carnet_icon(m, N_TS / 2, N_TS / 2, N_R, lit); GdiFlush(); memcpy(px[k], bits, sizeof px[k]); }
    SelectObject(m, old); DeleteObject(b); DeleteDC(m);
    for (i = 0; i < N_TS * N_TS; i++) {
        int a = 255 - ((int)((px[1][i] >> 8) & 255) - (int)((px[0][i] >> 8) & 255)), c, out = 0;
        if (a < 0) a = 0; if (a > 255) a = 255;
        for (c = 0; c < 3; c++) { int v = a ? (int)((px[0][i] >> (c * 8)) & 255) * 255 / a : 0; out |= (v > 255 ? 255 : v) << (c * 8); }
        px[0][i] = out | ((unsigned)a << 24);
    }
    if (((HRESULT (WINAPI*)(void*, UINT, UINT, UINT, DWORD, u32, u32, void**, HANDLE*))VT(dev, 23))(dev, N_TS, N_TS, 1, 0, 21 /* A8R8G8B8 */, 1 /* managed */, &tex, 0) < 0) return 0;
    if (((HRESULT (WINAPI*)(void*, UINT, void*, const RECT*, DWORD))VT(tex, 19))(tex, 0, &lr, 0, 0) >= 0) {
        for (i = 0; i < N_TS; i++) memcpy((char*)lr.bits + i * lr.pitch, px[0] + i * N_TS, N_TS * 4);
        ((HRESULT (WINAPI*)(void*, UINT))VT(tex, 20))(tex, 0);
    }
    return tex;
}
static void n_draw_button(void* dev) {
    struct V { float x, y, z, w, u, v; } q[4]; void* state = 0; void* bb = 0; void* rt = 0; int i, lit = n_down;
    typedef HRESULT (WINAPI* SetRS)(void*, u32, u32);
    SetRS rs = (SetRS)VT(dev, 57);
    typedef HRESULT (WINAPI* SetTSS)(void*, u32, u32, u32);
    SetTSS tss = (SetTSS)VT(dev, 67), samp = (SetTSS)VT(dev, 69);
    if (n_tex_dev != dev) { n_tex[0] = n_texture(dev, 0); n_tex[1] = n_texture(dev, 1); n_tex_dev = dev; }
    if (!n_tex[lit]) return;
    for (i = 0; i < 4; i++) { q[i].x = N_X - N_TS / 2 + (i & 1 ? N_TS : 0) - .5f; q[i].y = N_Y - N_TS / 2 + (i & 2 ? N_TS : 0) - .5f; q[i].z = 0; q[i].w = 1; q[i].u = (float)(i & 1); q[i].v = (float)(i / 2); }
    if (((HRESULT (WINAPI*)(void*, u32, void**))VT(dev, 59))(dev, 1, &state) < 0) return;      /* all states, put back after */
    ((HRESULT (WINAPI*)(void*, UINT, void**))VT(dev, 38))(dev, 0, &rt);
    if (((HRESULT (WINAPI*)(void*, UINT, UINT, int, void**))VT(dev, 18))(dev, 0, 0, 0, &bb) >= 0 && ((HRESULT (WINAPI*)(void*, DWORD, void*))VT(dev, 37))(dev, 0, bb) >= 0 &&
        ((Fn0)VT(dev, 41))(dev) >= 0) {
        ((HRESULT (WINAPI*)(void*, void*))VT(dev, 92))(dev, 0); ((HRESULT (WINAPI*)(void*, void*))VT(dev, 107))(dev, 0);      /* no shaders */
        ((HRESULT (WINAPI*)(void*, DWORD))VT(dev, 89))(dev, 0x104);      /* transformed position, one texture */
        rs(dev, 7, 0); rs(dev, 14, 0); rs(dev, 15, 0); rs(dev, 22, 1); rs(dev, 27, 1); rs(dev, 19, 5); rs(dev, 20, 6); rs(dev, 28, 0); rs(dev, 52, 0); rs(dev, 137, 0); rs(dev, 168, 15); rs(dev, 174, 0); rs(dev, 194, 0);
        tss(dev, 0, 1, 2); tss(dev, 0, 2, 2); tss(dev, 0, 4, 2); tss(dev, 0, 5, 2); tss(dev, 1, 1, 1); tss(dev, 1, 4, 1); tss(dev, 0, 11, 0); tss(dev, 0, 24, 0);
        samp(dev, 0, 1, 3); samp(dev, 0, 2, 3); samp(dev, 0, 5, 2); samp(dev, 0, 6, 2);
        ((HRESULT (WINAPI*)(void*, DWORD, void*))VT(dev, 65))(dev, 0, n_tex[lit]);
        ((HRESULT (WINAPI*)(void*, u32, UINT, const void*, UINT))VT(dev, 83))(dev, 5, 2, q, sizeof q[0]);
        ((Fn0)VT(dev, 42))(dev);
    }
    if (rt) ((HRESULT (WINAPI*)(void*, DWORD, void*))VT(dev, 37))(dev, 0, rt);
    ((Fn0)VT(state, 5))(state);
    n_release(state); n_release(rt); n_release(bb);
}

/* just before the picture is shown */
static void n_present(void* dev) {
    n_dev = dev;
    if (carnet_is_open()) return;
    if (!n_shown()) { n_want = 0; return; }
    if (n_want) { n_want = 0; if (n_capture(dev)) carnet_open(n_host()); return; }
    n_draw_button(dev);
}
/* a pointer message, in game coordinates: 1 = the notebook's button took it */
static int n_pointer(UINT m, int x, int y) {
    int on = (x - N_X) * (x - N_X) + (y - N_Y) * (y - N_Y) <= (N_R + 10) * (N_R + 10);
    if ((m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) && on && n_shown()) { n_down = 1; return 1; }
    if (n_down && m == WM_LBUTTONUP) { n_down = 0; if (on) n_want = 1; return 1; }
    return n_down && m == WM_MOUSEMOVE;
}
/* from the message loop: H */
static void n_key(MSG* msg) {
    if (msg->message == WM_KEYDOWN && msg->wParam == 'H' && !(msg->lParam & 0x40000000) && !carnet_is_open()) {
        n_hwnd = msg->hwnd; if (!n_shown()) return; n_want = 1; msg->message = WM_NULL; }
}
