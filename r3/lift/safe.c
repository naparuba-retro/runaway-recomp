/* What keeps the translated Runaway 3 inside its own box, installed before the game's first instruction:
     always          saves and profile go to <loader>\userdata (or RUNAWAY_USERDATA), never to Documents; Direct3D is always windowed (no exclusive mode)
     RUNAWAY_HIDDEN  window off screen and never activated, pointer / focus / display-mode calls disabled, message boxes logged instead of shown, sound muted
   The game only knows the mouse through its window messages, so a test drives it with posted messages while the user keeps mouse, keyboard and screen. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <stdio.h>
#include <stdlib.h>
#include "lift.h"
#include "gesture.h"
#include "french.h"

static const GUID r3_enumerator = {0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const GUID r3_ienumerator = {0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const GUID r3_isessions = {0xbfa971f1,0x4d5e,0x40bb,{0x93,0x5e,0x96,0x70,0x39,0xbf,0xbe,0xe4}};

typedef struct { u32 slot; const char* name; } Imp;
extern const Imp lift_imports[]; extern const int lift_import_count;

static int hidden;
static void die(const char* why) { printf("safe: %s: the game is not started\n", why); ExitProcess(5); }

static void put_ptr(void* at, void* v) { DWORD old; VirtualProtect(at, 4, PAGE_READWRITE, &old); *(void**)at = v; VirtualProtect(at, 4, old, &old); }
/* replace an entry of the game's import table; returns the function it held */
static void* import_hook(const char* name, void* fn) {
    int i; void* was;
    for (i = 0; i < lift_import_count; i++) if (!lstrcmpA(lift_imports[i].name, name)) { was = *(void**)lift_imports[i].slot; put_ptr((void*)lift_imports[i].slot, fn); return was; }
    die(name); return 0;
}

/* ------------------------------------------------------------ saves */
static char userdata[MAX_PATH];
static BOOL WINAPI my_folder(HWND h, LPSTR out, int csidl, BOOL create) {
    CreateDirectoryA(userdata, 0); lstrcpyA(out, userdata); printf("safe: special folder %x -> %s\n", csidl, out); return TRUE;
}

/* ------------------------------------------------------------ screen and touch
   By default a borderless window over the whole screen, the 16:9 picture centred between black bars (the game asks for a popup window of "default" size,
   which is 0x0: the original then went to an exclusive screen, which we do not).  RUNAWAY_SCREEN=WxH: that size instead.
   RUNAWAY_TOUCH=1     the pointer is a finger (gesture.h); on by itself under Wine (Steam Deck), RUNAWAY_TOUCH=0 to refuse */
static int screen_w, screen_h, touch;
static Box box = { 0, 0, GAME_W, GAME_H };      /* the game window inside the screen; pointer positions arrive relative to it */
static Gesture gest;
static HWND game_window;
/* what reaches the game's window procedure: coordinates in the game's 1280x720, and in touch mode the gestures instead of the raw buttons */
static void send_due(WNDPROC orig, HWND h) {
    static const UINT msg[] = { 0, WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_RBUTTONDOWN, WM_RBUTTONUP };
    static int left;
    Out o;
    while (gesture_next(&gest, GetTickCount(), &o)) {
        WPARAM w;
        if (o.what == G_LDOWN) left = 1; else if (o.what == G_LUP) left = 0;
        w = o.what == G_RDOWN ? MK_RBUTTON : left ? MK_LBUTTON : 0;
        CallWindowProcA(orig, h, msg[o.what], w, MAKELPARAM(o.x, o.y));
    }
}
#include "carnet_r3.h"
static int pointer(WNDPROC orig, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT* res) {
    int x, y;
    if (m >= WM_MOUSEFIRST && m <= WM_RBUTTONDBLCLK) {
        RECT r; n_hwnd = h; GetClientRect(h, &r);
        if (r.right > 0 && r.bottom > 0 && n_pointer(m, (short)LOWORD(l) * GAME_W / r.right, (short)HIWORD(l) * GAME_H / r.bottom)) { *res = 0; return 1; }
    }
    if (touch && m == WM_TIMER && w == 0x7275) { send_due(orig, h); *res = 0; return 1; }
    if (m < WM_MOUSEFIRST || m > WM_RBUTTONDBLCLK || (!screen_w && !touch)) return 0;
    { Box client = { 0, 0, box.w, box.h }; to_game(client, (short)LOWORD(l), (short)HIWORD(l), &x, &y); }
    *res = 0;
    if (!touch) { *res = CallWindowProcA(orig, h, m, w, MAKELPARAM(x, y)); return 1; }
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) { finger_down(&gest, x, y, GetTickCount()); SetCapture(h); }
    else if (m == WM_LBUTTONUP) { finger_up(&gest, x, y, GetTickCount()); ReleaseCapture(); }
    else if (m == WM_MOUSEMOVE) finger_move(&gest, x, y, GetTickCount());
    else return 0;      /* a real right button (mouse) still passes */
    SetTimer(h, 0x7275, 10, 0);
    send_due(orig, h);
    return 1;
}
static void screen_boot(void) {
    char v[32]; int w = 0, h = 0;
    if (GetEnvironmentVariableA("RUNAWAY_TOUCH", v, sizeof v)) touch = v[0] != '0';
    else touch = !hidden && GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") != 0;
    if (!(GetEnvironmentVariableA("RUNAWAY_SCREEN", v, sizeof v) && sscanf(v, "%dx%d", &w, &h) == 2 && w > 0 && h > 0)) {
        if (hidden) return;
        SetProcessDPIAware();      /* real pixels: Windows must not scale the window a second time */
        w = GetSystemMetrics(SM_CXSCREEN); h = GetSystemMetrics(SM_CYSCREEN);
    }
    screen_w = w; screen_h = h; box = letterbox(w, h);
}

/* ------------------------------------------------------------ French letters (french.h)
   Done once, the first time the game pumps messages with its fonts loaded (the loader runs without pumping).
   RUNAWAY_ORIGINAL_FONT=1 keeps the game's own fonts, asterisks included. */
static BOOL (WINAPI* real_peek)(MSG*, HWND, UINT, UINT, UINT);
static BOOL (WINAPI* real_get)(MSG*, HWND, UINT, UINT);
static void french_letters(void) {
    static int done;
    unsigned char* table = (unsigned char*)0xc2a300, * pix = (unsigned char*)0xc89d98, * map = (unsigned char*)0x6c49a8;
    unsigned char now[256], next[256]; int f, n[2] = { 0, 0 }; DWORD old;
    if (done || !table[3 * 0x6c1 + map[0xE9] * 7 + 6] || !table[1 * 0x6c1 + map[0xE9] * 7 + 6]) return;
    done = 1;
    if (map[0xE8] >= FR_FIRST) return;
    memcpy(now, map, 256); memcpy(next, map, 256);
    for (f = 1; f <= 3; f += 2) n[f / 2] = french_font(now, next, table + f * 0x6c1, pix + f * 0x1e26c, 0x1e26c);
    if (n[0] == FR_COUNT && n[1] == FR_COUNT) { VirtualProtect(map, 256, PAGE_READWRITE, &old); memcpy(map, next, 256); VirtualProtect(map, 256, old, &old); }
    printf("safe: French letters: %d and %d of %d\n", n[0], n[1], FR_COUNT);
}

/* ------------------------------------------------------------ frame limit (RUNAWAY_FPS, default 60; 0 = none), as in Runaway 2
   The game's loops never wait: they read the messages and redraw as fast as the processor and the screen go, and a video waits for its next
   picture by asking again and again.  Each turn of a loop reads the messages once, so it is held there until the next 1/60 s; a click or a key
   that is already waiting goes through at once.  RUNAWAY_FPSLOG=1 writes the pictures per second actually presented. */
static LONGLONG fps_step, fps_next, fps_freq;
static int (WINAPI* real_bwait)(void*);
static int original_font;
static void fps_wait(void) {
    LARGE_INTEGER t;
    if (!fps_step) return;
    QueryPerformanceCounter(&t);
    while (t.QuadPart < fps_next && !HIWORD(GetQueueStatus(QS_KEY | QS_MOUSEBUTTON | QS_POSTMESSAGE | QS_SENDMESSAGE))) { Sleep(1); QueryPerformanceCounter(&t); }
    if (t.QuadPart >= fps_next) fps_next = t.QuadPart - fps_next > fps_step ? t.QuadPart + fps_step : fps_next + fps_step;
}
static int WINAPI fps_binkwait(void* bink) { int r = real_bwait(bink); if (r) Sleep(1); return r; }
static int turn_log = -1;
static void count_turns(void) {
    static int n; static DWORD since; DWORD now;
    if (turn_log < 0) turn_log = GetEnvironmentVariableA("RUNAWAY_FPSLOG", 0, 0) != 0;
    if (!turn_log) return;
    now = GetTickCount(); if (!since) since = now;
    n++;
    if (now - since >= 5000) { printf("safe: %.1f loop turns per second\n", n * 1000.0 / (now - since)); fflush(stdout); n = 0; since = now; }
}
static void hook_present(void);
static BOOL WINAPI my_peek(MSG* m, HWND h, UINT a, UINT b, UINT r) { if (!original_font) french_letters(); fps_wait(); count_turns(); hook_present(); { BOOL got = real_peek(m, h, a, b, r); if (got && (r & PM_REMOVE)) n_key(m); return got; } }
static BOOL WINAPI my_get(MSG* m, HWND h, UINT a, UINT b) { if (!original_font) french_letters(); hook_present(); { BOOL got = real_get(m, h, a, b); if (got > 0) n_key(m); return got; } }
static void fps_boot(void) {
    char v[8]; int fps = 60; LARGE_INTEGER f; UINT (WINAPI* period)(UINT);
    if (GetEnvironmentVariableA("RUNAWAY_FPS", v, sizeof v)) fps = atoi(v);
    if (fps <= 0) return;
    QueryPerformanceFrequency(&f); fps_step = f.QuadPart / fps;
    period = (UINT (WINAPI*)(UINT))GetProcAddress(LoadLibraryA("winmm.dll"), "timeBeginPeriod");      /* so that Sleep(1) is about 1 ms */
    if (period) period(1);
    real_bwait = (void*)import_hook("_BinkWait@4", (void*)fps_binkwait);
    printf("safe: at most %d frames per second\n", fps);
}

/* ------------------------------------------------------------ where the game thinks it is: it goes back to "the folder of its exe", which is ours here */
static char game_exe[MAX_PATH];
static DWORD WINAPI my_module_name(HMODULE m, LPSTR out, DWORD n) {
    if (m && m != GetModuleHandleA(0)) return GetModuleFileNameA(m, out, n);
    lstrcpynA(out, game_exe, n); return lstrlenA(out);
}
static BOOL WINAPI my_chdir(LPCSTR d) { BOOL r = SetCurrentDirectoryA(d); printf("safe: chdir %s%s\n", d, r ? "" : "  FAILED"); return r; }

/* ------------------------------------------------------------ Direct3D 9, windowed whatever the game asks */
typedef HRESULT (WINAPI* PresentFn)(void*, void*, void*, HWND, void*);
static PresentFn real_present;
static int fps_log;
static HRESULT WINAPI counted_present(void* dev, void* src, void* dst, HWND h, void* region) {
    static int n, bad; static DWORD since; DWORD now = GetTickCount(); HRESULT r;
    if (!since) since = now;
    n++;
    if (fps_log && now - since >= 5000) { printf("safe: %.1f frames per second\n", n * 1000.0 / (now - since)); fflush(stdout); n = 0; since = now; }
    n_present(dev);
    r = real_present(dev, src, dst, h, region);
    if (r < 0 && bad < 20) { bad++; printf("safe: Present failed %08lx (device state %08lx)\n", (unsigned long)r, (unsigned long)((HRESULT (WINAPI*)(void*))(*(void***)dev)[3])(dev)); fflush(stdout); }
    return r;
}
typedef HRESULT (WINAPI* CreateDeviceFn)(void*, UINT, int, HWND, DWORD, u32*, void**);
typedef HRESULT (WINAPI* ResetFn)(void*, u32*);
static CreateDeviceFn real_createdevice; static ResetFn real_reset;
static void* game_dev;
static void hook_present(void) {      /* again and again: Direct3D puts its own method back */
    void** v;
    if (!game_dev) return;
    v = *(void***)game_dev;
    if (v[17] != (void*)counted_present) { real_present = (PresentFn)v[17]; put_ptr(&v[17], (void*)counted_present); }
}
static void windowed(u32* pp, const char* what) {      /* D3DPRESENT_PARAMETERS: [0]=width [1]=height [8]=Windowed [12]=refresh rate */
    printf("safe: %s %ux%u windowed asked=%u\n", what, pp[0], pp[1], pp[8]);
    pp[8] = 1; pp[12] = 0;
}
static HRESULT WINAPI my_reset(void* dev, u32* pp) { windowed(pp, "Reset"); return real_reset(dev, pp); }
static void WINAPI no_cursor_pos(void* dev, int x, int y, DWORD f) {}
static HRESULT WINAPI no_cursor_prop(void* dev, UINT x, UINT y, void* s) { return 0; }
static BOOL WINAPI no_cursor_show(void* dev, BOOL b) { return FALSE; }
static HRESULT WINAPI my_createdevice(void* d3d, UINT adapter, int type, HWND focus, DWORD flags, u32* pp, void** out) {
    HRESULT r; void** v;
    windowed(pp, "CreateDevice");
    r = real_createdevice(d3d, adapter, type, focus, flags, pp, out);
    printf("safe: CreateDevice -> %08lx\n", r);
    if (r >= 0) {
        v = *(void***)*out;
        if (v[16] != (void*)my_reset) { real_reset = (ResetFn)v[16]; put_ptr(&v[16], (void*)my_reset); }
        fps_log = GetEnvironmentVariableA("RUNAWAY_FPSLOG", 0, 0) != 0;
        game_dev = *out; hook_present();
        if (hidden) { put_ptr(&v[10], (void*)no_cursor_prop); put_ptr(&v[11], (void*)no_cursor_pos); put_ptr(&v[12], (void*)no_cursor_show); }
    }
    return r;
}
typedef void* (WINAPI* Create9Fn)(UINT);
static Create9Fn real_create9;
static void* WINAPI my_create9(UINT sdk) {
    void* d = real_create9(sdk); void** v;
    if (!d) return 0;
    v = *(void***)d;
    if (v[16] != (void*)my_createdevice) { real_createdevice = (CreateDeviceFn)v[16]; put_ptr(&v[16], (void*)my_createdevice); }
    return d;
}

/* ------------------------------------------------------------ hidden mode: the user32 functions themselves are redirected, for this process */
#define HID_X (-4000)
static BOOL (WINAPI* real_setpos)(HWND, HWND, int, int, int, int, UINT);
static BOOL (WINAPI* real_move)(HWND, int, int, int, int, BOOL);
static BOOL (WINAPI* real_show)(HWND, int);
static int hid_top(HWND h) { return !(GetWindowLongA(h, GWL_STYLE) & WS_CHILD); }
static BOOL WINAPI hid_setpos(HWND h, HWND after, int x, int y, int w, int ht, UINT f) {
    if (hid_top(h)) { if (!(f & SWP_NOMOVE)) { x = HID_X; y = 0; } f |= SWP_NOACTIVATE; if (!(f & SWP_NOZORDER)) after = HWND_BOTTOM; }
    return real_setpos(h, after, x, y, w, ht, f);
}
static BOOL WINAPI hid_move(HWND h, int x, int y, int w, int ht, BOOL paint) { if (hid_top(h)) { x = HID_X; y = 0; } return real_move(h, x, y, w, ht, paint); }
static BOOL WINAPI hid_show(HWND h, int how) {
    static int told; BOOL r;
    if (!hid_top(h) || how == SW_HIDE) return real_show(h, how);
    real_setpos(h, HWND_BOTTOM, HID_X, 0, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    r = real_show(h, SW_SHOWNOACTIVATE);
    if (!told) { told = 1; PostMessageA(h, WM_ACTIVATEAPP, 1, 0); }
    return r;
}
static BOOL WINAPI hid_yes2(int x, int y) { return TRUE; }
static BOOL WINAPI hid_yes1(void* a) { return TRUE; }
static HWND WINAPI hid_null1(HWND h) { return 0; }
static LONG WINAPI hid_mode2(void* a, DWORD b) { return 0; }
static LONG WINAPI hid_mode5(void* a, void* b, HWND c, DWORD d, void* e) { return 0; }
static int WINAPI hid_boxa(HWND h, LPCSTR text, LPCSTR title, UINT type) { printf("safe: MESSAGE BOX [%s] %s\n", title ? title : "", text ? text : ""); return (type & 15) == MB_ABORTRETRYIGNORE ? IDABORT : IDOK; }
static int WINAPI hid_boxw(HWND h, LPCWSTR text, LPCWSTR title, UINT type) { wprintf(L"safe: MESSAGE BOX [%s] %s\n", title ? title : L"", text ? text : L""); return (type & 15) == MB_ABORTRETRYIGNORE ? IDABORT : IDOK; }
static void* hid_hook(const char* name, void* fn) {
    u8* a = (u8*)GetProcAddress(LoadLibraryA("user32.dll"), name); u8* t; DWORD old; void* orig = 0;
    if (!a) die(name);
    t = (u8*)VirtualAlloc(0, 16, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (a[0] == 0x8b && a[1] == 0xff) orig = a + 2;
    else if (a[0] == 0xff && a[1] == 0x25) orig = **(void***)(a + 2);
    else if (a[0] == 0xb8) { memcpy(t, a, 5); t[5] = 0xe9; *(u32*)(t + 6) = (u32)(a + 5) - (u32)(t + 10); orig = t; }
    VirtualProtect(a, 5, PAGE_EXECUTE_READWRITE, &old); a[0] = 0xe9; *(u32*)(a + 1) = (u32)fn - (u32)(a + 5); VirtualProtect(a, 5, old, &old);
    return orig;
}
static WNDPROC hid_orig;
/* closing the window (Alt+F4) destroys it, but the game goes on reading its messages for ever: it ends, unless it opens another window */
static DWORD WINAPI end_without_window(void* was) { Sleep(3000); if (game_window == (HWND)was) { printf("safe: the window is closed, the game ends\n"); ExitProcess(0); } return 0; }
static LRESULT CALLBACK hid_wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    LRESULT res;
    if (m == WM_DESTROY && h == game_window) CloseHandle(CreateThread(0, 0, end_without_window, h, 0, 0));
    if (m == WM_ACTIVATEAPP && !w && hidden) return 0;
    if (pointer(hid_orig, h, m, w, l, &res)) return res;
    return CallWindowProcA(hid_orig, h, m, w, l);
}
static ATOM WINAPI hid_register(const WNDCLASSEXA* wc) { WNDCLASSEXA c = *wc; hid_orig = c.lpfnWndProc; c.lpfnWndProc = hid_wndproc; return RegisterClassExA(&c); }
static HWND WINAPI hid_create(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    HWND made;
    printf("safe: CreateWindow %dx%d style %08lx\n", w, h, style);
    if (parent) return CreateWindowExA(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
    if (hidden) made = CreateWindowExA(ex | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, cls, name, WS_POPUP, HID_X, 0, box.w, box.h, 0, menu, inst, param);
    else {
        /* black bars: a plain black window the size of the screen, behind the picture */
        if (box.x || box.y) CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC", "", WS_POPUP | WS_VISIBLE | SS_BLACKRECT, 0, 0, screen_w, screen_h, 0, 0, inst, 0);
        made = CreateWindowExA(ex, cls, name, WS_POPUP | (style & WS_VISIBLE), box.x, box.y, box.w, box.h, 0, menu, inst, param);
    }
    game_window = made;
    return made;
}
/* this process's line in the Windows volume mixer, muted */
static void mute(void) {
    IMMDeviceEnumerator* en = 0; IMMDevice* dev = 0; IAudioSessionManager* man = 0; ISimpleAudioVolume* vol = 0;
    CoInitialize(0);
    if (CoCreateInstance(&r3_enumerator, 0, CLSCTX_ALL, &r3_ienumerator, (void**)&en) >= 0 &&
        IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev) >= 0 &&
        IMMDevice_Activate(dev, &r3_isessions, CLSCTX_ALL, 0, (void**)&man) >= 0 &&
        IAudioSessionManager_GetSimpleAudioVolume(man, 0, 0, &vol) >= 0) { ISimpleAudioVolume_SetMute(vol, TRUE, 0); printf("safe: sound muted\n"); }
    else printf("safe: cannot mute\n");
}

/* the game's C library installs its own last-chance handler over our crash report: ignored */
static void* WINAPI keep_filter(void* f) { return 0; }

void safe_boot(void) {
    char v[4]; int i;
    hidden = GetEnvironmentVariableA("RUNAWAY_HIDDEN", v, sizeof v) && v[0] != '0';
    if (!GetEnvironmentVariableA("RUNAWAY_USERDATA", userdata, sizeof userdata)) {
        GetModuleFileNameA(0, userdata, MAX_PATH); for (i = lstrlenA(userdata); i > 0 && userdata[i - 1] != 92; i--); lstrcpyA(userdata + i, "userdata");
    }
    CreateDirectoryA(userdata, 0);
    /* the loader made the game folder current before loading us */
    GetCurrentDirectoryA(MAX_PATH - 16, game_exe); lstrcatA(game_exe, "\\RATOF.exe");
    import_hook("GetModuleFileNameA", (void*)my_module_name);
    import_hook("SetCurrentDirectoryA", (void*)my_chdir);
    import_hook("SetUnhandledExceptionFilter", (void*)keep_filter);
    import_hook("SHGetSpecialFolderPathA", (void*)my_folder);
    real_create9 = (Create9Fn)import_hook("Direct3DCreate9", (void*)my_create9);
    original_font = GetEnvironmentVariableA("RUNAWAY_ORIGINAL_FONT", 0, 0) != 0;
    real_peek = (void*)import_hook("PeekMessageA", (void*)my_peek); real_get = (void*)import_hook("GetMessageA", (void*)my_get);
    fps_boot();
    screen_boot();
    if (screen_w || touch || hidden) { import_hook("CreateWindowExA", (void*)hid_create); import_hook("RegisterClassExA", (void*)hid_register); }
    if (!hidden) return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    *(void**)&real_setpos = hid_hook("SetWindowPos", (void*)hid_setpos); *(void**)&real_move = hid_hook("MoveWindow", (void*)hid_move);
    *(void**)&real_show = hid_hook("ShowWindow", (void*)hid_show);
    if (!real_setpos || !real_show || !real_move) die("window functions");
    hid_hook("SetCursorPos", (void*)hid_yes2); hid_hook("ClipCursor", (void*)hid_yes1);
    hid_hook("SetForegroundWindow", (void*)hid_yes1); hid_hook("BringWindowToTop", (void*)hid_yes1);
    hid_hook("SetActiveWindow", (void*)hid_null1); hid_hook("SetFocus", (void*)hid_null1);
    hid_hook("MessageBoxA", (void*)hid_boxa); hid_hook("MessageBoxW", (void*)hid_boxw);
    hid_hook("ChangeDisplaySettingsA", (void*)hid_mode2); hid_hook("ChangeDisplaySettingsW", (void*)hid_mode2);
    hid_hook("ChangeDisplaySettingsExA", (void*)hid_mode5); hid_hook("ChangeDisplaySettingsExW", (void*)hid_mode5);
    mute();
    printf("safe: hidden window\n");
}
