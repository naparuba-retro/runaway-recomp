/* Runtime of the translated game.  The loader (native/native_boot.c) maps the executable's image at its usual address and loads this DLL; game_main() makes
   the original code section NOT executable (so none of it can ever run), then calls the translated entry point.  Windows and the game's DLLs call back into
   the game with addresses of the original code: the processor faults on them, and the fault is turned into a call of the translated function. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lift.h"

const u8 lift_parity[256] = {
#define P2(n) n, n ^ 1, n ^ 1, n
#define P4(n) P2(n), P2(n ^ 1), P2(n ^ 1), P2(n)
#define P6(n) P4(n), P4(n ^ 1), P4(n ^ 1), P4(n)
    P6(1), P6(0), P6(0), P6(1)
};
u32 lift_site;      /* the last call that left the translated code (the touch layer tells the video loops apart with it) */

static LiftFn find(u32 a) {
    int lo = 0, hi = lift_count - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (lift_table[m].a == a) return lift_table[m].f; if (lift_table[m].a < a) lo = m + 1; else hi = m - 1; }
    return 0;
}
void lift_trap(u32 addr) { printf("LIFT TRAP at %08x\n", addr); fflush(stdout); ExitProcess(3); }

/* each thread: its own stack for the translated code */
#define VSTACK (4 << 20)
static __declspec(thread) u8* vstack;
static __declspec(thread) u32 vsp;

/* a function of a DLL: copy its arguments onto the real stack, call it, see how many it popped */
static __declspec(naked) void __cdecl call_dll(Cpu* c, u32 target) {
    __asm {
        push ebp
        mov ebp, esp
        push ebx
        push esi
        push edi
        sub esp, 128
        mov ebx, [ebp + 8]          ; c
        mov esi, [ebx]Cpu.esp
        mov edi, esp
        mov ecx, 32
        cld
        rep movsd
        mov esi, esp                ; the real stack pointer before the call
        mov ecx, [ebx]Cpu.ecx
        mov edx, [ebx]Cpu.edx
        mov eax, [ebp + 12]
        call eax
        mov ecx, esp
        sub ecx, esi                ; bytes the callee popped
        add [ebx]Cpu.esp, ecx
        mov [ebx]Cpu.eax, eax
        mov [ebx]Cpu.edx, edx
        lea esp, [ebp - 12]
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
static int real_depth(void) { u32 env[7]; __asm { fnstenv env
        fldenv env } { int i, n = 0; for (i = 0; i < 8; i++) if (((env[2] >> (2 * i)) & 3) != 3) n++; return n; } }
void lift_icall(Cpu* c, u32 target) {
    if (target >= lift_code_lo && target < lift_code_hi) {
        LiftFn f = find(target);
        if (!f) { printf("LIFT: no function at %08x\n", target); fflush(stdout); ExitProcess(3); }
        f(c); return;
    }
    {
        u32 keep = vsp; int before = real_depth();
        lift_site = M32(c->esp);
        c->esp += 4;      /* the return address we pushed: the real call pushes its own */
        vsp = c->esp - 256;
        call_dll(c, target);
        vsp = keep;
        if (real_depth() > before) { double v; __asm { fstp v } FPUSH(v); }      /* a floating result */
    }
}

/* ------------------------------------------------------------ calls from outside into the game */
static __declspec(thread) u32 pending;
typedef struct { u32 eax, edx, popped, isfp; double fp; } Ret;
static void __cdecl enter_c(u32* hs, u32 ecx, u32 edx, u32 ebx, u32 esi, u32 edi, Ret* r) {      /* hs: the real stack, [return address][arguments] */
    Cpu c; u32 keep = vsp, top; u32 target = pending; LiftFn f = find(target);
    if (!f) { printf("LIFT: called from outside at %08x, no function there\n", target); fflush(stdout); ExitProcess(3); }
    if (!vstack) { vstack = (u8*)VirtualAlloc(0, VSTACK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); vsp = (u32)(vstack + VSTACK - 1024); keep = vsp; }
    top = (vsp - 256) & ~15u;
    memset(&c, 0, sizeof c); c.fcw = 0x27f; c.fs0 = 0xffffffff;
    c.ecx = ecx; c.edx = edx; c.ebx = ebx; c.esi = esi; c.edi = edi;
    c.esp = top - 128; memcpy((void*)c.esp, hs + 1, 64);      /* 16 arguments at most */
    c.esp -= 4; M32(c.esp) = 0xdeadc0deu;
    vsp = c.esp - 64;
    top = c.esp;
    f(&c);
    r->eax = c.eax; r->edx = c.edx; r->popped = c.esp - top - 4; r->isfp = c.fdepth > 0; if (r->isfp) r->fp = c.st[c.ftop & 7];
    vsp = keep;
}
static __declspec(naked) void enter(void) {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 32                 ; Ret
        push ebx
        push esi
        push edi
        lea eax, [ebp - 32]
        push eax
        push edi
        push esi
        push ebx
        push edx
        push ecx
        lea eax, [ebp + 4]
        push eax
        call enter_c
        add esp, 28
        pop edi
        pop esi
        pop ebx
        cmp dword ptr [ebp - 20], 0         ; isfp
        je nofp
        fld qword ptr [ebp - 16]
    nofp:
        mov ecx, [ebp - 24]                 ; bytes the function popped (callee-clean)
        mov edx, [ebp + 4]                  ; the return address moves up over them
        mov [ebp + ecx + 4], edx
        lea ecx, [ebp + ecx + 4]
        mov eax, [ebp - 32]
        mov edx, [ebp - 28]
        mov ebp, [ebp]
        mov esp, ecx
        ret
    }
}
static LONG CALLBACK redirect(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters > 0 && e->ExceptionRecord->ExceptionInformation[0] == 8) {
        u32 a = (u32)e->ExceptionRecord->ExceptionInformation[1];
        if (a >= lift_code_lo && a < lift_code_hi) { pending = a; e->ContextRecord->Eip = (DWORD)enter; return EXCEPTION_CONTINUE_EXECUTION; }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI crash(EXCEPTION_POINTERS* e) {
    HMODULE m = 0; char nm[260] = "?";
    if (GetModuleHandleExA(4 | 2, (const char*)e->ExceptionRecord->ExceptionAddress, &m)) GetModuleFileNameA(m, nm, 260);
    printf("CRASH %08x at %p (%s+%x) data %08x, last call out %08x\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, nm,
           (u32)e->ExceptionRecord->ExceptionAddress - (u32)m, e->ExceptionRecord->NumberParameters > 1 ? (u32)e->ExceptionRecord->ExceptionInformation[1] : 0, lift_site);
    {   /* what the blits work from, and who called (addresses resolve with native_game.map) */
        static const u32 g[] = { 0xe15740, 0x135e640, 0x135e644, 0x135e648, 0x135e64c, 0x147f08c, 0x131b5a8, 0x13b64ea, 0xf9281c, 0xe16998 };
        CONTEXT* c = e->ContextRecord; u32* sp = (u32*)c->Esp; int i, n = 0;
        printf("CRASH thread %lu eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x\nCRASH globals", GetCurrentThreadId(), c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi);
        for (i = 0; i < 10; i++) printf(" %x=%08x", g[i], *(u32*)g[i]);
        printf("\nCRASH cursor frame %u anim %u verb %u held %u code %u busy %u", *(u8*)0x13b6500, *(u8*)0x13b64e6, *(u8*)0xfd8d48, *(u8*)0x147e1e0, *(u8*)0x131b5aa, *(u32*)0x16076d4);
        printf("\nCRASH words");   /* raw top of stack: the arguments of the call that died */
        for (i = 0; i < 32 && !IsBadReadPtr(sp + i, 4); i++) printf(" %x", sp[i]);
        printf("\nCRASH stack");
        for (i = 0; i < 4000 && n < 24 && !IsBadReadPtr(sp + i, 4); i++) if (sp[i] - (u32)m < 0x1200000u) { printf(" +%x", sp[i] - (u32)m); n++; }
        printf("\n");
    }
    fflush(stdout); return EXCEPTION_EXECUTE_HANDLER;
}
/* ------------------------------------------------------------ hidden mode (tests): RUNAWAY_HIDDEN=1
   The game only knows the mouse through its window messages: the window lives off screen and is never activated, and a test drives it with posted messages
   while the user keeps the mouse, the keyboard and the screen.  The game AND the graphics wrapper in its folder move windows, take the focus and warp the
   pointer, so the user32 functions themselves are redirected, for this process. */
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
    if (!told) { told = 1; PostMessageA(h, WM_ACTIVATEAPP, 1, 0); }      /* the game sets the screen up when it is activated */
    return r;
}
static BOOL WINAPI hid_yes2(int x, int y) { return TRUE; }
static BOOL WINAPI hid_yes1(void* a) { return TRUE; }
static HWND WINAPI hid_null1(HWND h) { return 0; }
/* redirect a user32 function; returns something that still calls the original */
static void* hid_hook(const char* name, void* fn) {
    u8* a = (u8*)GetProcAddress(GetModuleHandleA("user32.dll"), name); u8* t; DWORD old; void* orig = 0;
    if (!a) return 0;
    t = (u8*)VirtualAlloc(0, 16, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (a[0] == 0x8b && a[1] == 0xff) orig = a + 2;                                  /* mov edi,edi */
    else if (a[0] == 0xff && a[1] == 0x25) orig = **(void***)(a + 2);                /* jmp [import] */
    else if (a[0] == 0xb8) { memcpy(t, a, 5); t[5] = 0xe9; *(u32*)(t + 6) = (u32)(a + 5) - (u32)(t + 10); orig = t; }      /* system call stub */
    else printf("lift: hidden: %s starts with %02x %02x, original not kept\n", name, a[0], a[1]);
    VirtualProtect(a, 5, PAGE_EXECUTE_READWRITE, &old); a[0] = 0xe9; *(u32*)(a + 1) = (u32)fn - (u32)(a + 5); VirtualProtect(a, 5, old, &old);
    return orig;
}
static WNDPROC hid_orig;
static int hidden;
/* closing the window (Alt+F4) destroys it, but the game goes on reading its messages for ever: it ends, unless it opens another window */
static volatile LONG windows;
static DWORD WINAPI end_without_window(void* none) { Sleep(3000); if (!windows) { printf("lift: the window is closed, the game ends\n"); ExitProcess(0); } return 0; }
int rt_carnet_key(unsigned msg, unsigned wp, unsigned lp);
static LRESULT CALLBACK hid_wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (rt_carnet_key(m, (unsigned)w, (unsigned)l)) return 0;      /* H: the hint notebook */
    if (m == WM_NCCREATE) InterlockedIncrement(&windows);
    if (m == WM_NCDESTROY && !InterlockedDecrement(&windows)) CloseHandle(CreateThread(0, 0, end_without_window, 0, 0, 0));
    if (m == WM_ACTIVATEAPP && !w && hidden) return 0;      /* losing the focus would make the game let go of its surfaces */
    return CallWindowProcA(hid_orig, h, m, w, l);
}
static ATOM WINAPI hid_register(const WNDCLASSEXA* wc) { WNDCLASSEXA c = *wc; hid_orig = c.lpfnWndProc; c.lpfnWndProc = hid_wndproc; return RegisterClassExA(&c); }
static HWND WINAPI hid_create(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    return CreateWindowExA(ex | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, cls, name, style & ~WS_VISIBLE, HID_X, 0, parent ? w : 1024, parent ? h : 768, parent, menu, inst, param);
}
static void hid_put(u32 at, void* fn) { DWORD old; VirtualProtect((void*)at, 4, PAGE_READWRITE, &old); *(void**)at = fn; VirtualProtect((void*)at, 4, old, &old); }
/* hidden runs make no noise: this process's line in the Windows volume mixer, muted */
static const GUID hid_enumerator = {0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const GUID hid_ienumerator = {0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const GUID hid_isessions = {0xbfa971f1,0x4d5e,0x40bb,{0x93,0x5e,0x96,0x70,0x39,0xbf,0xbe,0xe4}};
static void hid_mute(void) {
    IMMDeviceEnumerator* en = 0; IMMDevice* dev = 0; IAudioSessionManager* man = 0; ISimpleAudioVolume* vol = 0;
    CoInitialize(0);
    if (CoCreateInstance(&hid_enumerator, 0, CLSCTX_ALL, &hid_ienumerator, (void**)&en) >= 0 &&
        IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &dev) >= 0 &&
        IMMDevice_Activate(dev, &hid_isessions, CLSCTX_ALL, 0, (void**)&man) >= 0 &&
        IAudioSessionManager_GetSimpleAudioVolume(man, 0, 0, &vol) >= 0) { ISimpleAudioVolume_SetMute(vol, TRUE, 0); printf("lift: sound muted\n"); }
    else printf("lift: cannot mute\n");
}
static void hid_boot(void) {
    char v[4];
    hid_put(0x5cb1c4, (void*)hid_register);      /* the game's import table (Runaway2.exe): RegisterClassExA */
    if (!GetEnvironmentVariableA("RUNAWAY_HIDDEN", v, sizeof v) || v[0] == '0') return;
    hidden = 1;
    hid_mute();
    *(void**)&real_setpos = hid_hook("SetWindowPos", (void*)hid_setpos); *(void**)&real_move = hid_hook("MoveWindow", (void*)hid_move);
    *(void**)&real_show = hid_hook("ShowWindow", (void*)hid_show);
    hid_hook("SetCursorPos", (void*)hid_yes2); hid_hook("ClipCursor", (void*)hid_yes1);
    hid_hook("SetForegroundWindow", (void*)hid_yes1); hid_hook("BringWindowToTop", (void*)hid_yes1);
    hid_hook("SetActiveWindow", (void*)hid_null1); hid_hook("SetFocus", (void*)hid_null1);
    if (!real_setpos || !real_show || !real_move) { printf("lift: hidden mode impossible\n"); ExitProcess(5); }
    hid_put(0x5cb18c, (void*)hid_create);      /* the game's import table (Runaway2.exe) */
    printf("lift: hidden window\n");
}
/* ------------------------------------------------------------ frame limit (RUNAWAY_FPS, default 60; 0 = none)
   The original loops never wait: they read the messages and redraw as fast as the processor goes, and a video waits for its next picture by asking
   again and again.  Each turn of a game loop reads the messages once, so that is where it is held until the next 1/60 s; a click or a key that is
   already waiting goes through at once. */
static BOOL (WINAPI* real_peek)(LPMSG, HWND, UINT, UINT, UINT);
static int (WINAPI* real_bwait)(void*);
static LONGLONG fps_step, fps_next;
static BOOL WINAPI fps_peek(LPMSG msg, HWND h, UINT lo, UINT hi, UINT how) {
    LARGE_INTEGER t; BOOL r;
    QueryPerformanceCounter(&t);
    while (fps_step && t.QuadPart < fps_next && !HIWORD(GetQueueStatus(QS_KEY | QS_MOUSEBUTTON | QS_POSTMESSAGE | QS_SENDMESSAGE))) { Sleep(1); QueryPerformanceCounter(&t); }
    if (fps_step && t.QuadPart >= fps_next) fps_next = t.QuadPart - fps_next > fps_step ? t.QuadPart + fps_step : fps_next + fps_step;
    r = real_peek(msg, h, lo, hi, how);
    return r;
}
static int WINAPI fps_binkwait(void* bink) { int r = real_bwait(bink); if (r) Sleep(1); return r; }
static void fps_boot(void) {
    char v[8]; int fps = 60; LARGE_INTEGER f; UINT (WINAPI* period)(UINT);
    *(void**)&real_peek = *(void**)0x5cb1a8; hid_put(0x5cb1a8, (void*)fps_peek);      /* the game's import table (Runaway2.exe): PeekMessageA */
    if (GetEnvironmentVariableA("RUNAWAY_FPS", v, sizeof v)) fps = atoi(v);
    if (fps <= 0) return;
    QueryPerformanceFrequency(&f); fps_step = f.QuadPart / fps;
    period = (UINT (WINAPI*)(UINT))GetProcAddress(LoadLibraryA("winmm.dll"), "timeBeginPeriod");      /* so that Sleep(1) is about 1 ms */
    if (period) period(1);
    *(void**)&real_bwait = *(void**)0x5cb1fc; hid_put(0x5cb1fc, (void*)fps_binkwait);  /* _BinkWait@4 */
    printf("lift: limited to %d frames per second\n", fps);
}
/* ------------------------------------------------------------ no 24-bit screen
   The game asks for a 24-bit screen first, then 32, then 16.  Windows 8 and later answer "yes" to 24 and give 32-bit surfaces: the game writes 3 bytes per
   pixel into 4, and the picture is squeezed to three quarters with coloured stripes.  Refusing 24 makes the game take its own 32-bit path. */
typedef HRESULT (WINAPI* SetModeFn)(void*, DWORD, DWORD, DWORD, DWORD, DWORD);
static SetModeFn real_setmode;
static HRESULT WINAPI no24_setmode(void* dd, DWORD w, DWORD h, DWORD bits, DWORD hz, DWORD fl) {
    printf("lift: screen %lux%lu %lu bits asked\n", w, h, bits);
    if (bits == 24) return 0x80004001;      /* DDERR_UNSUPPORTED */
    return real_setmode(dd, w, h, bits, hz, fl);
}
typedef HRESULT (WINAPI* CreateFn)(GUID*, void**, const GUID*, void*);
static CreateFn next_create;
static HRESULT WINAPI no24_create(GUID* guid, void** out, const GUID* iid, void* outer) {
    HRESULT hr = next_create(guid, out, iid, outer); void** vt; DWORD old;
    if (hr || !out || !*out) return hr;
    vt = *(void***)*out;      /* the methods of the game's own object (a throw-away object of ours does not always share them) */
    if (vt[21] != (void*)no24_setmode) { real_setmode = (SetModeFn)vt[21]; VirtualProtect(&vt[21], 4, PAGE_EXECUTE_READWRITE, &old); vt[21] = (void*)no24_setmode; VirtualProtect(&vt[21], 4, old, &old); }
    return hr;
}
static void no24_boot(void) {      /* after the touch layer: its wrapper (if on) stays inside ours */
    next_create = *(CreateFn*)0x5cb000; hid_put(0x5cb000, (void*)no24_create);      /* the game's import table (Runaway2.exe): DirectDrawCreateEx */
}
/* Under Proton the display driver saved by the Windows install is unknown, so the game asks for one in a small window that
   stays hidden behind the screen in game mode.  Accept its first choice (the game then saves it).  Windows is left alone. */
struct pick { HWND combo, button; };
static BOOL CALLBACK pick_child(HWND h, LPARAM l) {
    struct pick* p = (struct pick*)l; char c[32]; GetClassNameA(h, c, sizeof c);
    if (!lstrcmpiA(c, "ComboBox")) p->combo = h; else if (!lstrcmpiA(c, "Button") && (GetWindowLongA(h, GWL_STYLE) & 0xF) <= BS_DEFPUSHBUTTON) {      /* the left one is "Accept", the other "Cancel" */
        RECT r, b; GetWindowRect(h, &r); if (p->button) GetWindowRect(p->button, &b); if (!p->button || r.left < b.left) p->button = h; }
    return TRUE;
}
static BOOL CALLBACK pick_window(HWND h, LPARAM l) {
    WCHAR t[64] = L""; struct pick p = { 0, 0 };      /* the window belongs to "Video card setup.exe", which the game starts */
    /* InternalGetWindowText: GetWindowText would send a message to the game's own windows, whose thread is waiting for that program */
    if (!IsWindowVisible(h)) return TRUE; InternalGetWindowText(h, t, 64); if (wcsncmp(t, L"RUNAWAY 2", 9)) return TRUE;
    EnumChildWindows(h, pick_child, (LPARAM)&p); if (!p.combo || !p.button) return TRUE;
    printf("lift: display driver window accepted\n"); SetForegroundWindow(h); PostMessageA(h, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(p.button), BN_CLICKED), (LPARAM)p.button); *(int*)l = 1; return FALSE;
}
static DWORD WINAPI pick_thread(LPVOID unused) {
    int i, done = 0; (void)unused;
    for (i = 0; i < 600 && !done; i++) { Sleep(200); EnumWindows(pick_window, (LPARAM)&done); }
    return 0;
}
static void pick_boot(void) {
    if (GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version")) CloseHandle(CreateThread(0, 0, pick_thread, 0, 0, 0));
}
void rt_boot(void);
__declspec(dllexport) int game_main(void* hInstance, int show) {
    DWORD old;
    setvbuf(stdout, 0, _IONBF, 0);
    AddVectoredExceptionHandler(1, redirect); SetUnhandledExceptionFilter(crash);
    if (!VirtualProtect((void*)lift_code_lo, lift_code_hi - lift_code_lo, PAGE_READWRITE, &old)) { printf("LIFT: cannot protect the original code\n"); return 1; }
    printf("lift: %d translated functions, original code %08x-%08x is not executable\n", lift_count, lift_code_lo, lift_code_hi);
    printf("cov %p %d\n", lift_cov, lift_count);
    rt_boot();
    no24_boot();
    hid_boot();
    fps_boot();
    pick_boot();
    ((void (*)(void))lift_entry)();      /* faults once: that is the translated entry point */
    printf("lift: entry returned\n"); ExitProcess(0); return 0;
}
