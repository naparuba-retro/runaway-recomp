/* Touch layer of Runaway 2 (same design as Runaway 1, docs/design-tactile.md), included by native_main_generic.c before native_all.inc.
   RUNAWAY_TOUCH: unset = off (under Wine/Proton: on, a finger arrives as mouse messages), 1 = a touch screen, 2 = the same on a PC (the mouse plays the finger).
   When on, the game draws on two surfaces in memory; every "show the picture" (the flip) stretches the front one onto the real screen (RUNAWAY_SCREEN=WxH,
   else the desktop size) and draws our things on the screen only, so the game never sees them.  Stage 1: a short touch = the usual action, a hold = one label
   per action the object allows, released on a label = that action.  Addresses are those of Runaway2.exe (see docs and runaway2-native-status). */
unsigned __stdcall GetTickCount(void);
void* __stdcall LoadLibraryA(const char*); void* __stdcall GetProcAddress(void*, const char*);
unsigned __stdcall GetEnvironmentVariableA(const char*, char*, unsigned);
int printf(const char*, ...); void* __cdecl memset(void*, int, unsigned); int strlen(const char*); char* strcpy(char*, const char*);

#include "../carnet/carnet.h"
#define RT_U8(a) (*(unsigned char*)(a))
#define RT_U16(a) (*(unsigned short*)(a))
#define RT_S16(a) (*(short*)(a))
#define RT_FRONT (*(int**)0xe15750)
#define RT_BACK (*(int**)0xe15744)
#define RT_DD (*(int**)0xe15748)
#define RT_HWND (*(void**)0x12448ac)
#define RT_ORIGPROC 0x409340            /* the window procedure of the game (original code) */
#define RT_HOLD_MS 220
#define RT_SLOP 28
#define RT_NEAR 40
#define RT_NEAR_TAP 22

static int rt_mode = -1, rt_scale, rt_sw = 1024, rt_sh = 768, rt_inject, rt_wine, rt_attached;
static int* rt_real;
static int rt_down, rt_x, rt_y, rt_x0, rt_y0, rt_travel, rt_labels, rt_hot = -1, rt_zone, rt_n, rt_verb[2], rt_box[2][4], rt_ax, rt_ay, rt_tapzone;
static unsigned rt_t0;
static char rt_text[2][100];
static struct { int step, x, y, verb, zone, tries; unsigned at; } rc;
#define RT_BAG_X 350
#define RT_OPT_X 675
#define RT_BTN_Y 42
#define RT_NOTE_X (rt_crop ? 500 : 975)      /* the hint notebook */
#define RT_NOTE_Y (rt_crop ? 118 : 42)
static int rt_confirm_on, rt_confirm_armed;      /* a yes/no question is on screen */
static int n_shown(void); static void n_open(void); static Carnet* n_host(void);
static int rt_wide_screen;      /* the screen is wider than 4:3 (or RUNAWAY_CROP=1): the picture is cut at the top */
static int rt_crop;      /* the picture is cut at the top (Deck): the game's own bar is gone, our buttons are drawn; otherwise its icons are there and only the touch zones are ours */
static int rt_btn;      /* the button under the finger: 1 the bag, 2 the options */
static struct { int step, x; unsigned at; } rb;      /* a click on a button of the top band being fed: the game shows its bar only to a pointer that rests at the top edge */
static int rt_redraw;
static int rt_eye_n; static unsigned rt_eye_at; static struct { int x, y; } rt_eye_p[32];
static int rt_zone_at(int x, int y);
static void rt_eye(void) {      /* the eye: a ring on every object of the scene for a few seconds */
    static int sx[256], sy[256], n[256]; int x, y, z;
    memset(sx, 0, sizeof sx); memset(sy, 0, sizeof sy); memset(n, 0, sizeof n); rt_eye_n = 0;
    for (y = 0x58; y < 0x2ab; y += 6) for (x = 4; x < 1024; x += 6) { z = rt_zone_at(x, y); if (z) { sx[z] += x; sy[z] += y; n[z]++; } }
    for (z = 1; z < 256 && rt_eye_n < 32; z++) if (n[z] > 3) {
        int bx = sx[z] / n[z], by = sy[z] / n[z], best = 1 << 30;
        for (y = 0x58; y < 0x2ab; y += 6) for (x = 4; x < 1024; x += 6) if (rt_zone_at(x, y) == z) { int d = (x - bx) * (x - bx) + (y - by) * (y - by); if (d < best) { best = d; rt_eye_p[rt_eye_n].x = x; rt_eye_p[rt_eye_n].y = y; } }
        rt_eye_n++;
    }
    rt_eye_at = GetTickCount(); rt_redraw = 1;
}
static int rt_btn_at(int x, int y) {
    if ((x - RT_NOTE_X) * (x - RT_NOTE_X) + (y - RT_NOTE_Y) * (y - RT_NOTE_Y) < 40 * 40 && rt_scale && n_shown()) return 4;
    if (rt_crop) { int d = (x - 660) * (x - 660) + (y - 118) * (y - 118); if (d < 46 * 46) return 3; }
    if (rt_crop) { int d; d = (x - 820) * (x - 820) + (y - 118) * (y - 118); if (d < 46 * 46) return 1; d = (x - 980) * (x - 980) + (y - 118) * (y - 118); return d < 46 * 46 ? 2 : 0; }
    if (y >= 0x54) return 0; if (x > RT_BAG_X - 46 && x < RT_BAG_X + 46) return 1; if (x > RT_OPT_X - 46 && x < RT_OPT_X + 46) return 2; return 0;
}
static unsigned (__stdcall *rt_env)(const char*, char*, unsigned);

static struct {
    void* (__stdcall *font)(int, int, int, int, int, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, const char*);
    void* (__stdcall *select)(void*, void*); int (__stdcall *del)(void*); int (__stdcall *bkmode)(void*, int); unsigned (__stdcall *color)(void*, unsigned);
    int (__stdcall *extentw)(void*, const unsigned short*, int, int*); void* (__stdcall *brush)(unsigned); void* (__stdcall *pen)(int, int, unsigned);
    int (__stdcall *round)(void*, int, int, int, int, int, int); int (__stdcall *move)(void*, int, int, void*); int (__stdcall *line)(void*, int, int);
    int (__stdcall *ellipse)(void*, int, int, int, int); void* (__stdcall *stock)(int); int (__stdcall *textw)(void*, int, int, const unsigned short*, int);
    int (__stdcall *widen)(unsigned, unsigned, const char*, int, unsigned short*, int); int (__stdcall *mapmode)(void*, int);
    int (__stdcall *wext)(void*, int, int, void*); int (__stdcall *vext)(void*, int, int, void*); int (__stdcall *vorg)(void*, int, int, void*); int (__stdcall *worg)(void*, int, int, void*);
    int (__stdcall *setwin)(void*, int, long); long (__stdcall *getwin)(void*, int); int (__stdcall *settimer)(void*, int, unsigned, void*);
    int (__stdcall *setcur)(int, int); int (__stdcall *metric)(int);
} G;

static void rt_init(void) {
    char v[40]; void* k = LoadLibraryA("kernel32.dll"); void* u = LoadLibraryA("user32.dll"); void* g = LoadLibraryA("gdi32.dll"); void* nt = LoadLibraryA("ntdll.dll");
    rt_env = (unsigned (__stdcall *)(const char*, char*, unsigned))GetProcAddress(k, "GetEnvironmentVariableA");
#define G_(f, h, n) *(void**)&G.f = (void*)GetProcAddress(h, n)
    G_(font, g, "CreateFontA"); G_(select, g, "SelectObject"); G_(del, g, "DeleteObject"); G_(bkmode, g, "SetBkMode"); G_(color, g, "SetTextColor");
    G_(extentw, g, "GetTextExtentPoint32W"); G_(brush, g, "CreateSolidBrush"); G_(pen, g, "CreatePen"); G_(round, g, "RoundRect"); G_(move, g, "MoveToEx");
    G_(line, g, "LineTo"); G_(ellipse, g, "Ellipse"); G_(stock, g, "GetStockObject"); G_(textw, g, "TextOutW"); G_(widen, k, "MultiByteToWideChar");
    G_(mapmode, g, "SetMapMode"); G_(wext, g, "SetWindowExtEx"); G_(vext, g, "SetViewportExtEx"); G_(vorg, g, "SetViewportOrgEx"); G_(worg, g, "SetWindowOrgEx");
    G_(setwin, u, "SetWindowLongA"); G_(getwin, u, "GetWindowLongA"); G_(settimer, u, "SetTimer"); G_(setcur, u, "SetCursorPos"); G_(metric, u, "GetSystemMetrics");
#undef G_
    rt_wine = nt && GetProcAddress(nt, "wine_get_version") != 0;
    rt_mode = rt_env("RUNAWAY_TOUCH", v, sizeof v) ? v[0] - '0' : rt_wine ? 1 : 0;
    if (rt_mode > 0) {
        int w = 0, h = 0, i; v[0] = 0;
        if (!rt_env("RUNAWAY_SCREEN", v, sizeof v) || !v[0]) { int sw = G.metric(0), sh = G.metric(1); if (sw >= 640 && sh >= 480) { w = sw; h = sh; } }
        else { for (i = 0; v[i] >= '0' && v[i] <= '9'; i++) w = w * 10 + v[i] - '0'; if (v[i] == 'x') for (i++; v[i] >= '0' && v[i] <= '9'; i++) h = h * 10 + v[i] - '0'; }
        if (w >= 640 && h >= 480) { rt_sw = w; rt_sh = h; rt_scale = 1; }
        { char c[4]; rt_wide_screen = rt_sw * 3 > rt_sh * 4 + 40 || rt_env("RUNAWAY_CROP", c, sizeof c); }
        printf("r2 touch layer on, mode %d, screen %dx%d scale %d\n", rt_mode, rt_sw, rt_sh, rt_scale);
    }
}

#define RT_CUT 84
static void rt_view(int* v) {      /* where the picture lands on the screen: x, y, w, h (when cut at the top, only the rows below the game's bar) */
    int sh = rt_crop ? 768 - RT_CUT : 768, dw, dh;
    if (rt_sw * sh <= rt_sh * 1024) { dw = rt_sw; dh = rt_sw * sh / 1024; } else { dh = rt_sh; dw = rt_sh * 1024 / sh; }
    v[0] = (rt_sw - dw) / 2; v[1] = (rt_sh - dh) / 2; v[2] = dw; v[3] = dh;
}
static void rt_to_game(int* x, int* y) { int v[4], sh = rt_crop ? 768 - RT_CUT : 768; if (!rt_scale) return; rt_view(v); *x = (*x - v[0]) * 1024 / v[2]; *y = (*y - v[1]) * sh / v[3] + (rt_crop ? RT_CUT : 0); if (*x < 0) *x = 0; if (*x > 1023) *x = 1023; if (*y < 0) *y = 0; if (*y > 767) *y = 767; }

/* ---------------------------------------------------------------- the game's picture
   The screen setup is the game's own (original) code: we wrap DirectDraw itself.  rt_boot() puts our DirectDrawCreateEx in the game's import table; the
   objects it returns get some methods of their (shared) vtables replaced.  The calls are told apart by the surface they are for. */
typedef int (__stdcall *rt_pfn)();
static rt_pfn rt_o_create, rt_o_setmode, rt_o_coop, rt_o_flip, rt_o_attached, rt_o_ddcreate;
static int *rt_ffront, *rt_fback;      /* the game's front and back surfaces, in memory, while the screen is scaled */
static int *rt_comp, *rt_ddobj;      /* the picture plus our drawings, put together in memory: the screen gets both at once (else they blink) */
static int rt_patched_dd, rt_patched_surf;
int __stdcall VirtualProtect(void*, unsigned, unsigned, unsigned*);
static void rt_patch(void* obj, int idx, void* fn, rt_pfn* keep) {
    void** vt = *(void***)obj; unsigned old;
    if (vt[idx] == fn) return;
    *keep = (rt_pfn)vt[idx]; VirtualProtect(&vt[idx], 4, 4, &old); vt[idx] = fn; VirtualProtect(&vt[idx], 4, old, &old);
}
static int rt_attach(void);
static int __stdcall rt_w_setmode(int* dd, int w, int h, int bits, int hz, int fl) {
    int hr;
    if (rt_scale) {
        hr = rt_o_setmode(dd, rt_sw, rt_sh, bits, 0, 0);
        if (hr == 0) return 0;
        printf("r2 touch: screen mode %dx%d refused (%08x), staying at 1024x768\n", rt_sw, rt_sh, hr); rt_sw = 1024; rt_sh = 768;
    }
    return rt_o_setmode(dd, w, h, bits, hz, fl);
}
static int __stdcall rt_w_coop(int* dd, void* hwnd, int fl) { int r = rt_o_coop(dd, hwnd, fl); rt_attach(); return r; }
static int rt_w_surface(int* dd, int** out);
static int __stdcall rt_w_flip(int* s, int* target, int flags);
static int __stdcall rt_w_attached(int* s, void* caps, int** out);
static int __stdcall rt_w_create(int* dd, unsigned* desc, int** out, void* outer) {
    int hr;
    if (rt_scale && desc && desc[1] == 0x21 && desc[26] == 0x218) {      /* the game's front surface with its back buffer: the real screen is ours, the game gets two in memory */
        unsigned d[31]; unsigned* dd2;
        if (rt_real) { (**(code**)(*rt_real + 8))(rt_real); rt_real = 0; }      /* the game sets the screen up again */
        if (rt_comp) { (**(code**)(*rt_comp + 8))(rt_comp); rt_comp = 0; }
        rt_ddobj = dd;
        rt_ffront = rt_fback = 0;      /* (the game lets go of its own surfaces itself) */
        memset(d, 0, sizeof d); d[0] = 0x7c; d[1] = 1; d[26] = 0x200;
        hr = rt_o_create(dd, d, &rt_real, 0);
        if (hr) { printf("r2 touch: no screen surface %08x\n", hr); rt_scale = 0; return rt_o_create(dd, desc, out, outer); }
        memset(d, 0, sizeof d); d[0] = 0x7c; if ((**(code**)(*rt_real + 0x58))(rt_real, d) == 0 && d[3] >= 640 && d[2] >= 480) { rt_sw = d[3]; rt_sh = d[2]; }
        memset(d, 0, sizeof d); d[0] = 0x7c; d[1] = 7; d[2] = 768; d[3] = 1024; d[26] = 0x840;
        hr = rt_o_create(dd, d, &rt_ffront, 0); if (hr) return hr;
        hr = rt_o_create(dd, d, &rt_fback, 0); if (hr) return hr;
        *out = rt_ffront; dd2 = 0; (void)dd2;
        if (!rt_patched_surf) { rt_patch(rt_ffront, 11, (void*)rt_w_flip, &rt_o_flip); rt_patch(rt_ffront, 12, (void*)rt_w_attached, &rt_o_attached); rt_patched_surf = 1; }
        printf("r2 touch: screen %dx%d, game surfaces in memory\n", rt_sw, rt_sh);
        return 0;
    }
    hr = rt_o_create(dd, desc, out, outer);
    if (hr == 0 && rt_mode > 0 && !rt_scale && !rt_patched_surf && desc && desc[1] == 0x21) { rt_patch(*out, 11, (void*)rt_w_flip, &rt_o_flip); rt_patched_surf = 1; }
    return hr;
}
static int __stdcall rt_w_attached(int* s, void* caps, int** out) {
    if (rt_scale && s == rt_ffront) { *out = rt_fback; return 0; }
    return rt_o_attached(s, caps, out);
}
void rt_present(void);
static int __stdcall rt_w_flip(int* s, int* target, int flags) {      /* the game's "show the back buffer" */
    int hr;
    if (!rt_scale || s != rt_ffront) return rt_o_flip(s, target, flags);
    hr = (**(code**)(*rt_ffront + 0x14))(rt_ffront, 0, rt_fback, 0, 0x01000000, 0);
    rt_present(); return hr;
}
static int __stdcall rt_w_ddcreate(void* guid, int** out, void* iid, void* outer) {
    int hr = rt_o_ddcreate(guid, out, iid, outer);
    if (hr == 0 && out && *out && !rt_patched_dd) {
        rt_patch(*out, 6, (void*)rt_w_create, &rt_o_create); rt_patch(*out, 21, (void*)rt_w_setmode, &rt_o_setmode); rt_patch(*out, 20, (void*)rt_w_coop, &rt_o_coop);
        rt_patched_dd = 1; printf("r2 touch: DirectDraw wrapped\n");
    }
    return hr;
}
void* _ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)
static unsigned rt_video_at, rt_skip_shown; static int rt_vdown;
static rt_pfn rt_o_bink;
static int __stdcall rt_w_bink(void* b) {      /* a frame of a cinematic: the two loops that play them, in the game's own code (other videos are animations of a scene) */
    unsigned ra;
#ifdef RT_LIFTED      /* translated code: the runtime keeps the address of the call that left it */
    extern unsigned lift_site; ra = lift_site;
#else
    ra = (unsigned)_ReturnAddress();
#endif
    if (ra >= 0x442ea0 && ra < 0x443410) rt_video_at = GetTickCount();
    return ((int (__stdcall *)(void*))rt_o_bink)(b);
}
static int rt_video_on(void) { return rt_video_at && GetTickCount() - rt_video_at < 400; }
int rt_setcursor(int x, int y);
static int __stdcall rt_w_setcursor(int x, int y) { return rt_setcursor(x, y); }
void rt_boot(void) {      /* before the game starts: its import of DirectDrawCreateEx becomes ours */
    void* dd; unsigned* p; unsigned a; unsigned old;
    if (rt_mode < 0) rt_init();
    if (rt_mode <= 0) return;
    dd = LoadLibraryA("ddraw.dll"); a = (unsigned)GetProcAddress(dd, "DirectDrawCreateEx");
    rt_o_ddcreate = (rt_pfn)a;
    for (p = (unsigned*)0x401000; p < (unsigned*)0x1280000; p++) if (*p == a) { VirtualProtect(p, 4, 4, &old); *p = (unsigned)rt_w_ddcreate; printf("r2 touch: import at %p\n", p); }
    { unsigned b = (unsigned)GetProcAddress(LoadLibraryA("binkw32.dll"), "_BinkDoFrame@4"); rt_o_bink = (rt_pfn)b;
      if (b) for (p = (unsigned*)0x401000; p < (unsigned*)0x1280000; p++) if (*p == b) { VirtualProtect(p, 4, 4, &old); *p = (unsigned)rt_w_bink; printf("r2 touch: video import at %p\n", p); } }
#ifdef RT_LIFTED
    { unsigned c = (unsigned)GetProcAddress(LoadLibraryA("user32.dll"), "SetCursorPos");
      for (p = (unsigned*)0x5cb000; p < (unsigned*)0x609000; p++) if (*p == c) { VirtualProtect(p, 4, 4, &old); *p = (unsigned)rt_w_setcursor; printf("r2 touch: pointer import at %p\n", p); } }
#endif
}
int rt_setcursor(int x, int y) {      /* the game moves the pointer (game coordinates) */
    extern int native_no_pause; int v[4];
    if (rt_mode < 0) rt_init();
    if (native_no_pause) return 1;
    if (rt_scale) { int sh = rt_crop ? 768 - RT_CUT : 768; rt_view(v); x = v[0] + x * v[2] / 1024; y = v[1] + (y - (rt_crop ? RT_CUT : 0)) * v[3] / sh; }
    return G.setcur(x, y);
}

/* ---------------------------------------------------------------- the zone under a point */
static int rt_zone_at(int x, int y) {      /* as the game finds it (FUN_00435760) */
    unsigned char* map = *(unsigned char**)0x160ff64; int w = RT_U16(0x12448b0);
    if (!map || y < 0x54 || y > 0x2ab || x < 0 || x > 1023) return 0;
    return ((unsigned char*)0x16116a0)[map[(short)(RT_S16(0xf3a764) + x) + (RT_S16(0x12b3132) + y - 0x54) * w]];
}
static void rt_snap(int* px, int* py, int reach) {      /* a point on nothing goes to the nearest object within reach */
    static const signed char dir[16][2] = { {16,0}, {0,16}, {-16,0}, {0,-16}, {11,11}, {-11,11}, {-11,-11}, {11,-11}, {15,6}, {6,15}, {-6,15}, {-15,6}, {-15,-6}, {-6,-15}, {6,-15}, {15,-6} };
    int r, i, x, y;
    if (rt_zone_at(*px, *py)) return;
    for (r = 4; r <= reach; r += 4) for (i = 0; i < 16; i++) { x = *px + dir[i][0] * r / 16; y = *py + dir[i][1] * r / 16; if (rt_zone_at(x, y)) { *px = x; *py = y; return; } }
}
static int rt_chapters(void) { return RT_U16(0xfdb7b6) == 6000; }      /* the chapter choice: no icons over its pictures */
static int rt_scene_on(void) { return RT_U8(0x160ff80) && !RT_U8(0xf92834) && !RT_U8(0xfdb7d8); }      /* (0xfdb7d8: the options, load and save screens are up) */

/* ---------------------------------------------------------------- feeding the game */
static void rt_send(unsigned msg, unsigned wp, int x, int y) {
    rt_inject++; ((int (__stdcall *)(void*, unsigned, unsigned, unsigned))RT_ORIGPROC)(RT_HWND, msg, wp, (y << 16) | (x & 0xffff)); rt_inject--;
}
static void rt_start_click(int x, int y, int verb, int zone) { printf("r2 touch: click %d,%d verb %d zone %d\n", x, y, verb, zone); rc.step = 1; rc.x = x; rc.y = y; rc.verb = verb; rc.zone = zone; rc.tries = 0; rc.at = GetTickCount(); rt_send(0x200, 0, x, y); }
static void rt_click_step(void) {
    unsigned now = GetTickCount();
    switch (rc.step) {
    case 1: if ((RT_U8(0x1525bf8) == rc.zone && now - rc.at >= 80) || now - rc.at >= (rc.zone ? 500 : 150)) { rc.step = 2; rc.at = now; } break;      /* the game has looked at the spot */
    case 2:
        if (rc.verb > 0 && !RT_U8(0x147e1e0) && RT_U8(0xfd8d48) != rc.verb && rc.tries < 4) { rt_send(0x204, 2, rc.x, rc.y); rt_send(0x205, 0, rc.x, rc.y); rc.tries++; rc.step = 3; rc.at = now; }
        else { rt_send(0x201, 1, rc.x, rc.y); rc.step = 4; rc.at = now; }
        break;
    case 3: if (now - rc.at >= 150) rc.step = 2; break;      /* the right button changes the action: let the game take it */
    case 4: if (now - rc.at >= 70) { rt_send(0x202, 0, rc.x, rc.y); rc.step = 0; } break;
    }
}

static void rt_btn_step(void) {
    unsigned now = GetTickCount();
    switch (rb.step) {
    case 1: if (now - rb.at >= 700) { rt_send(0x200, 0, rb.x, RT_BTN_Y - 2); rb.step = 2; rb.at = now; } break;
    case 2: if (now - rb.at >= 400) { rt_send(0x201, 1, rb.x, RT_BTN_Y - 2); rb.step = 3; rb.at = now; } break;
    case 3: if (now - rb.at >= 80) { rt_send(0x202, 0, rb.x, RT_BTN_Y - 2); rb.step = 0; } break;
    }
}
static void rt_btn_click(int n) { rb.x = n == 1 ? RT_BAG_X : RT_OPT_X; rb.step = 1; rb.at = GetTickCount(); rt_send(0x200, 0, 512, 5); }

/* ---------------------------------------------------------------- conversations: the game offers lines at the bottom (rows of 28 px from y 684, or 600 over the picture) */
static int rt_wide(const char* src, unsigned short* out, int max);
static int rt_dbig, rt_dn, rt_dhot = -1, rt_dstep, rt_drow, rt_dy, rt_dd, rt_dtravel, rt_dfirst, rt_dpx, rt_dpy; static unsigned rt_dt;
static struct { int row; char text[200]; int y0, y1; } rt_dc[8];
static int rt_dlg_on(void) { int n = RT_U8(0x1611cb2); return n > 0 && n <= 12 && RT_U8(0x160ff80) && !RT_U8(0x16076d8) && !RT_U8(0xfdb7d8); }
static int rt_dlg_base(void) { return *(unsigned*)0x160e38c == 0 ? 0x2ac : 600; }
static void rt_dlg_make(void) {
    int r, n = RT_U8(0x1611cb2), i, last = -1; rt_dn = 0;
    for (r = 0; r < n && rt_dn < 8; r++) {
        int ch = RT_U8(0x160e390 + r); const char* src = (const char*)(0x1570b40 + r * 0x82); char* d; int k, len;
        if (ch != last) { rt_dc[rt_dn].row = r; rt_dc[rt_dn].text[0] = 0; rt_dn++; last = ch; }
        d = rt_dc[rt_dn - 1].text; len = (int)strlen(d); if (len && len < 190) d[len++] = ' ';
        for (k = 0; src[k] && len < 198; k++) d[len++] = src[k] == '#' ? ' ' : src[k];
        d[len] = 0;
    }
    { int h = 64, gap = 10, y = 746 - rt_dn * (h + gap); for (i = 0; i < rt_dn; i++) { rt_dc[i].y0 = y + i * (h + gap); rt_dc[i].y1 = rt_dc[i].y0 + h; } }
}
static int rt_dlg_hit(int y) { int i; for (i = 0; i < rt_dn; i++) if (y >= rt_dc[i].y0 - 5 && y < rt_dc[i].y1 + 5) return i; return -1; }
static void rt_dlg_choose(int i) { rt_drow = rt_dc[i].row; rt_dy = rt_dlg_base() + rt_drow * 28 + 14; rt_send(0x200, 0, 300, rt_dy); rt_dt = GetTickCount(); rt_dstep = 1; }
static void rt_dlg_step(void) {
    unsigned now = GetTickCount();
    if (rt_dstep == 1 && (RT_U8(0x135e65a) == rt_drow || now - rt_dt > 700)) { rt_send(0x201, 1, 300, rt_dy); rt_dt = now; rt_dstep = 2; }
    else if (rt_dstep == 2 && now - rt_dt > 60) { rt_send(0x202, 0, 300, rt_dy); rt_dstep = 0; rt_dbig = 0; rt_dhot = -1; rt_redraw = 1; }
    if (rt_dbig && !rt_dlg_on() && !rt_dstep) { rt_dbig = 0; rt_dhot = -1; rt_redraw = 1; }
}
static int rt_dlg_filter(unsigned msg, unsigned wp, int x, int y) {
    if (rt_dstep) return 1;
    if (msg == 0x200 && !(wp & 1)) { if (rt_dbig && rt_mode == 2) { rt_x = x; rt_y = y; rt_dhot = rt_dlg_hit(y); rt_redraw = 1; } return rt_dbig; }
    if (msg == 0x201) {
        rt_dd = 1; rt_dpx = x; rt_dpy = y; rt_dtravel = 0; rt_dfirst = 0;
        if (!rt_dbig) { if (y >= rt_dlg_base() - 6) { rt_dbig = 1; rt_dfirst = 1; rt_dlg_make(); rt_dhot = -1; rt_redraw = 1; } }
        else { int h = rt_dlg_hit(y); if (h < 0) { rt_dbig = 0; rt_dd = 0; } rt_dhot = h; rt_redraw = 1; }
        return 1;
    }
    if (msg == 0x200) { if (rt_dd) { if ((x - rt_dpx) * (x - rt_dpx) + (y - rt_dpy) * (y - rt_dpy) > RT_SLOP * RT_SLOP) rt_dtravel = 1; if (rt_dbig) { rt_dhot = rt_dlg_hit(y); rt_redraw = 1; } } return 1; }
    if (msg == 0x202) {
        int h = rt_dlg_hit(y);
        if (rt_dd && rt_dbig && h >= 0 && (!rt_dfirst || rt_dtravel)) rt_dlg_choose(h); else if (rt_dd && rt_dbig && rt_dfirst && rt_dtravel) { rt_dbig = 0; rt_redraw = 1; }
        rt_dd = 0; rt_dhot = -1; rt_redraw = 1; return 1;
    }
    return 1;
}

/* ---------------------------------------------------------------- labels */
static void rt_make_labels(void) {
    static const int pairs[4][2] = { {0, 0}, {1, 2}, {1, 3}, {2, 3} };
    static const char* const words[5] = { "", "REGARDER", "PRENDRE", "PARLER", "ALLER" };
    int type = ((unsigned char*)0x1115d40)[rt_zone], def = ((unsigned char*)0x108d100)[rt_zone], i, k;
    rt_n = 0;
    if (type >= 1 && type <= 3) { rt_verb[0] = pairs[type][0]; rt_verb[1] = pairs[type][1]; rt_n = 2; if (rt_verb[1] == def) { rt_verb[1] = rt_verb[0]; rt_verb[0] = def; } }
    else if (def >= 1 && def <= 4) { rt_verb[0] = def; rt_n = 1; }
    for (i = 0; i < rt_n; i++) {
        const char* s = (const char*)(0x130c920 + rt_zone * 0x1f9 + 0x65 * rt_verb[i]); const char* name = (const char*)(0x147a080 + rt_zone * 0x65); int m = 0;
        for (k = 0; k < 100 && s[k] && m < 96; k++) {
            if (s[k] == '%') { int j; for (j = 0; name[j] && m < 96; j++) rt_text[i][m++] = name[j]; }
            else rt_text[i][m++] = s[k] == '#' ? ' ' : s[k];
        }
        if (!m) { const char* w = words[rt_verb[i]]; while (*w) rt_text[i][m++] = *w++; if (name[0]) { rt_text[i][m++] = ' '; for (k = 0; name[k] && m < 96; k++) rt_text[i][m++] = name[k]; } }
        while (m && rt_text[i][m - 1] == ' ') m--;
        rt_text[i][m] = 0; rt_box[i][0] = rt_box[i][1] = rt_box[i][2] = rt_box[i][3] = 0;
    }
}
static int rt_on_label(int x, int y) { int i; for (i = 0; i < rt_n; i++) if (x >= rt_box[i][0] - 12 && x < rt_box[i][2] + 12 && y >= rt_box[i][1] - 12 && y < rt_box[i][3] + 12) return i; return -1; }

/* ---------------------------------------------------------------- drawing (on the real screen only) */
static int rt_wide(const char* src, unsigned short* out, int max) {
    char tmp[220]; int k = 0, n, i;
    while (src[k] && k < 210) { unsigned char c = src[k]; tmp[k] = c == '#' ? ' ' : c; k++; }
    n = G.widen(850, 0, tmp, k, out, max - 1); for (i = 0; i < n; i++) { (void)i; } out[n] = 0; return n;
}
static void rt_draw(void* dc) {
    void *font, *dark, *hot, *edge, *thin, *oldf; int i, w[2], x[2], y[2]; unsigned short wt[2][100]; int len[2];
    font = G.font(-26, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Arial"); dark = G.brush(0x00080c12); hot = G.brush(0x005ad2ff); edge = G.pen(0, 2, 0x00ffffff); thin = G.pen(0, 3, 0x00ffffff);
    oldf = G.select(dc, font); G.bkmode(dc, 1);
    if (rt_labels) {
        for (i = 0; i < rt_n; i++) { int sz[2] = { 0, 0 }; len[i] = rt_wide(rt_text[i], wt[i], 100); G.extentw(dc, wt[i], len[i], sz); w[i] = sz[0] + 44; }
        y[0] = y[1] = rt_ay - 150 >= 0x54 + 8 ? rt_ay - 150 : rt_ay + 90;
        x[0] = rt_n == 1 ? rt_ax - w[0] / 2 : rt_ax - 18 - w[0]; x[1] = rt_ax + 18;
        for (i = 0; i < rt_n; i++) { if (x[i] + w[i] > 1016) x[i] = 1016 - w[i]; if (x[i] < 8) x[i] = 8; }
        if (rt_n == 2 && x[0] + w[0] + 12 > x[1]) y[1] += y[0] < rt_ay ? -72 : 72;
        if (rt_n == 2 && y[1] < 0x54 + 8) y[1] = y[0] + 72;
        for (i = 0; i < rt_n; i++) { rt_box[i][0] = x[i]; rt_box[i][1] = y[i]; rt_box[i][2] = x[i] + w[i]; rt_box[i][3] = y[i] + 60; }
        G.select(dc, thin);
        for (i = 0; i < rt_n; i++) { G.move(dc, rt_ax, rt_ay, 0); G.line(dc, x[i] + w[i] / 2, y[i] < rt_ay ? y[i] + 60 : y[i]); }
        G.select(dc, hot); G.ellipse(dc, rt_ax - 7, rt_ay - 7, rt_ax + 7, rt_ay + 7); G.select(dc, edge);
        for (i = 0; i < rt_n; i++) {
            G.select(dc, i == rt_hot ? hot : dark); G.round(dc, x[i], y[i], x[i] + w[i], y[i] + 60, 56, 56);
            G.color(dc, i == rt_hot ? 0x00061220 : 0x00ebf8ff); G.textw(dc, x[i] + 22, y[i] + 17, wt[i], len[i]);
        }
    }
    if (rt_eye_n && GetTickCount() - rt_eye_at < 4000 && rt_scene_on()) {
        G.select(dc, hot); for (i = 0; i < rt_eye_n; i++) G.ellipse(dc, rt_eye_p[i].x - 9, rt_eye_p[i].y - 9, rt_eye_p[i].x + 9, rt_eye_p[i].y + 9);
        G.select(dc, G.stock(5)); G.select(dc, thin); for (i = 0; i < rt_eye_n; i++) G.ellipse(dc, rt_eye_p[i].x - 22, rt_eye_p[i].y - 22, rt_eye_p[i].x + 22, rt_eye_p[i].y + 22);
    }
    if (rt_dbig && rt_dlg_on()) {
        void *serif = G.font(-27, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Palatino Linotype"), *oldserif = G.select(dc, serif), *plate = G.brush(0x00122a3a), *lit = G.brush(0x0050a0d8), *gold = G.pen(0, 3, 0x0064a0c8), *fine = G.pen(0, 1, 0x00467aa0);
        for (i = 0; i < rt_dn; i++) {
            unsigned short tx[220]; int dl = rt_wide(rt_dc[i].text, tx, 220), sz[2] = { 0, 0 }, y0 = rt_dc[i].y0;
            while (dl > 1) { G.extentw(dc, tx, dl, sz); if (sz[0] <= 920) break; dl--; }
            G.select(dc, i == rt_dhot ? lit : plate); G.select(dc, gold); G.round(dc, 24, y0, 1000, y0 + 64, 18, 18);
            G.select(dc, G.stock(5)); G.select(dc, fine); G.round(dc, 29, y0 + 5, 995, y0 + 59, 10, 10);
            G.color(dc, i == rt_dhot ? 0x00122a3a : 0x00d8f0fa); G.textw(dc, 44, y0 + 16, tx, dl);
        }
        G.select(dc, oldserif); G.select(dc, edge); G.del(serif); G.del(plate); G.del(lit); G.del(gold); G.del(fine);
    }
    if (rt_scene_on() && rt_crop && !rt_chapters()) {
        int b, cx, k, by;
        for (b = 1; b <= 3; b++) {
            cx = b == 1 ? 820 : b == 2 ? 980 : 660; by = 118;
            G.select(dc, rt_btn == b && rt_down == 3 ? hot : dark); G.select(dc, edge); G.ellipse(dc, cx - 30, by - 30, cx + 30, by + 30);
            G.select(dc, G.stock(5)); G.select(dc, thin);
            if (b == 1) { G.ellipse(dc, cx - 14, by - 6, cx + 14, by + 18); G.move(dc, cx - 6, by - 6, 0); G.line(dc, cx - 8, by - 16); G.move(dc, cx + 6, by - 6, 0); G.line(dc, cx + 8, by - 16); }
            else if (b == 3) { G.ellipse(dc, cx - 18, by - 9, cx + 18, by + 9); G.ellipse(dc, cx - 6, by - 6, cx + 6, by + 6); }
            else for (k = -1; k <= 1; k++) { G.move(dc, cx - 14, by + k * 9, 0); G.line(dc, cx + 14, by + k * 9); }
        }
    }
    if (rt_video_on() && rt_skip_shown && GetTickCount() - rt_skip_shown < 4000) {
        unsigned short t[8]; int tl = rt_wide("PASSER", t, 8);
        G.select(dc, dark); G.select(dc, edge); G.round(dc, 850, 690, 1006, 750, 56, 56); G.color(dc, 0x00ebf8ff); G.textw(dc, 876, 707, t, tl);
    }
    if (rt_mode == 2 && rt_down) { G.select(dc, G.stock(5)); G.select(dc, thin); G.ellipse(dc, rt_x - 34, rt_y - 34, rt_x + 34, rt_y + 34); }
    if (rt_scale && n_shown()) carnet_icon(dc, RT_NOTE_X, RT_NOTE_Y, 30, rt_btn == 4 && rt_down == 3);
    G.select(dc, oldf); G.del(font); G.del(dark); G.del(hot); G.del(edge); G.del(thin);
}
void rt_present(void) {      /* the game's front surface (in memory) onto the real screen, then our drawings on the screen */
    static int cleared; int v[4], rs[4], rd[4], hr; int* front = RT_FRONT; void* dc = 0;
    if (!rt_scale || !rt_real || !front) return;
    { static int want = -1; int c = rt_wide_screen && rt_scene_on() && !rt_video_on(); if (c != rt_crop) { rt_crop = c; cleared = 0; } (void)want; }
    { unsigned dsc[31]; memset(dsc, 0, sizeof dsc); dsc[0] = 0x7c; if ((**(code**)(*rt_real + 0x58))(rt_real, dsc) == 0 && dsc[3] >= 640 && dsc[2] >= 480) { if ((int)dsc[3] != rt_sw || (int)dsc[2] != rt_sh) cleared = 0; rt_sw = dsc[3]; rt_sh = dsc[2]; } }
    rt_view(v); rs[0] = 0; rs[1] = rt_crop ? RT_CUT : 0; rs[2] = 1024; rs[3] = 768; rd[0] = v[0]; rd[1] = v[1]; rd[2] = v[0] + v[2]; rd[3] = v[1] + v[3];
    if (!cleared) { unsigned fx[25]; memset(fx, 0, sizeof fx); fx[0] = 100; (**(code**)(*rt_real + 0x14))(rt_real, 0, 0, 0, 0x01000400, fx); cleared = 1; }
    rt_redraw = 0;
    if (!carnet_is_open() && (n_shown() || rt_labels || (rt_video_on() && rt_skip_shown) || (rt_eye_n && GetTickCount() - rt_eye_at < 4400) || (rt_dbig && rt_dlg_on()) || (rt_scene_on() && rt_crop) || (rt_mode == 2 && rt_down))) {
        if (!rt_comp) { unsigned d[31]; memset(d, 0, sizeof d); d[0] = 0x7c; d[1] = 7; d[2] = 768; d[3] = 1024; d[26] = 0x840; if (rt_o_create(rt_ddobj, d, &rt_comp, 0)) rt_comp = 0; }
        if (rt_comp && (**(code**)(*rt_comp + 0x14))(rt_comp, 0, front, 0, 0x01000000, 0) == 0 && (**(code**)(*rt_comp + 0x44))(rt_comp, &dc) == 0) {
            rt_draw(dc); (**(code**)(*rt_comp + 0x68))(rt_comp, dc); front = rt_comp;
        }
    }
    hr = (**(code**)(*rt_real + 0x14))(rt_real, rd, front, rs, 0x01000000, 0);
    if (hr == (int)0x887601c2) (**(code**)(*rt_real + 0x6c))(rt_real);
}
/* ---------------------------------------------------------------- the finger */
void rt_confirm_set(int on) { rt_confirm_on = on; rt_confirm_armed = 0; if (on) printf("r2 touch: confirmation asked\n"); }
static int rt_filter(unsigned msg, unsigned wp, int x, int y) {      /* 1 = ours, the game does not see it */
    if (carnet_is_open()) return msg >= 0x200 && msg <= 0x209;
    if (msg < 0x200 || msg > 0x203) return 0;
    if (rt_confirm_on) {      /* a touch on OUI answers yes, anywhere else no (the game wants the O or N key); the touch that opened the question does not count */
        if (msg == 0x201 || msg == 0x203) rt_confirm_armed = 1;
        if (msg == 0x202 && rt_confirm_armed) {
            int yes = y >= 0x2ab && x >= 505 && x < 570;      /* the question is written in the bottom band */
            rt_confirm_armed = 0; rt_send(0x102, yes ? 'o' : 'n', 0, 0); printf("r2 touch: answered %s (%d,%d)\n", yes ? "yes" : "no", x, y);
        }
        return msg != 0x200 || (wp & 1);
    }
    if (rt_video_on() && !(msg == 0x200 && !(wp & 1))) {      /* a cinematic: a first touch shows PASSER, a touch on it skips */
        if (msg == 0x201) rt_vdown = 1;
        if (msg == 0x202 && rt_vdown) {
            rt_vdown = 0; rt_redraw = 1;
            if (rt_skip_shown && GetTickCount() - rt_skip_shown < 4000 && x >= 840 && y >= 670) { rt_send(0x100, 27, 0, 0); rt_send(0x101, 27, 0, 0); rt_skip_shown = 0; printf("r2 touch: video skipped\n"); }
            else rt_skip_shown = GetTickCount();
        }
        return 1;
    }
    if (rt_dlg_on() || rt_dstep) return rt_dlg_filter(msg, wp, x, y);
    if (rc.step) return msg != 0x200 || (wp & 1);
    if (rb.step) return msg != 0x200 || (wp & 1);
    if (msg == 0x201 || msg == 0x203) {
        if (!rt_scene_on()) return 0;
        { int b = rt_btn_at(x, y); if (b && rt_chapters() && b != 2) b = 0; if (b) { rt_btn = b; rt_down = 3; rt_x = x; rt_y = y; rt_redraw = 1; return 1; } }
        if (y < 0x54) return 0;
        if (y > 0x2ab) { rt_down = 4; rt_x = rt_x0 = x; rt_y = rt_y0 = y; rt_travel = 0; return 1; }      /* the bottom band (the lines of a conversation): a touch is a click there */
        rt_down = 1; rt_x = rt_x0 = x; rt_y = rt_y0 = y; rt_travel = 0; rt_labels = 0; rt_hot = -1; rt_t0 = GetTickCount(); rt_redraw = 1; return 1;
    }
    if (!rt_down) return 0;
    if (msg == 0x200) {
        if (!(wp & 1)) return 0;
        rt_x = x; rt_y = y;
        if ((x - rt_x0) * (x - rt_x0) + (y - rt_y0) * (y - rt_y0) > RT_SLOP * RT_SLOP) rt_travel = 1;
        if (rt_labels) { int h = rt_on_label(x, y); if (h != rt_hot) { rt_hot = h; rt_redraw = 1; } }
        return 1;
    }
    /* 0x202: the finger leaves */
    if (rt_down == 3) { int b = rt_btn_at(x, y); rt_down = 0; rt_redraw = 1; if (b && b == rt_btn) { if (b == 4) n_open(); else if (b == 3) rt_eye(); else rt_btn_click(b); } rt_btn = 0; return 1; }
    if (rt_down == 4) { rt_down = 0; rt_start_click(rt_x0, rt_y0, 0, 0); return 1; }
    rt_down = 0; rt_redraw = 1; printf("r2 touch: release, labels %d travel %d\n", rt_labels, rt_travel);
    if (rt_labels) {
        int h = rt_on_label(x, y); rt_labels = 0; rt_hot = -1;
        if (h >= 0) rt_start_click(rt_ax, rt_ay, rt_verb[h], rt_zone);
    } else if (!rt_travel) {
        int cx = x, cy = y, z, def; rt_snap(&cx, &cy, RT_NEAR_TAP); z = rt_zone_at(cx, cy); def = z ? RT_U8(0x108d100 + z) : 0;
        (void)def; rt_start_click(cx, cy, 0, z);      /* the game's own choice of action for what the pointer is on */
    }
    return 1;
}
#include "carnet_r2.inc"
static void rt_tick(void) {
    unsigned now = GetTickCount();
    if (rc.step) rt_click_step();
    if (rb.step) rt_btn_step();
    rt_dlg_step();
    if (rt_down && !rt_labels && !rt_travel && now - rt_t0 >= RT_HOLD_MS && rt_scene_on() && !RT_U8(0x147e1e0)) {
        int x = rt_x, y = rt_y; rt_snap(&x, &y, RT_NEAR); rt_zone = rt_zone_at(x, y);
        if (rt_zone) { rt_make_labels(); if (rt_n) { rt_labels = 1; rt_hot = -1; rt_ax = x; rt_ay = y; rt_redraw = 1; } }
    }
    { static unsigned last; if (rt_redraw || now - last >= 33) { last = now; rt_present(); } }      /* the game also draws on the front surface itself: show it often */
}
static int rt_attach(void) {
    static void* done; void* h = RT_HWND;
    if (rt_mode <= 0 || !h || done == h) return 0;
    extern int __stdcall rt_wndproc(void*, unsigned, unsigned, unsigned);
    G.setwin(h, -4, (long)rt_wndproc); G.settimer(h, 0x7154, 16, 0); done = h; printf("r2 touch: window hooked\n"); return 1;
}
int __stdcall rt_wndproc(void* h, unsigned msg, unsigned wp, unsigned lp) {
    if (rt_mode > 0 && !rt_inject) {
        if (msg == 0x113 && wp == 0x7154) { rt_tick(); return 0; }
        if (rt_carnet_key(msg, wp, lp)) return 0;      /* H: the hint notebook */
        if (msg >= 0x200 && msg <= 0x209) {
            int x = (short)(lp & 0xffff), y = (short)(lp >> 16); rt_to_game(&x, &y);
            if (rt_filter(msg, wp, x, y)) return 0;
            lp = (y << 16) | (x & 0xffff);
        }
    }
    return ((int (__stdcall *)(void*, unsigned, unsigned, unsigned))RT_ORIGPROC)(h, msg, wp, lp);
}
