int touch_flip(void);
/* Hand-written replacements, included by native_main.c after native_all.inc: the original's C runtime (stdio, printf, ...) is replaced by the
   host's, function by function (the originals do not compile as decompiled and use their own FILE tables).  gen/gen_native.py drops the generated
   definition (or the stub) of every function defined here.  All of these are cdecl like the originals. */
void* _fsopen(const char*, const char*, int); int fopen(), fclose(), fseek(), sscanf(), ftell(), sprintf(), vsprintf();
#define NAKED_JMP(name, target) __declspec(naked) int name() { __asm jmp target }
int FUN_00590040(const char* f, const char* m, int sh) { return (int)_fsopen(f, m, sh ? sh : 0x40); }      /* _fsopen */
NAKED_JMP(FUN_00590140, fopen)
NAKED_JMP(FUN_0058fef0, fclose)
NAKED_JMP(FUN_0058ff80, fclose)
NAKED_JMP(FUN_005903c0, fseek)
NAKED_JMP(FUN_00590430, fseek)
NAKED_JMP(FUN_00590560, sscanf)
NAKED_JMP(FUN_00590b10, ftell)
NAKED_JMP(FUN_00590b80, ftell)
NAKED_JMP(FUN_0059acc0, sprintf)
NAKED_JMP(FUN_0059d680, sprintf)
NAKED_JMP(FUN_0059d870, vsprintf)
int FUN_00401090(int* v) { *v = 0x800; return 0; }      /* detects the DirectX version installed (0x800 = DirectX 8 or later) */
/* opens a game file by name: the folder (RESOURCE\, SAVEGAME\, the video/audio folders, or the CD's) is prepended; "file not found" box like the original.
   (Ghidra's locals local_104..local_fc are one 260-byte buffer, which separate C locals would not be) */
int FUN_0040bf60(char* name, int mode) {
    char path[400]; int f; char c; path[0] = 0;
    if (name[0] == 'R') {
        c = name[9];
        if (c != '0' && c != 'A' && c != 'M' && c != 'S' && DAT_009dcd59 == 1) { strcpy(path, (char*)&DAT_00952060); strcat(path, (char*)s_RESOURCE__005c3450); }
        else strcpy(path, (char*)s_RESOURCE__005c3450);
    } else if (name[0] == 'D') {
        if (name[4] == 'V') strcpy(path, (char*)&DAT_005c3448); else if (name[4] == 'A') strcpy(path, (char*)&DAT_005c3440);
    } else if (name[0] == 'S') strcpy(path, (char*)s_SAVEGAME__005c3434);
    strcat(path, name);
    f = FUN_00590140(path, mode);
    if (f == 0 && name[0] != 'S') { printf("FILE NOT FOUND [%s] (asked [%s])\n", path, name); ShowCursor(1); MessageBoxA((void*)DAT_007fe610, path, (char*)s_ERROR__File_not_found_005c341c, 0x30); ShowCursor(0); }
    return f;
}
/* the game's C runtime entry points -> the host's (see the note at the top).  The decompiler turned the stream-locking wrappers into 5-argument
   __thiscall functions; the calls in the game pass the 4 real arguments. */
int fread(), fwrite(), malloc(), calloc(), free(), srand(), rand(), _time32();
NAKED_JMP(FUN_00590700, fread)
NAKED_JMP(FUN_00590160, fwrite)
/* the big heap blocks are tracked: the differential tests (native_diff.c) snapshot them with the rest of the game's memory */
struct native_alloc_t native_allocs[1024];
static void native_track(void* p, unsigned n) { int i; if (!p || n < 0x1000) return; for (i = 0; i < 1024; i++) if (!native_allocs[i].p) { native_allocs[i].p = p; native_allocs[i].n = n; return; } }
int FUN_00590e20(unsigned n) { void* p = (void*)malloc(n); native_track(p, n); return (int)p; }
int FUN_005911f0(unsigned a, unsigned b) { void* p = (void*)calloc(a, b); native_track(p, a * b); return (int)p; }
int FUN_005917d0(void* p) { int i; for (i = 0; i < 1024; i++) if (native_allocs[i].p == p) native_allocs[i].p = 0; free(p); return 0; }
NAKED_JMP(FUN_00590ac0, srand)
/* rand: the host's one, except for comparison runs (tools/drive.py sets NATIVE_FIXRAND).  There the n-th draw made by one call site always gives
   the same value, in this build and in the original (the driver patches the same formula over its rand), so both games say the same lines.  The
   counters sit at a fixed address for the driver to clear them. */
void* __stdcall LoadLibraryA(const char*); void* __stdcall GetProcAddress(void*, const char*);
void* _ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)
int native_rand(void) {
    static int mode = -1; static unsigned* count;
    unsigned a = (unsigned)_ReturnAddress(); char v[4];
    if (mode < 0) {
        void* k = LoadLibraryA("kernel32.dll");
        unsigned (__stdcall *env)(const char*, char*, unsigned) = (unsigned (__stdcall *)(const char*, char*, unsigned))GetProcAddress(k, "GetEnvironmentVariableA");
        void* (__stdcall *alloc)(void*, unsigned, unsigned, unsigned) = (void* (__stdcall *)(void*, unsigned, unsigned, unsigned))GetProcAddress(k, "VirtualAlloc");
        mode = env("NATIVE_FIXRAND", v, sizeof v) != 0;
        if (mode) { alloc((void*)0x50000000, 0x1000000, 0x3000, 4); count = (unsigned*)0x50000000; }      /* fails harmlessly if the driver got there first */
    }
    if (!mode) return rand();
    return (int)((++count[a & 0x3fffff] * 0x9e3779b1u) >> 17);
}
NAKED_JMP(FUN_00590ad0, native_rand)
NAKED_JMP(FUN_005926f0, _time32)
/* x87: floor and ceil leave their result in ST0, which the decompiler then lets __ftol() pick up without an argument: keep it in a variable */
static double native_st0;
double floor(double), ceil(double);
double native_floor(double x) { native_st0 = floor(x); return native_st0; }
double native_rnd(double x) { double f = floor(x); return (x - f >= *(double*)0x5a6520) ? ceil(x) : f; }      /* the "round half up" idiom of the original (floor, compare the rest with 0.5, ceil) */
double native_ceil(double x) { native_st0 = ceil(x); return native_st0; }
int native_ftol(void) { return (int)native_st0; }
double native_sqrt(double x) { __asm { fld x
 fsqrt
 fstp x } return x; }
long long native_ftolv(long double x) { return (long long)x; }      /* __ftol() with the value it takes in ST0 (decompiled with ghidra/ExportDecompX87.java) */
int printf(const char*, ...);
void native_dbg(const char* a, unsigned v) { printf("DBG %s %08x\n", a, v); }
/* builds a 3-float vector in the caller's buffer and returns it; the decompiler sometimes lost the buffer (a hidden structure-return argument): use a scratch one */
int FUN_00408e70(unsigned* p, unsigned a, unsigned b, unsigned c) { static unsigned buf[16][3]; static int i; if ((unsigned)p < 0x10000 || (unsigned)p > 0x7ff00000) p = buf[i++ & 15]; p[0] = a; p[1] = b; p[2] = c; return (int)p; }

/* ---- screen fades by gamma ramp (IDirectDrawGammaControl: Get = +0xc, Set = +0x10); the decompiler lost the stack buffers.  A ramp is 3 x 256 words (R, G, B). */
extern int FUN_004073f0(), FUN_004324b0();
static int gam_get(unsigned short* r) { return (**(code**)(*(int*)DAT_006db460 + 0xc))(DAT_006db460, 0, r); }
static int gam_set(unsigned short* r) { return (**(code**)(*(int*)DAT_006db460 + 0x10))(DAT_006db460, 0, r); }
static void fade_wait_tick(unsigned short* uVar2, unsigned short n, unsigned short* cur, unsigned short* orig, int dir) {
    (void)n; (void)cur; (void)orig; (void)dir;
}
int FUN_00401d70(unsigned short n) {      /* fade out */
    unsigned short orig[768], cur[768], t = 0; int i;
    if (DAT_00a0db68 == 0) {
        DAT_005c31b8 = 1; FUN_00404e90(); DAT_005c31b8 = 0;
        do { if (DAT_00809c08 == 2) { t++; DAT_00809c08 = 1; } if (DAT_00679e04) ((int(*)())DAT_00679e04)(); FUN_004073f0(); } while (t <= n);
        return 0;
    }
    gam_get(orig); memcpy(cur, orig, sizeof cur);
    do {
        if (DAT_00809c08 == 2) {
            if (t < n) { gam_get(cur); for (i = 0; i < 768; i++) cur[i] = (unsigned short)(cur[i] - orig[i] / n); gam_set(cur); }
            t++; DAT_00809c08 = 1;
        }
        if (DAT_00679e04) ((int(*)())DAT_00679e04)(); FUN_004073f0();
    } while (t <= n);
    memset(cur, 0, sizeof cur); gam_set(cur); return 0;
}
int FUN_00401ed0(unsigned short n) {      /* fade in, towards the ramp saved at 0x92e4c0 */
    unsigned short cur[768], t = 0; int i; unsigned short* orig = (unsigned short*)0x92e4c0;
    if (DAT_00a0db68 == 0) {
        do { if (DAT_00809c08 == 2) { t++; DAT_00809c08 = 1; } if (DAT_00679e04) ((int(*)())DAT_00679e04)(); FUN_004073f0(); } while (t <= n);
        DAT_005c31b8 = 1; FUN_004324b0(); return 0;
    }
    memset(cur, 0, sizeof cur); gam_set(cur);
    do {
        if (DAT_00809c08 == 2) {
            if (t < n) { gam_get(cur); for (i = 0; i < 768; i++) cur[i] = (unsigned short)(cur[i] + orig[i] / n); gam_set(cur); }
            t++; DAT_00809c08 = 1;
        }
        if (DAT_00679e04) ((int(*)())DAT_00679e04)(); FUN_004073f0();
    } while (t <= n);
    gam_set(orig); return 0;
}

/* ---- Bink video playback (FUN_0043aa20): the decompiler mixed up the stack of this function (rectangles built on the caller's stack).  Arguments (read from the
   machine code): bink handle, callback "interrupted?", skippable, first frame (0-based), (unused), last frame.  The 1024x600 video surface DAT_0092f318 is
   blitted below the 84-pixel top bar of the back buffer, then flipped (twice, as the original). */
int _BinkGoto_12(), _BinkDoFrame_4(), _BinkCopyToBuffer_28(), _BinkNextFrame_4(), _BinkWait_4();
int PeekMessageA(), GetMessageA(), TranslateMessage(), DispatchMessageA();
extern int FUN_00409af0(), FUN_00439ce0();
void touch_video(int, int*); int touch_take_skip(void);
int FUN_0043aa20(int bnk, int cb, int skippable, int first, int unused, int last, int a7, int s0, int s1, int s2, int s3, int d0, int d1, int d2, int d3) {
    unsigned msg[8]; unsigned char desc[0x7c]; int* B = (int*)bnk; unsigned end = last + 1; int hr; int* vs; int* bb;
    unsigned rsrc[4], rdst[4];
    (void)unused; (void)a7; if (!bnk) return 0; rsrc[0] = s0; rsrc[1] = s1; rsrc[2] = s2; rsrc[3] = s3; rdst[0] = d0; rdst[1] = d1; rdst[2] = d2; rdst[3] = d3; native_dbg("bink loop", bnk); native_dbg("  first", first); native_dbg("  last", last);
    if (B[3] != first + 1) _BinkGoto_12(bnk, first + 1, 0);
    for (;;) {
        do {
            if (PeekMessageA(msg, 0, 0, 0, 0) && GetMessageA(msg, 0, 0, 0)) {
                TranslateMessage(msg);
                if (msg[1] == 0x1c && msg[2] == 0 && DAT_00892724) { FUN_00409af0(); DAT_00691130 = 1; }
                DispatchMessageA(msg);
            }
        } while (DAT_00892724 == 0);
        _BinkDoFrame_4(bnk);
        if (DAT_006f62f0) { FUN_00439ce0(); DAT_006f62f0 = 0; }
        vs = (int*)DAT_0092f318; bb = (int*)DAT_0074f498;
        memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
        hr = (**(code**)(*vs + 100))(vs, 0, desc, 1, 0);      /* Lock */
        if (hr < 0) return 0;
        _BinkCopyToBuffer_28(bnk, *(unsigned*)(desc + 0x24), *(unsigned*)(desc + 0x10), B[1], 0, 0, DAT_00a85934);
        hr = (**(code**)(*vs + 0x80))(vs, 0);      /* Unlock */
        if (hr < 0) return 0;
        { static int dn; if (dn++ % 40 == 0 && dn < 400) { unsigned sum = 0, q; unsigned char* sp = (unsigned char*)*(unsigned*)(desc + 0x24); unsigned pitch = *(unsigned*)(desc + 0x10); for (q = 0; q < pitch * 100; q++) sum += sp[q + pitch * 200]; native_dbg("bink w", B[0]); native_dbg("bink h", B[1]); native_dbg("pitch", pitch); native_dbg("fmt", DAT_00a85934); native_dbg("sum rows200-300", sum); native_dbg("frame", B[3]); } }
        (**(code**)(*bb + 0x14))(bb, rdst, vs, rsrc, 0x1000000, 0);      /* Blt */
        touch_video(skippable, bb);
        if (touch_take_skip()) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
        hr = touch_flip();      /* Flip */
        if (hr < 0) return 0;
        (**(code**)(*bb + 0x14))(bb, rdst, vs, rsrc, 0x1000000, 0);
        DAT_008be214 = 0; DAT_008be210 = B[3] - 1;
        if ((unsigned)B[3] >= end) return 0;
        _BinkNextFrame_4(bnk);
        while (_BinkWait_4(bnk)) ;
        if (((int(*)())cb)() && skippable) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
    }
}
void native_dbgs(const char* a, const char* v) { printf("DBG %s %s\n", a, v); }
const char* _BinkGetError_0(); const char* native_binkerr(void) { return _BinkGetError_0(); }

/* the second Bink loop (FUN_0043a840): one blit of the video surface below the top bar, flip, then the callback test (read from the machine code) */
int FUN_0043a840(int bnk, int cb, int skippable, int first, int unused, int last) {
    unsigned msg[8]; unsigned char desc[0x7c]; int* B = (int*)bnk; unsigned end = last + 1; int hr; int* vs; int* bb;
    unsigned rdst[4] = { 0, 84, 1024, 684 };
    (void)unused; if (!bnk) return 0; native_dbg("bink loop", bnk); native_dbg("  first", first); native_dbg("  last", last);
    if (B[3] != first + 1) _BinkGoto_12(bnk, first + 1, 0);
    for (;;) {
        do {
            if (PeekMessageA(msg, 0, 0, 0, 0) && GetMessageA(msg, 0, 0, 0)) {
                TranslateMessage(msg);
                if (msg[1] == 0x1c && msg[2] == 0 && DAT_00892724) { FUN_00409af0(); DAT_00691130 = 1; }
                DispatchMessageA(msg);
            }
        } while (DAT_00892724 == 0);
        _BinkDoFrame_4(bnk);
        if (DAT_006f62f0) { FUN_00439ce0(); DAT_006f62f0 = 0; }
        vs = (int*)DAT_0092f318; bb = (int*)DAT_0074f498;
        memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
        hr = (**(code**)(*vs + 100))(vs, 0, desc, 1, 0);
        if (hr < 0) return 0;
        _BinkCopyToBuffer_28(bnk, *(unsigned*)(desc + 0x24), *(unsigned*)(desc + 0x10), B[1], 0, 0, DAT_00a85934);
        hr = (**(code**)(*vs + 0x80))(vs, 0);
        if (hr < 0) return 0;
        (**(code**)(*bb + 0x14))(bb, rdst, vs, 0, 0x1000000, 0);
        touch_video(skippable, bb);
        if (touch_take_skip()) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
        hr = touch_flip();
        if (hr < 0) return 0;
        if (((int(*)())cb)() && skippable) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
        DAT_008be214 = 0; DAT_008be210 = B[3] - 1;
        if ((unsigned)B[3] >= end) return 0;
        _BinkNextFrame_4(bnk);
        while (_BinkWait_4(bnk)) ;
    }
}

/* the third Bink loop (FUN_0043ac00): the intro cinematic, with the iris fade (DAT_005d4fa4 = fade level) and the subtitle hooks.  Rectangles and logic read from the
   machine code: dest {0,84,1024,684}, source {0,0,1024,600}, both right edges become (128-level)*8 while fading. */
extern int FUN_00404ff0(), FUN_00440580(), FUN_00440850();
int FUN_0043ac00(int bnk, int cb, int skippable, int first, int a5, int last, int a7) {
    unsigned msg[8]; unsigned char desc[0x7c]; int* B = (int*)bnk; unsigned end = last + 1; int hr; int* vs; int* bb;
    int rdst[4], rsrc[4]; (void)a5; (void)a7; if (!bnk) return 0; native_dbg("bink loop C", bnk); native_dbg("  first", first); native_dbg("  last", last);
    rdst[0] = 0; rdst[1] = 84; rdst[2] = 1024; rdst[3] = 684; rsrc[0] = 0; rsrc[1] = 0; rsrc[2] = 1024; rsrc[3] = 600;
    if (B[3] != first + 1) _BinkGoto_12(bnk, first + 1, 0);
    for (;;) {
        unsigned char lvl; int hi, lo;
        do {
            if (PeekMessageA(msg, 0, 0, 0, 0) && GetMessageA(msg, 0, 0, 0)) {
                TranslateMessage(msg);
                if (msg[1] == 0x1c && msg[2] == 0 && DAT_00892724) { FUN_00409af0(); DAT_00691130 = 1; }
                DispatchMessageA(msg);
            }
        } while (DAT_00892724 == 0);
        _BinkDoFrame_4(bnk);
        if (DAT_006f62f0) { FUN_00439ce0(); DAT_006f62f0 = 0; }
        vs = (int*)DAT_0092f318; bb = (int*)DAT_0074f498;
        memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
        hr = (**(code**)(*vs + 100))(vs, 0, desc, 1, 0);
        if (hr < 0) return 0;
        _BinkCopyToBuffer_28(bnk, *(unsigned*)(desc + 0x24), *(unsigned*)(desc + 0x10), B[1], 0, 0, DAT_00a85934);
        hr = (**(code**)(*vs + 0x80))(vs, 0);
        if (hr < 0) return 0;
        { static int dn; if (dn++ < 6) { unsigned sum = 0, q; unsigned char* sp = (unsigned char*)*(unsigned*)(desc + 0x24); unsigned pitch = *(unsigned*)(desc + 0x10); for (q = 0; q < pitch * 100; q++) sum += sp[q + pitch * 200]; native_dbg("bink w", B[0]); native_dbg("bink h", B[1]); native_dbg("surf pitch", pitch); native_dbg("fmt flag", DAT_00a85934); native_dbg("sum rows200-300", sum); native_dbg("frame", B[3]); } }
        hi = *(int*)0x8be214; lo = *(int*)0x8be210; lvl = *(unsigned char*)0x5d4fa4;
        if (hi > 0 || (hi == 0 && (unsigned)lo > 0x889)) {
            if (lvl > 0) { rdst[2] = rsrc[2] = (128 - lvl) * 8; lvl--; *(unsigned char*)0x5d4fa4 = lvl; }
        } else if (hi > 0 || (hi == 0 && (unsigned)lo > 0x157)) {
            rdst[2] = rsrc[2] = (128 - lvl) * 8; if (lvl < 0x3f) { lvl++; *(unsigned char*)0x5d4fa4 = lvl; }
        }
        FUN_00404ff0(bb, 0);
        (**(code**)(*bb + 0x14))(bb, rdst, vs, rsrc, 0x1000000, 0);
        FUN_00440580(); FUN_00440850();
        touch_video(skippable, bb);
        if (touch_take_skip()) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
        hr = touch_flip();
        if (hr < 0) return 0;
        DAT_008be214 = 0; DAT_008be210 = B[3] - 1;
        if ((unsigned)B[3] >= end) return 0;
        _BinkNextFrame_4(bnk);
        while (_BinkWait_4(bnk)) ;
        if (((int(*)())cb)() && skippable) { if (DAT_009d47d5) FUN_00409af0(); return 0; }
    }
}

/* FUN_004053a0: the native pixel value of a COLORREF, found by writing it to pixel (0,0) of a surface through GDI and reading the surface back (Ghidra's locals
   for the locked surface description are wrongly overlaid).  Surface in param_1, COLORREF (or -1 = just read the pixel) in param_2. */
int GetPixel(), SetPixel();
int FUN_004053a0(int* surf, unsigned colorref) {
    unsigned char desc[0x7c]; int hr, hdc = 0; unsigned saved = 0, pixel = 0xffffffff, bits;
    if (colorref != 0xffffffff && (**(code**)(*surf + 0x44))(surf, &hdc) == 0) { saved = GetPixel(hdc, 0, 0); SetPixel(hdc, 0, 0, colorref); (**(code**)(*surf + 0x68))(surf, hdc); }
    memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
    hr = (**(code**)(*surf + 100))(surf, 0, desc, 1, 0);
    while (hr == (int)0x8876021c) hr = (**(code**)(*surf + 100))(surf, 0, desc, 1, 0);
    if (hr == 0) { pixel = **(unsigned**)(desc + 0x24); bits = *(unsigned*)(desc + 0x54); if (bits < 32) pixel &= (1u << bits) - 1; (**(code**)(*surf + 0x80))(surf, 0); }
    if (colorref != 0xffffffff && (**(code**)(*surf + 0x44))(surf, &hdc) == 0) { SetPixel(hdc, 0, 0, saved); (**(code**)(*surf + 0x68))(surf, hdc); }
    return pixel;
}
/* tests run unattended: a message box is logged and answered instead of blocking the game */
int MessageBoxA(void* h, const char* text, const char* caption, unsigned flags) { printf("MESSAGEBOX [%s] [%s] flags=%x\n", caption ? caption : "", text ? text : "", flags); return 1; }
void native_hit(const char* n) { static struct { const char* n; int c; } t[64]; int i; for (i = 0; i < 64 && t[i].n; i++) if (t[i].n == n || !strcmp(t[i].n, n)) break; if (i == 64) return; if (!t[i].n) t[i].n = n; if (t[i].c++ < 3) printf("HIT %s #%d\n", n, t[i].c); }
/* the whole game is paced by one 10 ms multimedia timer: RUNAWAY_SPEED=N makes it tick N times faster (test runs only; default 1) */
unsigned __stdcall GetEnvironmentVariableA(const char*, char*, unsigned);
int native_period(void) { char v[8] = {0}; int s = 0, i; if (GetEnvironmentVariableA("RUNAWAY_SPEED", v, 8)) for (i = 0; v[i] >= '0' && v[i] <= '9'; i++) s = s * 10 + v[i] - '0'; if (s < 1) s = 1; if (s > 10) s = 10; printf("timer period %d ms\n", 10 / s); return 10 / s; }
/* the game warps the SYSTEM cursor (FUN_00439790): scripted test runs must not move the user's mouse */
extern int native_no_pause; unsigned __stdcall GetTickCount(void); extern unsigned native_t0;
void* __stdcall LoadLibraryA(const char*); void* __stdcall GetProcAddress(void*, const char*);
int touch_unmap(int*, int*);
static int t_hidden(void);      /* native_touch.c */
int SetCursorPos(int x, int y) { static int (__stdcall *f)(int, int); if (native_no_pause || t_hidden()) return 1; touch_unmap(&x, &y); if (!f) f = (int (__stdcall *)(int, int))GetProcAddress(LoadLibraryA("user32.dll"), "SetCursorPos"); return f ? f(x, y) : 0; }

// hand: FUN_004054d0   (in the touch layer)
#include "native_touch.c"
#include "native_selftest.c"

/* FUN_0042e750: time/distance of a walk between two points. Ghidra lost the arguments of the second call through the function pointer and the float store of the distance, so it is written from the disassembly */
int FUN_0042e750(int p1, int p2, int p3, int p4, int p5) {
    int ax = (short)p2 - (short)p4, ay = (short)p3 - (short)p5, u3, u6, lo, t; float d; double q;
    unsigned ux, uy;
    if (ax < 0) ax = -ax; if (ay < 0) ay = -ay;
    ux = (unsigned)ax & 0xffff; uy = (unsigned)ay & 0xffff;
    if ((char)p1 == 2 || (char)p1 == 6) d = (float)(int)ux;
    else if ((char)p1 == 0 || (char)p1 == 4) d = (float)(int)uy;
    else d = (float)native_sqrt((double)(int)(ux * ux + uy * uy));
    u3 = ((int(*)(int, int))DAT_00ac7aa4)(p2, p3);
    u6 = ((int(*)(int, int))DAT_00ac7aa4)(p4, p5);
    q = (double)d / ((double)(float)((u6 & 0xffff) + (u3 & 0xffff)) * (double)*(float*)0x5a66ac * (double)*(unsigned char*)(0xac6420 + (signed char)p1) * (double)*(float*)0x5a66a8);
    t = (int)(long long)q; lo = t & 0xffff;
    if (q - (double)lo > *(double*)0x5a6520) t++;
    return (short)t;
}

/* the "alpha" table of FUN_0040e050 (0x1c7 rows of 0x206 bytes). The running value lives in an x87 register at full 80-bit precision and goes through the C runtime's __ftol at 0x592af8: written with the same instructions */
void native_alpha_table(void) {
    unsigned char* tab = (unsigned char*)0x858920; float c = *(float*)0x5a652c; int ebp, ebx = 0x206, cnt;
    for (ebp = 0x40, cnt = 0x1c7; cnt; cnt--, ebp++, ebx += 0x206) {
        int d = ebp - 0x3f, i = 0, esi; float f1;
        __asm { fild d
                fdivr c
                fst f1 }
        if (ebp > 0) {
            esi = 0;
            do {
                int t, m;
                __asm { fld st(0)
                        mov eax, 0x592af8
                        call eax
                        mov t, eax }
                tab[ebx + esi] = (unsigned char)t; m = t & 0xff; i++;
                __asm { fisub m }
                esi = i & 0xffff;
                __asm { fadd f1 }
            } while (esi < ebp);
        }
        __asm { fstp st(0) }
    }
}
double native_sq(double x) { return x * x; }

int _chmod(const char*, int);
int FUN_00592b20(const char* p, int mode) { return _chmod(p, mode); }      /* the C runtime _chmod (used by FUN_00420370 to make the save files writable) */

int native_vtmp[4];      /* scratch for FUN_00408e70 (vector helper) results: the original used a stack temporary, the pointer is consumed at once */

/* gamma fades (IDirectDrawGammaControl at DAT_006db460: vtable +0xc GetGammaRamp, +0x10 SetGammaRamp). The callers pass the number of steps (0x19). The decompiler lost the argument and merged the stack arrays. */
extern int FUN_00405030();
typedef int (__stdcall *gamma_fn)(void*, unsigned, void*);
#define GAMMA_GET(r) ((gamma_fn)(*(void***)DAT_006db460)[3])((void*)DAT_006db460, 0, (r))
#define GAMMA_SET(r) ((gamma_fn)(*(void***)DAT_006db460)[4])((void*)DAT_006db460, 0, (r))
int FUN_00402010(int steps) {      /* fade the screen to white: add (0xffff - saved)/steps to the ramp each step, then everything 0xffff */
    unsigned short saved[768], cur[768]; unsigned short bp = (unsigned short)steps, t = 0; int i, c;
    if (!DAT_00a0db68) { FUN_00405030(1); if (DAT_00679e04) ((int(*)())DAT_00679e04)(); return 0; }
    GAMMA_GET(saved);
    do {
        if (DAT_00809c08 == 2) {
            if (t < bp) { GAMMA_GET(cur); for (c = 0; c < 3; c++) for (i = 0; i < 256; i++) cur[c * 256 + i] = (unsigned short)(cur[c * 256 + i] + (0xffff - saved[c * 256 + i]) / (int)bp); GAMMA_SET(cur); }
            t++; DAT_00809c08 = 1;
        }
        if (DAT_00679e04) ((int(*)())DAT_00679e04)();
        FUN_004073f0();
    } while (t <= bp);
    memset(cur, 0xff, sizeof cur); GAMMA_SET(cur);
    return 0;
}
int FUN_00402160(int steps) {      /* fade back from white to the picture ramp stored at 0x92e4c0 */
    unsigned short cur[768], *tbl = (unsigned short*)0x92e4c0; unsigned short bp = (unsigned short)steps, t = 0; int i, c;
    if (!DAT_00a0db68) { if (DAT_00679e04) ((int(*)())DAT_00679e04)(); return 0; }
    memset(cur, 0xff, sizeof cur); GAMMA_SET(cur);
    do {
        if (DAT_00809c08 == 2) {
            if (t < bp) { GAMMA_GET(cur); for (c = 0; c < 3; c++) for (i = 0; i < 256; i++) cur[c * 256 + i] = (unsigned short)(cur[c * 256 + i] - (0xffff - tbl[c * 256 + i]) / (int)bp); GAMMA_SET(cur); }
            t++; DAT_00809c08 = 1;
        }
        if (DAT_00679e04) ((int(*)())DAT_00679e04)();
        FUN_004073f0();
    } while (t <= bp);
    GAMMA_SET(tbl);
    return 0;
}

/* one video frame to the back buffer rectangle (0,84)-(1024,684), then flip: the original keeps the rectangle in a local array the decompiler lost */
int FUN_0043ae80(int bnk, int frame) {
    unsigned char desc[0x7c]; int* B = (int*)bnk; int* vs; int* bb; unsigned rect[4] = { 0, 0x54, 0x400, 0x2ac };
    if (!DAT_00892724) return 0;
    if (B[3] != frame + 1) _BinkGoto_12(bnk, frame + 1, 0);
    _BinkDoFrame_4(bnk);
    memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
    vs = (int*)DAT_0092f318; bb = (int*)DAT_0074f498;
    if ((**(code**)(*vs + 100))(vs, 0, desc, 1, 0) < 0) return 0;
    _BinkCopyToBuffer_28(bnk, *(unsigned*)(desc + 0x24), *(unsigned*)(desc + 0x10), B[1], 0, 0, DAT_00a85934 | 0x80000000);
    if ((**(code**)(*vs + 0x80))(vs, 0) < 0) return 0;
    (**(code**)(*bb + 0x14))(bb, rect, vs, 0, 0x1000000, 0);
    touch_flip();
    return 0;
}

/* the line of dialogue being said (phrase id word at 0x74fd10, voice byte 0x74fd12, character byte 0x74fd13, sub id word 0x74fd14): looks the phrase up in a table of 5-byte records (word, byte, word).
   The decompiler merged these fields into overlapping variables. */
#define HW(a) (*(unsigned short*)(a))
#define HB(a) (*(unsigned char*)(a))
#define HD(a) (*(unsigned*)(a))
extern int FUN_00412b10(), FUN_00412ec0(), FUN_00413720(), FUN_00416080(), FUN_00412840(), FUN_004aa2c0(), FUN_00409070();
int FUN_004139b0(int m, int phrase, int sub) {
    unsigned char mode = (unsigned char)m, cl = HB(0x74fd13); unsigned short ax; char msg[0x64]; char num[20]; unsigned rec;
    if (mode == 2 && cl == 0) {
        if (HB(0x6d62d0) == 0) return 0;
        HB(0x6d62d0) = 0; return FUN_00412b10(0);
    }
    if (mode == 2) { HW(0x74fd10)++; HW(0x74fd14)++; }
    else if (mode == 1) {
        rec = 0xa0e600 + ((phrase & 0xffff) * 100 + (sub & 0xff)) * 5;
        HW(0x74fd10) = HW(rec); cl = HB(rec + 2); HB(0x74fd13) = cl; HW(0x74fd14) = HW(rec + 3);
        HD(0x6db2ac) = HD(0x892714) ? HD(0x5ffc84) : HD(0x5ffc94);
    } else if (mode == 0) {
        rec = 0x6d62e0 + ((phrase & 0xffff) * 10 + (sub & 0xff)) * 5;
        HW(0x74fd10) = HW(rec); cl = HB(rec + 2); HB(0x74fd13) = cl; HW(0x74fd14) = HW(rec + 3);
        HD(0x6db2ac) = HD(0x5ffc84);
    }
    if (HW(0x74fd10) == 0xffff) {      /* phrase not found: the error text is the phrase said */
        unsigned short who = HW(0x6d68bc); char* dst;
        memcpy(msg, (char*)0x5c35e8, 20);
        sprintf(num, "%d", phrase & 0xffff); strcat(msg, num);
        strcat(msg, (char*)0x5c35e4);
        sprintf(num, "%d", sub & 0xff); strcat(msg, num);
        dst = (char*)0x5ffca0 + who * 0x141; strcpy(dst, msg);
        HW(0x74fd10) = who; HW(0x74fd14) = HW(0x6d68bf); cl = HB(0x6d68be);
    }
    ax = HW(0x6d68bf);
    if (mode == 2) { if (HD(0x5e2270)) HW(0x74fd14) = ax; }
    else if (HW(0x74fd14) == 0xffff) { HW(0x74fd14) = ax; HD(0x5e2270) = 1; }
    else HD(0x5e2270) = 0;
    HB(0x74fd13) = (unsigned char)(cl - 1);
    HB(0x74fd12) = (unsigned char)FUN_00412ec0(0, HW(0x74fd10));
    FUN_00413720(0, HW(0x74fd10), HW(0x74fd14));
    HB(0x6d62d0) = 1; HB(0x8fe90d) = 0; HB(0xa6a46a) = 0; HB(0xac64ac) = 0; HB(0x80b48c) = 0; HB(0x9d47d5) = 0;
    if (HB(0xa85980)) FUN_00416080();
    if (HB(0xa35fa3)) FUN_00412840(0xb, HD(0x74fd10), HW(0x74fd14), 0);
    if (HB(0xa35fa3) < 2) {
        int* v; int p10, p11, p12; float f; unsigned fb;
        if (mode != 2) FUN_004aa2c0(1);
        p10 = HD(0x80b480); p11 = HD(0x80b484); p12 = HD(0x80b488);
        f = (float)((int)(short)HW(0x691134) + 0x200); memcpy(&fb, &f, 4);
        v = (int*)FUN_00408e70((unsigned*)native_vtmp, fb, 0, 0x40000000);
        return FUN_00409070(2, 0, 3, HW(0x74fd14), 100, 0, v[0], v[1], v[2], p10, p11, p12);
    }
    return 0;
}

/* the same for the second voice (state at 0x5ffbe8..0x5ffbec), with a fourth argument handed to FUN_00412840 */
int FUN_00414110(int m, int phrase, int sub, int extra) {
    unsigned char mode = (unsigned char)m, cl = HB(0x5ffbeb); unsigned short ax; char msg[0x64]; char num[20]; unsigned rec;
    if (mode == 2 && cl == 0) {
        if (HB(0x5ffbe0) == 0) return 0;
        HB(0x5ffbe0) = 0; return FUN_00412b10(1);
    }
    if (mode == 2) { HW(0x5ffbe8)++; HW(0x5ffbec)++; }
    else if (mode == 1) {
        rec = 0xa0e600 + ((phrase & 0xffff) * 100 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x892714) ? HD(0x5ffc84) : HD(0x5ffc94);
    } else if (mode == 0) {
        rec = 0x6d62e0 + ((phrase & 0xffff) * 10 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x5ffc84);
    }
    if (HW(0x5ffbe8) == 0xffff) {
        unsigned short who = HW(0x6d68bc); char* dst;
        memcpy(msg, (char*)0x5c35e8, 20);
        sprintf(num, "%d", phrase & 0xffff); strcat(msg, num);
        strcat(msg, (char*)0x5c35e4);
        sprintf(num, "%d", sub & 0xff); strcat(msg, num);
        dst = (char*)0x5ffca0 + who * 0x141; strcpy(dst, msg);
        HW(0x5ffbe8) = who; HW(0x5ffbec) = HW(0x6d68bf); cl = HB(0x6d68be);
    }
    ax = HW(0x6d68bf);
    if (mode == 2) { if (HD(0x5e2274)) HW(0x5ffbec) = ax; }
    else if (HW(0x5ffbec) == 0xffff) { HW(0x5ffbec) = ax; HD(0x5e2274) = 1; }
    else HD(0x5e2274) = 0;
    HB(0x5ffbeb) = (unsigned char)(cl - 1);
    HB(0x5ffbea) = (unsigned char)FUN_00412ec0(1, HW(0x5ffbe8));
    FUN_00413720(1, HW(0x5ffbe8), HW(0x5ffbec));
    HB(0x5ffbe0) = 1; HB(0xa6a46a) = 0; HB(0xac64ac) = 0; HB(0x80b48c) = 0; HB(0x9d47d5) = 0;
    if (HB(0xa35fa3)) FUN_00412840(extra, HD(0x5ffbe8), HW(0x5ffbec), 1);
    if (HB(0xa35fa3) < 2) {
        int* v; int p10, p11, p12; float f; unsigned fb;
        if (mode != 2) FUN_004aa2c0(1);
        p10 = HD(0x80b480); p11 = HD(0x80b484); p12 = HD(0x80b488);
        f = (float)((int)(short)HW(0x691134) + 0x200); memcpy(&fb, &f, 4);
        v = (int*)FUN_00408e70((unsigned*)native_vtmp, fb, 0, 0x40000000);
        return FUN_00409070(2, 0, 4, HW(0x5ffbec), 100, 0, v[0], v[1], v[2], p10, p11, p12);
    }
    return 0;
}

/* draw a line of text into the 16-bit text surface number `surf` (28 rows of 1024 pixels at 0x74fd40), glyph by glyph from the font tables.
   Glyph record (5 bytes at 0x92da00): dword = first pixel index (low word) | y offset (byte 2) | height (byte 3), then the width byte.
   The decompiler tangled the record dword and the pixel counter in one variable. */
extern int FUN_00412570(), FUN_00412d70(), FUN_004048d0();
int FUN_00417290(int x_, int surf_, int colour_, char* s, int centre_, int len_, int hi_start_, int hi_len_, int hi_colour_, int font_) {
    short x = (short)x_; unsigned char surf = (unsigned char)surf_, colour = (unsigned char)colour_, centre = (unsigned char)centre_, len = (unsigned char)len_;
    unsigned char hi_start = (unsigned char)hi_start_, hi_colour = (unsigned char)hi_colour_, font = (unsigned char)font_; unsigned hi_len = (unsigned)hi_len_ & 0xff;
    unsigned char* chars = (unsigned char*)0x5a6310; unsigned char* gl = (unsigned char*)0x92da00; unsigned char* pix = (unsigned char*)0x8be220;
    unsigned short sx = 0, cur; unsigned char n; int i;
    memset((char*)0x74fd40 + (unsigned)surf * 0x800, 0, 0xe000);
    memset((char*)0x5e2360, 0, 0x7000);
    if (centre) { unsigned short w = (unsigned short)FUN_00412d70(s, font); x = (short)(x - (w >> 1)); }
    if (len == 0xff) len = (unsigned char)strlen(s);
    n = 0; i = 0;
    for (; n < len; n++, i++) {
        if (s[i] == 0x20) { sx = (unsigned short)(sx + *(unsigned char*)(0x5a6414 + font)); continue; }
        {
            unsigned char colr = colour; unsigned prevd = 0xffff, d; unsigned char prevw = 0, w; unsigned recno; unsigned char row, col, ho, hh; unsigned idx0;
            if (hi_start <= n && i < (int)(hi_start + hi_len)) colr = hi_colour;
            if (i > 0 && s[i - 1] != 0x20) { recno = (chars[(unsigned char)s[i - 1]] + (unsigned)font * 0xb5) * 5; prevd = *(unsigned*)(gl + recno); prevw = gl[recno + 4]; }
            recno = (chars[(unsigned char)s[i]] + (unsigned)font * 0xb5) * 5; d = *(unsigned*)(gl + recno); w = gl[recno + 4];
            if (*(int*)0x92f330 == 0 || (short)d != *(short*)(gl + (*(unsigned char*)0x5a636f + (unsigned)font * 0xb5) * 5))
                cur = (unsigned short)FUN_00412570(d, w, prevd, prevw, (short)sx, font);
            else cur = (unsigned short)(sx - 4);
            hh = (unsigned char)(d >> 24); ho = (unsigned char)(d >> 16); idx0 = d & 0xffff;
            for (row = 0; row < hh; row++)
                for (col = 0; col < w; col++) {
                    unsigned char v = pix[(unsigned)font * 0xd41c + ((idx0 + (unsigned)row * w + col) & 0xffff)];
                    if (v < 0x11) {
                        unsigned off = col + (unsigned)(row + ho) * 0x400; signed char* depth = (signed char*)0x5e2360 + off + cur;
                        if ((int)*depth < (int)v) {
                            *depth = (signed char)v;
                            *(unsigned short*)(0x74fd40 + (((unsigned short)(cur + x) + col + (unsigned)(row + ho + surf) * 0x400) * 2)) =
                                *(unsigned short*)(0x9515e0 + (v + (*(unsigned char*)0x80b490 + (unsigned)colr * 2) * 0x11) * 2);
                        }
                    }
                }
            sx = (unsigned short)(cur + w);
        }
    }
    return FUN_004048d0(surf, 1);
}

/* the same lookup with the position vector given by the caller (the third voice) */
int FUN_00414870(int m, int phrase, int sub, int extra, int p5, int p6, int p7, int p8, int p9, int p10) {
    unsigned char mode = (unsigned char)m, cl = HB(0x5ffbeb); unsigned short ax; char msg[0x64]; char num[20]; unsigned rec;
    if (mode == 2 && cl == 0) {
        if (HB(0x5ffbe0) == 0) return 0;
        HB(0x5ffbe0) = 0; return FUN_00412b10(1);
    }
    if (mode == 2) { HW(0x5ffbe8)++; HW(0x5ffbec)++; }
    else if (mode == 1) {
        rec = 0xa0e600 + ((phrase & 0xffff) * 100 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x892714) ? HD(0x5ffc84) : HD(0x5ffc94);
    } else if (mode == 0) {
        rec = 0x6d62e0 + ((phrase & 0xffff) * 10 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x5ffc84);
    }
    if (HW(0x5ffbe8) == 0xffff) {
        unsigned short who = HW(0x6d68bc); char* dst;
        memcpy(msg, (char*)0x5c35e8, 20);
        sprintf(num, "%d", phrase & 0xffff); strcat(msg, num);
        strcat(msg, (char*)0x5c35e4);
        sprintf(num, "%d", sub & 0xff); strcat(msg, num);
        dst = (char*)0x5ffca0 + who * 0x141; strcpy(dst, msg);
        HW(0x5ffbe8) = who; HW(0x5ffbec) = HW(0x6d68bf); cl = HB(0x6d68be);
    }
    ax = HW(0x6d68bf);
    if (mode == 2) { if (HD(0x5e2274)) HW(0x5ffbec) = ax; }
    else if (HW(0x5ffbec) == 0xffff) { HW(0x5ffbec) = ax; HD(0x5e2274) = 1; }
    else HD(0x5e2274) = 0;
    HB(0x5ffbeb) = (unsigned char)(cl - 1);
    HB(0x5ffbea) = (unsigned char)FUN_00412ec0(1, HW(0x5ffbe8));
    FUN_00413720(1, HW(0x5ffbe8), HW(0x5ffbec));
    HB(0x5ffbe0) = 1; HB(0xa6a46a) = 0; HB(0xac64ac) = 0; HB(0x80b48c) = 0; HB(0x9d47d5) = 0;
    if (HB(0xa35fa3)) FUN_00412840(extra, HD(0x5ffbe8), HW(0x5ffbec), 1);
    if (HB(0xa35fa3) < 2) {
        if (mode != 2) FUN_004aa2c0(1);
        return FUN_00409070(2, 0, 4, HW(0x5ffbec), 100, 0, p5, p6, p7, p8, p9, p10);
    }
    return 0;
}

/* the third voice without the sound hand-over calls */
int FUN_00414c10(int m, int phrase, int sub, int extra, int p5, int p6, int p7, int p8, int p9, int p10) {
    unsigned char mode = (unsigned char)m, cl = HB(0x5ffbeb); unsigned short ax; char msg[0x64]; char num[20]; unsigned rec;
    if (mode == 2 && cl == 0) {
        if (HB(0x5ffbe0) == 0) return 0;
        HB(0x5ffbe0) = 0; return 0;
    }
    if (mode == 2) { HW(0x5ffbe8)++; HW(0x5ffbec)++; }
    else if (mode == 1) {
        rec = 0xa0e600 + ((phrase & 0xffff) * 100 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x892714) ? HD(0x5ffc84) : HD(0x5ffc94);
    } else if (mode == 0) {
        rec = 0x6d62e0 + ((phrase & 0xffff) * 10 + (sub & 0xff)) * 5;
        HW(0x5ffbe8) = HW(rec); cl = HB(rec + 2); HB(0x5ffbeb) = cl; HW(0x5ffbec) = HW(rec + 3);
        HD(0x6db2b0) = HD(0x5ffc84);
    }
    if (HW(0x5ffbe8) == 0xffff) {
        unsigned short who = HW(0x6d68bc); char* dst;
        memcpy(msg, (char*)0x5c35e8, 20);
        sprintf(num, "%d", phrase & 0xffff); strcat(msg, num);
        strcat(msg, (char*)0x5c35e4);
        sprintf(num, "%d", sub & 0xff); strcat(msg, num);
        dst = (char*)0x5ffca0 + who * 0x141; strcpy(dst, msg);
        HW(0x5ffbe8) = who; HW(0x5ffbec) = HW(0x6d68bf); cl = HB(0x6d68be);
    }
    ax = HW(0x6d68bf);
    if (mode == 2) { if (HD(0x5e2274)) HW(0x5ffbec) = ax; }
    else if (HW(0x5ffbec) == 0xffff) { HW(0x5ffbec) = ax; HD(0x5e2274) = 1; }
    else HD(0x5e2274) = 0;
    HB(0x5ffbeb) = (unsigned char)(cl - 1);
    HB(0x5ffbea) = (unsigned char)FUN_00412ec0(1, HW(0x5ffbe8));
    FUN_00413720(1, HW(0x5ffbe8), HW(0x5ffbec));
    HB(0x5ffbe0) = 1; HB(0xa6a46a) = 0; HB(0xac64ac) = 0; HB(0x80b48c) = 0; HB(0x9d47d5) = 0;
    if (HB(0xa35fa3) < 2) {
        if (mode != 2) FUN_004aa2c0(1);
        return FUN_00409070(2, 0, 4, HW(0x5ffbec), 100, 0, p5, p6, p7, p8, p9, p10);
    }
    return 0;
}

/* volume of a 3D effect derived from the word at 0x8fe93d (what the original computes with a multiply-by-reciprocal before pushing the call argument) */
int native_vol8fe93d(void) {
    int ecx = (int)(*(unsigned short*)0x8fe93d) * 100; int e = (int)(((long long)(int)0x90090091 * (long long)ecx) >> 32) + ecx;
    e >>= 8; return e + (int)((unsigned)e >> 31);
}

/* 3D sound effect: kind 1..7 (two sound buffers per kind, one picked at random), position (3), listener/velocity (3), volume percent.  The decompiler saw only 4 of the 8 arguments. */
extern int FUN_00590ad0(), FUN_0040a320();
typedef int (__stdcall *dsfn)();
#define DSV(p, o) (*(dsfn*)(*(unsigned*)(p) + (o)))
int FUN_0040a200(int kind_, int a2, int a3, int a4, int a5, int a6, int a7, int vol) {
    signed char kind = (signed char)kind_; int idx; unsigned s, p; int base, x, r;
    if (kind <= 0 || kind > 7) { FUN_0040a320(); return 0; }
    r = FUN_00590ad0() & 0x80000001; if (r < 0) r = ((r - 1) | 0xfffffffe) + 1;
    idx = (signed char)((char)r + (char)(kind * 2) - 2);
    s = *(unsigned*)(0xa67ae0 + idx * 4); p = *(unsigned*)(0xac6440 + idx * 4);
    DSV(s, 0x48)(s);                                    /* Stop */
    DSV(p, 0xc)(p, (void*)0x9d4440);                    /* GetAllParameters */
    *(int*)0x9d4444 = a2; *(int*)0x9d4448 = a3; *(int*)0x9d444c = a4; *(int*)0x9d4450 = a5; *(int*)0x9d4454 = a6; *(int*)0x9d4458 = a7;
    DSV(p, 0x30)(p, (void*)0x9d4440, 0);                /* SetAllParameters */
    base = *(int*)0x809c0c; x = base < 0 ? -base : base;
    DSV(s, 0x3c)(s, base - (int)(x * (100 - (vol & 0xff))) / 100 - 4000);      /* SetVolume */
    DSV(s, 0x34)(s, 0);                                 /* SetCurrentPosition */
    DSV(s, 0x30)(s, 0, 0, 0);                           /* Play */
    return 0;
}

/* word-wrap the phrase (phrase, sub) of the second voice table into lines of at most the screen width, written 130 bytes apart from 0xa0dbc0 + 130*line_base; returns the number of lines.
   The decompiler had merged the glyph record variables (current/previous) into overlapping ones. */
extern int FUN_00412c20();
int FUN_0040ae70(int p1, int p2, int line_base, int font_) {
    unsigned char font = (unsigned char)font_; unsigned FO = (unsigned)font * 181; unsigned char* tbl = (unsigned char*)0x5a6210; char* S; short len; unsigned maxw, total; unsigned char nl, cnt = 0, line = 0;
    short i = 0, ls = 0, x = 0; unsigned cur_d = 0, prev_d = 0; unsigned char cur_w = 0, prev_w = 0; int fd;
    #define REC(ch) (0x92da00 + (tbl[(unsigned char)(ch)] + FO) * 5)
    maxw = (0x400 - *(unsigned char*)(0x92da04 + (*(unsigned char*)0x5a628e + FO) * 5)) & 0xffff;
    S = (char*)(0x5ffca0 + (int)*(short*)(0xa0e600 + ((p1 & 0xff) * 100 + (p2 & 0xff)) * 5) * 0x141);
    len = (short)strlen(S);
    total = (unsigned short)FUN_00412c20(S, font);
    nl = (unsigned char)(total / maxw + 1); if (total % maxw == 0) nl--;
    cur_d = 0xffff;
    if (nl == 0) return nl;
    do {
        short ii = i; char c = S[ii];
        cnt++;
        if (c == 0x20) { cur_d = (cur_d & 0xffff0000u) | 0xffff; x = (short)(x + *(unsigned char*)(0x5a6414 + font)); }
        else {
            if ((unsigned short)cur_d == 0xffff) { prev_d = cur_d; prev_w = cur_w; }
            else { unsigned r = REC(S[ii - 1]); prev_d = *(unsigned*)r; prev_w = *(unsigned char*)(r + 4); }
            { unsigned r = REC(c); cur_d = *(unsigned*)r; cur_w = *(unsigned char*)(r + 4); }
            if (cnt > 1) x = (short)FUN_00412570(cur_d, cur_w, prev_d, prev_w, x, font);
            x = (short)(x + cur_w);
        }
        if (ii == len - 1 && (short)x <= (int)maxw) {
            char* dst = (char*)(0xa0dbc0 + ((unsigned)line + (line_base & 0xff)) * 0x82);
            memcpy(dst, S + ls, cnt); dst[cnt] = 0; cnt = 0; cur_d = (cur_d & 0xffff0000u) | 0xffff; line++;
        } else if ((short)x > (int)maxw) {
            char* dst;
            do {
                char ch = S[(short)i];
                if (ch == 0x20) { cur_d = (cur_d & 0xffff0000u) | 0xffff; x = (short)(x - *(unsigned char*)(0x5a6414 + font)); }
                else {
                    if ((unsigned short)cur_d == 0xffff) { prev_d = cur_d; prev_w = cur_w; }
                    else if (S[(short)i - 1] == 0x20) prev_d = (prev_d & 0xffff0000u) | 0xffff;
                    else { unsigned r = REC(S[(short)i - 1]); prev_d = *(unsigned*)r; prev_w = *(unsigned char*)(r + 4); }
                    { unsigned r = REC(ch); cur_d = *(unsigned*)r; cur_w = *(unsigned char*)(r + 4); }
                    if (cnt > 1) x = (short)(x * 2 - (short)FUN_00412570(cur_d, cur_w, prev_d, prev_w, x, font));
                    x = (short)(x - cur_w);
                }
                i--; cnt--;
            } while ((short)x > (int)maxw || S[(short)i] != 0x20);
            dst = (char*)(0xa0dbc0 + ((unsigned)line + (line_base & 0xff)) * 0x82);
            memcpy(dst, S + ls, cnt); dst[cnt] = 0; cnt = 0; cur_d = (cur_d & 0xffff0000u) | 0xffff; x = 0;
            i++; ls = i; line++;
        } else i++;
    } while (line < nl);
    (void)fd;
    return nl;
}

/* lay out the captions of the phrase for the current scene: up to 8 slots of 7 bytes at 0xac64c0, each wrapped by FUN_0040ae70 into the line buffers at 0xa0dbc0;
   the first line of each phrase gets the 2-byte prefix string at 0x5c32e0.  More than 6 lines: the original beeps and sleeps (pointers to the API at 0x5a6180 / 0x5a6044). */
extern int FUN_0040b2b0();
int FUN_0040b680(int phrase) {
    unsigned char bl = 0, k; int i;
    HD(0xa83c80) = 0; HD(0xa83c84) = 0; HW(0xa83c88) = 0; HB(0xac6429) = 0; HB(0x6f6300) = 0; HB(0x5ffbe1) = 0;
    for (i = 0; i < 10; i++) *(char*)(0xa0dbc0 + i * 0x82) = *(char*)0x5c8a3c;
    for (k = 0; k < 8; k++) {
        unsigned rec = 0xac64c0 + (k + ((unsigned)HB(0x951590) + (unsigned)HB(0xa8595d) * 10) * 8) * 7;
        if (HB(rec) != 0) {
            unsigned char nl, cl;
            if (HB(rec + 6) != 0xff) HB(0x5ffbe1)++;
            HB(0x6f6300)++;
            nl = (unsigned char)FUN_0040ae70(phrase, HB(rec + 3), bl, 0);
            bl = HB(0xac6429);
            for (cl = 0; cl < nl; cl++) {
                if (cl == 0) {
                    char tmp[200]; char* dest = (char*)(0xa0dbc0 + (unsigned)bl * 0x82);
                    *(unsigned short*)tmp = *(unsigned short*)0x5c32e0;
                    strcat(tmp, dest); strcpy(dest, tmp);
                }
                HB(0xa83c80 + bl) = k; bl++; HB(0xac6429) = bl;
            }
        }
    }
    if (HB(0x5ffbe1) > 0) FUN_0040b2b0(0xff, 0);
    if (HB(0x6f6300) > 6) {
        typedef int (__stdcall *api1)(int); api1 a = *(api1*)0x5a6180, b = *(api1*)0x5a6044;
        a(-1); b(0xc8); a(-1); b(0xc8); a(-1); a(-1); b(0xc8); a(-1); b(0xc8); a(-1); a(-1); b(0xc8); a(-1); b(0xc8); a(-1);
    }
    return 0;
}

/* sound effect `arg` at the position stored at 0x691120; the first argument is the decompiler's stray ECX (the original is cdecl with one argument) */
int FUN_0040add0(int ecx_unused, int arg) {
    int local = 0; (void)ecx_unused;
    switch (HB(0x5ffbc1)) {
    case 0: local = 1; HB(0x67bf1c) = 3; break;
    case 1: case 3: local = 0; HB(0x67bf5a) = 3; break;
    default: break;
    }
    return FUN_00409070(0, 0, local, arg, 100, 0, HD(0x691120), HD(0x691124), HD(0x691128), HD(0x80b480), HD(0x80b484), HD(0x80b488));
}

/* start a streamed sound on channel p3 (0..6): read the first block of the sound file into the DirectSound buffer, set the volume, play it looping.
   p1 selects where the sound comes from (0: table at 0x6db100, 1: the second table, 2: 0x80b4a0/0x67c100, 3: 0xa69140), p2/p3 are adjusted for the music channels,
   p4 the sound id, p5 volume percent, p6 loop flag, p7..p12 the 3D position / velocity.  Rewritten from the asm: the decompiler tangled the Lock() out-parameters with the arguments. */
extern int FUN_00408f60(), FUN_00408fa0(), FUN_004099e0(), FUN_005903c0(), FUN_00590700();
#define SLOT(s) ((s) * 0x3e)
int FUN_00409070(int p1, int p2, int p3, int p4, int p5, int p6, int p7, int p8, int p9, int p10, int p11, int p12) {
    unsigned s, e;   /* e: slot byte offset */
    unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0; int hr; unsigned buf; unsigned chan;
    switch (p1 & 0xff) {
    case 0:
        if ((p2 & 0xff) == 1) {
            if (HB(0x67bf1c) != 0) { HB(0x67bf1c) = 3; p3 = (p3 & ~0xff) | 1; HB(0x67bf3e) = 0; p2 = (p2 & ~0xff) | 1; }
            else if (HB(0x67bf5a) != 0) { HB(0x67bf5a) = 3; p3 = p3 & ~0xff; HB(0x67bf00) = 0; p2 = (p2 & ~0xff) | 1; }
            else { p3 = p3 & ~0xff; HB(0x67bf00) = 0; p2 = p2 & ~0xff; }
        }
        e = SLOT(p3 & 0xff);
        { unsigned o = (p4 & 0xffff) * 4; unsigned a = HD(0x6db100 + o), b = HD(0x6db104 + o); HD(0x67bf04 + e) = b - a; HD(0x67bf14 + e) = a; }
        break;
    case 1:
        p3 = (p3 & ~0xff) | 2; HB(0x67bf7c) = 0;
        if (HB(0x67bf98) != 0) FUN_004099e0(2);
        { unsigned o = (p4 & 0xffff) * 4; unsigned a = HD(0x6db100 + o), b = HD(0x6db104 + o); HD(0x67bf80) = b - a; HD(0x67bf90) = a; }
        break;
    case 2:
        e = SLOT(p3 & 0xff);
        if (HB(0x67bf1c + e) != 0) FUN_004099e0(p3);
        HB(0x67bf00 + e) = 0;
        { unsigned o = (p4 & 0xffff) * 4; HD(0x67bf04 + e) = HD(0x80b4a0 + o); HD(0x67bf14 + e) = HD(0x67c100 + o); }
        break;
    case 3:
        e = SLOT(p3 & 0xff);
        if (HB(0x67bf1c + e) != 0) FUN_004099e0(p3);
        HB(0x67bf00 + e) = 0;
        { unsigned o = (p4 & 0xffff) * 4; unsigned a = HD(0xa69140 + o), b = HD(0xa69144 + o); HD(0x67bf04 + e) = b - a; HD(0x67bf14 + e) = a; }
        break;
    default: break;
    }
    FUN_00408f60(p3);
    chan = p3 & 0xff; e = SLOT(chan);
    HD(0x67bf18 + e) = p6 ? 1 : 0;
    HD(0x67bf00 + e) = p4 & 0xffff;
    HD(0x67bf0c + e) = HD(0x67bf04 + e);
    HD(0x67bf08 + e) = 0; HD(0x67bf10 + e) = 0;
    HB(0x67bf3d + e) = (unsigned char)p5;
    FUN_005903c0(HD(0x6db2a0 + chan * 4), HD(0x67bf14 + e), 0);
    buf = HD(0xa0db80 + chan * 4);
#define LOCK() ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, HD(0x67bf10 + e), HD(0x74f420 + chan * 4) << 5, &ptr1, &len1, &ptr2, &len2, 0)
    hr = LOCK();
    if (hr == (int)0x88780096) { FUN_00408f60(p3); hr = LOCK(); }
    if (hr != 0) return 0;
    {
        unsigned chunk = HD(0x67bf04 + e); int file = (int)HD(0x6db2a0 + chan * 4);
        if (chunk >= len1) {
            FUN_00590700(ptr1, 1, len1, file);
            HD(0x67bf0c + e) -= len1;
        } else if (HD(0x67bf18 + e) == 0) {
            unsigned char fill; unsigned rest = len1 - chunk;
            FUN_00590700(ptr1, 1, chunk, file);
            fill = (*(unsigned short*)(0x92eaf0 + chan * 2) == 8) ? 0x80 : 0;
            memset(ptr1 + chunk, fill, rest);
            HD(0x67bf0c + e) = 0;
        } else {
            unsigned n = len1 / chunk, i, rem;
            for (i = 0; i < n; i++) { FUN_00590700(ptr1 + chunk * i, 1, chunk, file); FUN_005903c0(file, HD(0x67bf14 + e), 0); }
            rem = (len1 - chunk * i) % chunk;
            if (rem) FUN_00590700(ptr1 + chunk * i, 1, rem, file);
            HD(0x67bf0c + e) = chunk - (len1 - chunk * i) % chunk;
        }
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x4c))(buf, ptr1, len1, 0, 0);      /* Unlock */
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x34))(buf, 0);                       /* SetCurrentPosition */
    {
        int vol; int base = (int)HD(0xa857e0 + chan * 4);
        HD(0x8927a0 + chan * 4) = base;
        if (((p3 & 0xff) == 0 || (p3 & 0xff) == 1) && HB(0xa6a469) == 0) { vol = -10000; HD(0x67bf1d + e) = 0xffffd8f0; }
        else { int ab = base < 0 ? -base : base; vol = base - (int)(ab * (100 - (p5 & 0xff))) / 100 - 4000; HD(0x67bf1d + e) = vol; }
        if ((p2 & 0xff) != 0 && HB(0xa6a469) != 0) {
            int v2 = vol - 0x74e; HB(0x67bf1c + e) = 2; HD(0x67bf21 + e) = v2;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, v2);
        } else {
            HB(0x67bf1c + e) = 1;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, HD(0x67bf1d + e));
            HD(0x67bf21 + e) = HD(0x67bf1d + e);
        }
    }
    { unsigned m = p3 & 0xff;
      if (m == 5 || m == 6 || m == 3 || m == 4) {
          unsigned c = HD(0xacad00 + chan * 4);
          ((int (__stdcall*)())*(void**)(*(unsigned*)c + 0xc))(c, (void*)0x9d4440);
          HD(0x67bf25 + e) = p7; HD(0x9d4444) = p7; HD(0x67bf29 + e) = p8; HD(0x9d4448) = p8; HD(0x9d444c) = p9; HD(0x9d4450) = p10;
          HD(0x67bf2d + e) = p9; HD(0x67bf31 + e) = p10; HD(0x9d4454) = p11; HD(0x67bf35 + e) = p11; HD(0x9d4458) = p12; HD(0x67bf39 + e) = p12;
          ((int (__stdcall*)())*(void**)(*(unsigned*)c + 0x30))(c, (void*)0x9d4440, 0);
      }
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x30))(buf, 0, 0, 1);                 /* Play (looping) */
    if ((p3 & 0xff) < 2) FUN_00408fa0();
    HD(0x8587ac) = 0;
    return 0;
}

/* the second streamed sound start (table at 0x6d6140): same as 00409070 without the source switch and the 3D part.  The original's volume percent byte is read from the Lock() out-parameter
   slot that held argument 5 (the length of the wrapped part, normally 0), which is kept here. */
int FUN_00409690(int p1, int p2, int p3, int p4, int p5, int p6, int p7, int p8, int p9, int p10, int p11, int p12) {
    unsigned chan = p3 & 0xff, e = SLOT(chan), idx = p4 & 0xffff, buf; unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0; int hr;
    { unsigned a = HD(0x6d6140 + idx * 4), b = HD(0x6d6144 + idx * 4); HD(0x67bf04 + e) = b - a; HD(0x67bf14 + e) = a; }
    HD(0x67bf18 + e) = p6 ? 1 : 0;
    HD(0x67bf00 + e) = idx; HD(0x67bf0c + e) = HD(0x67bf04 + e); HD(0x67bf08 + e) = 0; HD(0x67bf10 + e) = 0;
    FUN_005903c0(HD(0x6db2a0 + chan * 4), HD(0x67bf14 + e), 0);
    buf = HD(0xa0db80 + chan * 4);
    hr = LOCK();
    if (hr == (int)0x88780096) { FUN_00408f60(p3); hr = LOCK(); }
    if (hr != 0) return 0;
    {
        unsigned chunk = HD(0x67bf04 + e); int file = (int)HD(0x6db2a0 + chan * 4);
        if (chunk >= len1) {
            FUN_00590700(ptr1, 1, len1, file);
            HD(0x67bf0c + e) -= len1;
        } else if (HD(0x67bf18 + e) == 0) {
            unsigned char fill; unsigned rest = len1 - chunk;
            FUN_00590700(ptr1, 1, chunk, file);
            fill = (*(unsigned short*)(0x92eaf0 + chan * 2) == 8) ? 0x80 : 0;
            memset(ptr1 + chunk, fill, rest);
            HD(0x67bf0c + e) = 0;
        } else {
            unsigned n = len1 / chunk, i, rem;
            for (i = 0; i < n; i++) { FUN_00590700(ptr1 + chunk * i, 1, chunk, file); FUN_005903c0(file, HD(0x67bf14 + e), 0); }
            rem = (len1 - chunk * i) % chunk;
            if (rem) FUN_00590700(ptr1 + chunk * i, 1, rem, file);
            HD(0x67bf0c + e) = chunk - (len1 - chunk * i) % chunk;
        }
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x4c))(buf, ptr1, len1, 0, 0);
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x34))(buf, 0);
    {
        int base = (int)HD(0xa857e0 + chan * 4); int ab = base < 0 ? -base : base; int vol = base - (int)(ab * (100 - (len2 & 0xff))) / 100 - 4000;
        HD(0x67bf1d + e) = vol;
        if ((p2 & 0xff) == 0) {
            HB(0x67bf1c + e) = 1;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, HD(0x67bf1d + e));
            HD(0x67bf21 + e) = HD(0x67bf1d + e);
        } else {
            int v2 = vol - 0x74e; HB(0x67bf1c + e) = 2; HD(0x67bf21 + e) = v2;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, v2);
        }
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x30))(buf, 0, 0, 1);
    if ((p3 & 0xff) < 2) FUN_00408fa0();
    return 0;
}

/* resume channel `p` after a load: re-read the saved state at 0xa85580 and refill the DirectSound buffer from the sound file position it had, or silence an idle one */
int FUN_00409b60(int p) {
    unsigned chan = p & 0xff, e = SLOT(chan), buf; unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0; int hr; unsigned char st = HB(0xa8559c + e); unsigned char sil;
    buf = HD(0xa0db80 + chan * 4);
    sil = (*(unsigned short*)(0x92eaf0 + chan * 2) == 8) ? 0x80 : 0;
    if (st == 0) {
        hr = ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, 0, HD(0x74f420 + chan * 4) << 5, &ptr1, &len1, &ptr2, &len2, 0);
        if (hr == (int)0x88780096) { FUN_00408f60(p); hr = ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, 0, HD(0x74f420 + chan * 4) << 5, &ptr1, &len1, &ptr2, &len2, 0); }
        memset(ptr1, sil, len1);
        ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x4c))(buf, ptr1, len1, 0, 0);
        memset((void*)(0x67bf00 + e), 0, 0x3e);
        return 0;
    }
    memcpy((void*)(0x67bf00 + e), (void*)(0xa85580 + e), 0x3e);
    HB(0x67bf1c + e) = 0; HD(0x67bf10 + e) = 0;
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x48))(buf);                    /* Stop */
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x34))(buf, 0);                 /* SetCurrentPosition */
    FUN_005903c0(HD(0x6db2a0 + chan * 4), HD(0x67bf14 + e) + HD(0x67bf08 + e), 0);
    HD(0x67bf0c + e) = HD(0x67bf04 + e) - HD(0x67bf08 + e);
    hr = ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, 0, HD(0x74f420 + chan * 4) << 5, &ptr1, &len1, &ptr2, &len2, 0);
    if (hr == (int)0x88780096) { FUN_00408f60(p); hr = ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, 0, HD(0x74f420 + chan * 4) << 5, &ptr1, &len1, &ptr2, &len2, 0); }
    if (hr != 0) return 0;
    {
        unsigned rem = HD(0x67bf0c + e); int file = (int)HD(0x6db2a0 + chan * 4); unsigned chunk = HD(0x67bf04 + e);
        if (rem >= len1) {
            FUN_00590700(ptr1, 1, len1, file); HD(0x67bf0c + e) -= len1;
        } else if (HD(0x67bf18 + e) == 0) {
            FUN_00590700(ptr1, 1, rem, file);
            memset(ptr1 + rem, sil, len1 - rem);
            HD(0x67bf0c + e) = 0;
        } else {
            unsigned n, i = 0, r;
            FUN_00590700(ptr1, 1, rem, file); FUN_005903c0(file, HD(0x67bf14 + e), 0);
            n = (len1 - rem) / HD(0x67bf04 + e);
            while (i < n) { FUN_00590700(ptr1 + chunk * i + rem, 1, chunk, file); FUN_005903c0(file, HD(0x67bf14 + e), 0); i++; }
            r = (len1 - chunk * i - rem) % chunk;
            if (r) FUN_00590700(ptr1 + chunk * i + rem, 1, r, file);
            HD(0x67bf0c + e) = chunk - (len1 - chunk * i - rem) % chunk;
        }
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x4c))(buf, ptr1, len1, 0, 0);
    {
        int v;
        if ((chan == 0 || chan == 1) && HB(0xa6a469) == 0) v = (int)0xffffd8f0;
        else { int base = (int)HD(0x8927a0 + chan * 4); int ab = base < 0 ? -base : base; v = base - (int)(ab * (100 - HB(0x67bf3d + e))) / 100 - 4000; }
        { int a = (int)HD(0x67bf21 + e), b = (int)HD(0x67bf1d + e);
          if (a != b && HB(0xa6a469) != 0) { if (a < b) { HD(0x67bf1d + e) = v; v -= 0x74e; } else HD(0x67bf1d + e) = v - 0xb36; }
          else HD(0x67bf1d + e) = v; }
        HD(0x67bf21 + e) = v; HB(0x67bf1c + e) = st;
        ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, HD(0x67bf21 + e));
    }
    if (chan == 5 || chan == 6 || chan == 3 || chan == 4) {
        unsigned c = HD(0xacad00 + chan * 4);
        HD(0x9d4444) = HD(0x67bf25 + e); HD(0x9d4448) = HD(0x67bf29 + e); HD(0x9d4450) = HD(0x67bf31 + e); HD(0x9d444c) = HD(0x67bf2d + e);
        HD(0x9d4454) = HD(0x67bf35 + e); HD(0x9d4458) = HD(0x67bf39 + e);
        ((int (__stdcall*)())*(void**)(*(unsigned*)c + 0x30))(c, (void*)0x9d4440, 0);
    }
    ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x30))(buf, 0, 0, 1);
    if (chan < 2) FUN_00408fa0();
    return 0;
}

/* streaming pump for one sound channel (called every tick): advance the play cursor, run the volume fades (states 2 and 3), then refill the part of the DirectSound buffer
   that has been played from the sound file.  The first Lock() asks for the raw slice size at 0x74f420 (not <<5): that is what the original does, only the retry and the wrap use <<5. */
#define DSLOCK(sz) ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x2c))(buf, HD(0x67bf10 + e), (sz), &ptr1, &len1, &ptr2, &len2, 0)
#define DSFAIL() do { FUN_0040a420(p); return 0; } while (0)
int FUN_0040a430(int p) {
    unsigned chan = p & 0xff, e = SLOT(chan), buf; unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0; int hr; int file;
    unsigned raw; unsigned char st; int cur;
    if (HB(0x67bf1c + e) == 0) return 0;
    raw = HD(0x74f420 + chan * 4);
    HD(0x67bf08 + e) += raw;
    buf = HD(0xa0db80 + chan * 4); file = (int)HD(0x6db2a0 + chan * 4);
    if (HD(0x67bf08 + e) >= HD(0x67bf04 + e)) {
        if (HD(0x67bf18 + e) == 0) {
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x48))(buf);
            memset((void*)(0x67bf00 + e), 0, 0x3e); HB(0x67bf1c + e) = 0;
            if ((p & 0xff) < 2) FUN_00408fa0();
        } else {
            HD(0x67bf08 + e) = HD(0x67bf08 + e) % HD(0x67bf04 + e);
            if (HB(0x67bf1c + e) == 7) {
                ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x48))(buf);
                memset((void*)(0x67bf00 + e), 0, 0x3e); HB(0x67bf1c + e) = 0;
                if ((p & 0xff) < 2) FUN_00408fa0();
            }
        }
    }
    st = HB(0x67bf1c + e); if (st == 0) return 0;
    if (st == 2) {
        int target;
        ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x18))(buf, &cur);          /* GetVolume */
        target = (int)HD(0x67bf1d + e);
        if (abs(target - cur) < 0x15e) {
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, target);
            HD(0x67bf21 + e) = HD(0x67bf1d + e); HB(0x67bf1c + e) = 1;
        } else {
            cur += 0x15e;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, cur);
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x18))(buf, (void*)(0x67bf21 + e));
        }
    }
    st = HB(0x67bf1c + e); if (st == 0) return 0;
    if (st == 3) {
        HD(0x67bf1d + e) = 0xffffec78;
        ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x18))(buf, &cur);
        if (cur <= -5000) {
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x48))(buf);
            memset((void*)(0x67bf00 + e), 0, 0x3e); HB(0x67bf1c + e) = 0;
            if ((p & 0xff) < 2) FUN_00408fa0();
        } else {
            cur -= 0x7d;
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x3c))(buf, cur);
            ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x18))(buf, (void*)(0x67bf21 + e));
        }
    }
    if (HB(0x67bf1c + e) == 0) return 0;
    {
        unsigned chunk, rem = HD(0x67bf0c + e); unsigned char sil = (*(unsigned short*)(0x92eaf0 + chan * 2) == 8) ? 0x80 : 0;
        hr = DSLOCK(raw);
        if (hr == (int)0x88780096) { FUN_00408f60(p); hr = DSLOCK(raw << 5); }
        chunk = HD(0x67bf04 + e);
        if (rem > 0) {
            if (len1 <= rem) {
                if ((unsigned)FUN_00590700(ptr1, 1, len1, file) != len1) DSFAIL();
                HD(0x67bf0c + e) -= len1;
            } else {
                int got = FUN_00590700(ptr1, 1, rem, file);
                if ((unsigned)got != rem) DSFAIL();
                if (HD(0x67bf18 + e) == 0) {
                    memset(ptr1 + rem, sil, len1 - rem);
                    HD(0x67bf0c + e) = 0;
                } else {
                    unsigned n = (len1 - rem) / chunk, i = 0, r;
                    if (n > 0) {
                        do {
                            FUN_005903c0(file, HD(0x67bf14 + e), 0);
                            if ((unsigned)FUN_00590700(ptr1 + chunk * i + rem, 1, chunk, file) != chunk) DSFAIL();
                            i++;
                        } while (i < n);
                        FUN_005903c0(file, HD(0x67bf14 + e), 0);
                        r = (len1 - chunk * i - rem) % chunk;
                        if (r) { if ((unsigned)FUN_00590700(ptr1 + chunk * i + rem, 1, r, file) != r) DSFAIL(); }
                        HD(0x67bf0c + e) = chunk - r;
                    } else {
                        unsigned want = len1 - rem;
                        FUN_005903c0(file, HD(0x67bf14 + e), 0);
                        if ((unsigned)FUN_00590700(ptr1 + rem, 1, want, file) != want) DSFAIL();
                        HD(0x67bf0c + e) = chunk - len1 + rem;
                    }
                }
            }
        } else if (HD(0x67bf18 + e) != 0) {
            unsigned n = len1 / chunk, i, r;
            for (i = 0; i < n; i++) {
                FUN_005903c0(file, HD(0x67bf14 + e), 0);
                if ((unsigned)FUN_00590700(ptr1 + chunk * i, 1, chunk, file) != chunk) DSFAIL();
            }
            FUN_005903c0(file, HD(0x67bf14 + e), 0);
            r = (len1 - chunk * n) % chunk;
            if (r) { if ((unsigned)FUN_00590700(ptr1 + chunk * n, 1, r, file) != r) DSFAIL(); }
            HD(0x67bf0c + e) = chunk - r;
        } else {
            memset(ptr1, sil, len1);
            HD(0x67bf0c + e) = 0;
        }
        ((int (__stdcall*)())*(void**)(*(unsigned*)buf + 0x4c))(buf, ptr1, len1, 0, 0);
        HD(0x67bf10 + e) = (HD(0x67bf10 + e) + len1) % (HD(0x74f420 + chan * 4) << 5);
    }
    return 0;
}

/* sound start-up: DirectSound object, primary buffer + 3D listener, the 8 streamed channel buffers (each with its notification events and a thread that pumps it),
   the two static buffers of the music sound-effect and the 14 positional effect buffers.  Rewritten from the asm: the decompiler lost the structure arguments. */
extern int FUN_0040abd0(), FUN_0040ac10(), FUN_0040ac50(), FUN_0040ac90(), FUN_0040acd0(), FUN_0040ad10(), FUN_0040ad50(), FUN_0040ad90(), FUN_00407f50(), FUN_00407f90();
void* __stdcall CreateEventA(void*, int, int, const char*);
void* __stdcall LoadLibraryA(const char*);
void* __stdcall GetProcAddress(void*, const char*);
typedef struct { unsigned short tag, ch; unsigned rate, avg; unsigned short align, bits, cb, pad; } WFX_;
typedef int (__stdcall *dsfn_)();
#define DSCALL(obj, off, ...) ((dsfn_)*(void**)(*(unsigned*)(obj) + (off)))((obj), __VA_ARGS__)
static void ds_wf(WFX_* w, unsigned ch, unsigned avg, unsigned align, unsigned bits) { memset(w, 0, sizeof *w); w->tag = 1; w->ch = (unsigned short)ch; w->rate = 0x3e80; w->avg = avg; w->align = (unsigned short)align; w->bits = (unsigned short)bits; }
static void ds_desc(unsigned* d, unsigned flags, unsigned bytes, WFX_* w, int guid) {
    memset(d, 0, 36); d[0] = 0x24; d[1] = flags; d[2] = bytes; d[4] = (unsigned)w;
    if (guid) { d[5] = HD(0x5c1e6c); d[6] = HD(0x5c1e70); d[7] = HD(0x5c1e74); d[8] = HD(0x5c1e78); }
}
/* notification events + 33 positions for streamed channel `chan` */
static int ds_notify(unsigned chan) {
    unsigned raw = HD(0x74f420 + chan * 4), base = 0x74f4c0 + chan * 0x108, ev1, ev2, j, n;
    ev1 = (unsigned)CreateEventA(0, 0, 0, 0); HD(0x6f6340 + chan * 8) = ev1;
    ev2 = (unsigned)CreateEventA(0, 0, 0, 0); HD(0x6f6344 + chan * 8) = ev2;
    for (j = 0; j < 32; j++) { HD(base + j * 8) = raw * (j + 1) - 1; HD(base + j * 8 + 4) = ev1; }
    HD(base + 0x100) = 0xffffffff; HD(base + 0x104) = ev2;
    n = HD(0x92eb20 + chan * 4);
    return DSCALL(n, 0xc, 0x21, base);
}
static int ds_3d(unsigned slot_addr, unsigned buf) {
    unsigned o;
    int hr = DSCALL(buf, 0, 0x5c1e8c, slot_addr);
    if (hr) return hr;
    o = HD(slot_addr);
    HD(0x9d4440) = 0x40; DSCALL(o, 0xc, 0x9d4440);
    HD(0x9d447c) = 0;
    return DSCALL(o, 0x30, 0x9d4440, 0);
}
/* one streamed channel */
static int ds_stream(unsigned chan, unsigned nch, unsigned avg, unsigned align, unsigned bits, unsigned flags, unsigned bytes, unsigned raw, int threeD) {
    WFX_ w; unsigned d[9]; int hr; unsigned b;
    ds_wf(&w, nch, avg, align, bits);
    ds_desc(d, flags, bytes, &w, threeD);
    HD(0x74f420 + chan * 4) = raw; HW(0x92eaf0 + chan * 2) = (unsigned short)bits;
    hr = DSCALL(HD(0x809c30), 0xc, (unsigned)d, 0xa0db80 + chan * 4, 0); if (hr) return hr;
    b = HD(0xa0db80 + chan * 4);
    hr = DSCALL(b, 0, 0x5c1e7c, 0x92eb20 + chan * 4); if (hr) return hr;
    hr = ds_notify(chan); if (hr) return hr;
    if (threeD) return ds_3d(0xacad00 + chan * 4, b);
    return 0;
}
static int ds_thread(void* fn) { unsigned id; return CreateThread(0, 0, fn, 0, 0, &id) != 0; }
/* lock the whole static buffer, fill it with the sound-effect data (or silence) and unlock */
static int ds_static(unsigned slot, int readfile) {
    WFX_ w; unsigned d[9]; int hr; unsigned b, bytes = HD(0x92ed98); unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0;
    ds_wf(&w, 1, 0x7d00, 2, 0x10); ds_desc(d, 0x88, bytes, &w, 0);
    hr = DSCALL(HD(0x809c30), 0xc, (unsigned)d, slot, 0); if (hr) return hr;
    b = HD(slot);
    hr = DSCALL(b, 0x2c, 0, bytes, (unsigned)&ptr1, (unsigned)&len1, (unsigned)&ptr2, (unsigned)&len2, 0);
    if (hr == (int)0x88780096) { FUN_00407f90(); hr = DSCALL(b, 0x2c, 0, bytes, (unsigned)&ptr1, (unsigned)&len1, (unsigned)&ptr2, (unsigned)&len2, 0); }
    if (readfile) {
        if (hr == 0) { int f = FUN_0040bf60((char*)0x5c31bc, 0x5c3230); FUN_005903c0(f, HD(0x809ef8), 0); FUN_00590700(ptr1, 1, len1, f); FUN_0058fef0(f); }
    } else if (ptr1) memset(ptr1, 0, len1);
    DSCALL(b, 0x4c, (unsigned)ptr1, len1, (unsigned)ptr2, len2);
    return 0;
}
int FUN_00407fc0(unsigned hwnd) {
    unsigned k = HB(0x8fe985) & 0xff, i; int hr = 0; unsigned buf; WFX_ w; unsigned d[9]; unsigned* v;
    typedef int (__stdcall *dscreate_)(void*, void**, void*);
    dscreate_ create;
    HD(0xa857e8) = k * 40 - 0x7d0; HD(0xa857ec) = k * 40; HD(0xa857f0) = k * 40; HD(0x8fe9dc) = k * 40 - 0xd84; HD(0x809c0c) = k * 40 - 0x960;
    memset((void*)0x67bf00, 0, 0x1f0); memset((void*)0xa85580, 0, 0x1f0); memset((void*)0xacad00, 0, 32); memset((void*)0xa0db80, 0, 32);
    memset((void*)0xac6440, 0, 0x38); memset((void*)0xa67ae0, 0, 0x38);
    HW(0xa0dba4) = 0xffff; HB(0x5ffbc1) = 2; HD(0x691228) = 0; HD(0x5e9360) = 0;
    HD(0xa857e0) = k * 40 - 0x852; HD(0xa857e4) = HD(0xa857e0); HD(0xa857f4) = k * 40 - 0x744; HD(0xa857f8) = HD(0xa857f4); HD(0xa857fc) = HD(0xa857e0);
    HD(0x5ffbd0) = 0; HD(0xac7ab4) = 0; HD(0x69122c) = 0;
    v = (unsigned*)FUN_00408e70((unsigned*)native_vtmp, 0x44000000, 0, 0x44160000); HD(0x691120) = v[0]; HD(0x691124) = v[1]; HD(0x691128) = v[2];
    v = (unsigned*)FUN_00408e70((unsigned*)native_vtmp, 0, 0, 0); HD(0x80b480) = v[0]; HD(0x80b484) = v[1]; HD(0x80b488) = v[2];
    create = (dscreate_)GetProcAddress(LoadLibraryA("dsound.dll"), "DirectSoundCreate");
    hr = create(0, (void**)0x809c30, 0); if (hr) return hr;
    hr = DSCALL(HD(0x809c30), 0x18, hwnd, 2); if (hr) return hr;
    /* primary buffer + 3D listener */
    ds_desc(d, 0x11, 0, 0, 0);
    hr = DSCALL(HD(0x809c30), 0xc, (unsigned)d, 0x9515cc, 0); if (hr) return hr;
    hr = DSCALL(HD(0x9515cc), 0, 0x5c1e9c, 0xa2b220); if (hr) return hr;
    HD(0xa67b20) = 0x40; DSCALL(HD(0xa2b220), 0xc, 0xa67b20);
    HD(0xa67b58) = 0x3a03126f; HD(0xa67b54) = 0x43480000;
    DSCALL(HD(0xa2b220), 0x28, 0xa67b20, 0);
    ds_wf(&w, 2, 0xfa00, 4, 0x10);
    hr = DSCALL(HD(0x9515cc), 0x38, (unsigned)&w); if (hr) return hr;
    /* channels 0..2: stereo 16 bit */
    for (i = 0; i < 3; i++) { hr = ds_stream(i, 2, 0xfa00, 4, 0x10, 0x10188, 0x5dc00, 0x2ee0, 0); if (hr) return hr; }
    if (!ds_thread((void*)FUN_0040abd0)) return 0;
    if (!ds_thread((void*)FUN_0040ac10)) return 0;
    if (!ds_thread((void*)FUN_0040ac50)) return 0;
    /* channels 3,4: mono 8 bit 3D */
    for (i = 3; i < 5; i++) { hr = ds_stream(i, 1, 0x3e80, 1, 8, 0x10198, 0x17700, 0xbb8, 1); if (hr) return hr; }
    if (!ds_thread((void*)FUN_0040ac90)) return hr;
    if (!ds_thread((void*)FUN_0040acd0)) return hr;
    /* channels 5,6: mono 16 bit 3D */
    for (i = 5; i < 7; i++) { hr = ds_stream(i, 1, 0x7d00, 2, 0x10, 0x10198, 0x2ee00, 0x1770, 1); if (hr) return hr; }
    if (!ds_thread((void*)FUN_0040ad10)) return hr;
    if (!ds_thread((void*)FUN_0040ad50)) return hr;
    /* channel 7: stereo 16 bit */
    hr = ds_stream(7, 2, 0xfa00, 4, 0x10, 0x10188, 0x5dc00, 0x2ee0, 0); if (hr) return hr;
    if (!ds_thread((void*)FUN_0040ad90)) return 0;
    /* the two static buffers (sound effect data / silence) */
    hr = ds_static(0xac7ab4, 1); if (hr) return hr;
    hr = ds_static(0x69122c, 0); if (hr) return hr;
    /* 14 positional effect buffers */
    for (i = 0; i < 14; i++) {
        unsigned size = HD(0x6d6198 + i * 4) - HD(0x6d6194 + i * 4), slot = 0xa67ae0 + i * 4; unsigned char* ptr1 = 0; unsigned len1 = 0; void* ptr2 = 0; unsigned len2 = 0;
        ds_wf(&w, 1, 0x7d00, 2, 0x10); ds_desc(d, 0x98, size, &w, 1);
        hr = DSCALL(HD(0x809c30), 0xc, (unsigned)d, slot, 0); if (hr) return hr;
        buf = HD(slot);
        hr = DSCALL(buf, 0x2c, 0, size, (unsigned)&ptr1, (unsigned)&len1, (unsigned)&ptr2, (unsigned)&len2, 0);
        if (hr == (int)0x88780096) { FUN_00407f50(i); hr = DSCALL(buf, 0x2c, 0, size, (unsigned)&ptr1, (unsigned)&len1, (unsigned)&ptr2, (unsigned)&len2, 0); }
        if (hr == 0) { FUN_005903c0(HD(0x6db2bc), HD(0x6d6194 + i * 4), 0); FUN_00590700(ptr1, 1, len1, HD(0x6db2bc)); }
        DSCALL(buf, 0x4c, (unsigned)ptr1, len1, (unsigned)ptr2, len2);
        hr = ds_3d(0xac6440 + i * 4, buf); if (hr) return hr;
    }
    DSCALL(HD(0x9515cc), 0x30, 0, 0, 1);      /* start the primary buffer */
    return 0;
}

/* 0043af80 is 0043ae80 with the two rectangles of the Blt left uninitialised (stack garbage of its caller): it can only have worked by blitting the same area, so it shares the body */
int FUN_0043af80(int bnk, int frame) { return FUN_0043ae80(bnk, frame); }

/* 00434ed0: build the clipped rectangle record (31 bytes) of the current sprite.  The four scale computations are __ftol() on the x87 stack: x = ratio*factor (32-bit),
   v = x*float(0x5a66a8), r = (ushort)(int)v, +1 when v - r >= double(0x5a6520). */
unsigned short native_rnd16(unsigned x) {
    double v = (double)x * (double)*(float*)0x5a66a8; unsigned short r = (unsigned short)(int)v;
    if (v - (double)r >= *(double*)0x5a6520) r++;
    return r;
}
#define RS(o) (*(short*)(r + (o)))
#define QS(o) (*(short*)(q + (o)))
int FUN_00434ed0(void) {
    unsigned char* r = (unsigned char*)(0xa83cc0 + HW(0xa2b194) * 0x1f); unsigned char* q; unsigned ratio = HW(0x92d9dd); short a, b, c5 = (short)HW(0x92d9c5), c3 = (short)HW(0x92d9c3);
    r[0] = HB(0x92d9c0); r[1] = HB(0x92d9c1); r[2] = HB(0x92d9c2); RS(3) = c3; RS(5) = c5; RS(0x1d) = (short)ratio;
    RS(0x1b) = (short)native_rnd16(ratio * HD(0x92ead8));
    RS(0x19) = (short)native_rnd16(ratio * HD(0x92eadc));
    a = (short)native_rnd16(ratio * HD(0x92ead0));
    a = c3 - a; RS(0xf) = a; RS(7) = a;
    a = (short)(a + RS(0x1b) - 1); RS(0x13) = a; RS(0xb) = a; RS(0x17) = RS(0x1b);
    b = (short)native_rnd16(ratio * HD(0x92ead4));
    b = c5 - b; RS(0x11) = b; RS(9) = b;
    b = (short)(b + RS(0x19) - 1); RS(0x15) = b; RS(0xd) = b;
    q = (unsigned char*)(0xa83cc0 + HW(0xa67b1a) * 0x1f);
    a = QS(7);
    if (a < RS(0xf)) { RS(0x17) = (short)(RS(0x17) + (RS(0xf) - a)); RS(0xf) = QS(7); }
    if (RS(0x13) < QS(0xb)) { RS(0x17) = (short)(RS(0x17) + (QS(0xb) - RS(0x13))); RS(0x13) = QS(0xb); }
    if (QS(9) < RS(0x11)) RS(0x11) = QS(9);
    if (RS(0x15) < QS(0xd)) RS(0x15) = QS(0xd);
    if (RS(0xf) < 0) { RS(0x17) = (short)(RS(0x17) + RS(0xf)); RS(0xf) = 0; }
    if ((int)HW(0x7fe616) <= (int)RS(0x13)) { RS(0x17) = (short)(HW(0x7fe616) - RS(0xf)); RS(0x13) = (short)(HW(0x7fe616) - 1); }
    if (RS(0x11) < 0) RS(0x11) = 0;
    if ((int)HW(0x7fe60e) <= (int)RS(0x15)) RS(0x15) = (short)(HW(0x7fe60e) - 1);
    return 0;
}
