/* Runtime of the translated game.  The loader (native/native_boot.c) maps the executable's image at its usual address and loads this DLL; game_main() makes
   the original code section NOT executable (so none of it can ever run), then calls the translated entry point.  Windows and the game's DLLs call back into
   the game with addresses of the original code: the processor faults on them, and the fault is turned into a call of the translated function. */
#include <windows.h>
#include <stdio.h>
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
    memset(&c, 0, sizeof c); c.fcw = 0x27f; c.fs0 = 0xffffffff; c.mxcsr = 0x1f80;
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
extern IMAGE_DOS_HEADER __ImageBase;
static DWORD main_tid;
static LONG CALLBACK redirect(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && main_tid && GetCurrentThreadId() != main_tid) {
        HMODULE m = 0;      /* a helper thread (the volume fades) that touches a null object: only that thread ends, the game goes on */
        if (GetModuleHandleExA(4 | 2, (const char*)e->ExceptionRecord->ExceptionAddress, &m) && m == (HMODULE)&__ImageBase) {
            static int said; if (said++ < 20) { printf("safe: helper thread %lu fell on %p (data %08x), it ends here\n", GetCurrentThreadId(), e->ExceptionRecord->ExceptionAddress, (u32)e->ExceptionRecord->ExceptionInformation[1]); fflush(stdout); }
            ExitThread(0);
        }
    }
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters > 0 && e->ExceptionRecord->ExceptionInformation[0] == 8) {
        u32 a = (u32)e->ExceptionRecord->ExceptionInformation[1];
        if (a >= lift_code_lo && a < lift_code_hi) { pending = a; e->ContextRecord->Eip = (DWORD)enter; return EXCEPTION_CONTINUE_EXECUTION; }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI crash(EXCEPTION_POINTERS* e) {
    HMODULE m = 0; char nm[260] = "?";
    if (e->ExceptionRecord->ExceptionCode == 0xe06d7363) printf("CPPTHROW object %08x info %08x\n", (u32)e->ExceptionRecord->ExceptionInformation[1], (u32)e->ExceptionRecord->ExceptionInformation[2]);
    if (GetModuleHandleExA(4 | 2, (const char*)e->ExceptionRecord->ExceptionAddress, &m)) GetModuleFileNameA(m, nm, 260);
    printf("CRASH %08x at %p (%s+%x) data %08x, last call out %08x\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, nm,
           (u32)e->ExceptionRecord->ExceptionAddress - (u32)m, e->ExceptionRecord->NumberParameters > 1 ? (u32)e->ExceptionRecord->ExceptionInformation[1] : 0, lift_site);
    {
        CONTEXT* c = e->ContextRecord; u32* sp = (u32*)c->Esp; int i, n = 0;
        printf("CRASH thread %lu eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x", GetCurrentThreadId(), c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi);
        printf("\nCRASH stack");
        for (i = 0; i < 4000 && n < 24 && !IsBadReadPtr(sp + i, 4); i++) if (sp[i] - (u32)m < 0x1200000u) { printf(" +%x", sp[i] - (u32)m); n++; }
        printf("\n");
    }
    fflush(stdout); return EXCEPTION_EXECUTE_HANDLER;
}
void safe_boot(void);
__declspec(dllexport) int game_main(void* hInstance, int show) {
    DWORD old;
    setvbuf(stdout, 0, _IONBF, 0);
    main_tid = GetCurrentThreadId();
    AddVectoredExceptionHandler(1, redirect); SetUnhandledExceptionFilter(crash);
    if (!VirtualProtect((void*)lift_code_lo, lift_code_hi - lift_code_lo, PAGE_READWRITE, &old)) { printf("LIFT: cannot protect the original code\n"); return 1; }
    printf("lift: %d translated functions, original code %08x-%08x is not executable\n", lift_count, lift_code_lo, lift_code_hi);
    printf("cov %p %d\n", lift_cov, lift_count);
    { extern const u8 lift_head[0x600]; memcpy((void*)lift_code_lo, lift_head, 0x600); }   /* the loader's stub lived there; it is never returned to */
    safe_boot();
    ((void (*)(void))lift_entry)();      /* faults once: that is the translated entry point */
    printf("lift: entry returned\n"); ExitProcess(0); return 0;
}
