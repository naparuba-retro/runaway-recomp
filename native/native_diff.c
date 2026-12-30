/* Differential testing runtime (see gen/gen_diff.py): runs the original machine code of a function next to the recompiled one and reports differences. */
int printf(const char*, ...); int fflush(void*); void* __cdecl __acrt_iob_func(unsigned);
void* VirtualAlloc(void*, unsigned, unsigned, unsigned); unsigned VirtualQuery(const void*, void*, unsigned);
struct native_alloc_t { void* p; unsigned n; };
#ifdef NATIVE_DIFF_ON
#include "native_diff.inc"
#define NREG 1100
static struct { unsigned char* p; unsigned n; } reg[NREG]; static int nreg;
static unsigned char *snap[3][NREG]; static int diff_busy; static int calls[0x800000 / 16], tests[0x800000 / 16];
static void* stubs[1500];
#define SLICE (96u << 20)
extern struct native_alloc_t native_allocs[1024];
static int nstatic; static unsigned char* arena;
static void setup_regions(void) {
    static int done; if (done) return; done = 1;
    reg[nreg].p = (unsigned char*)0x5c0000; reg[nreg++].n = 0x500000;      /* the original's data */
    { static const struct { unsigned v, n; } bufs[] = { {0x92cfc8, 0x407400}, {0x902fa8, 0x407400}, {0xa85968, 0x25df50} }; int i;
      for (i = 0; i < 3; i++) { unsigned p = *(unsigned*)bufs[i].v; if (p) { struct { unsigned base, abase, aprot, size, state, prot, type; } mbi; unsigned n = bufs[i].n; if (VirtualQuery((void*)p, &mbi, sizeof mbi)) { unsigned room = mbi.base + mbi.size - p; if (mbi.state != 0x1000 || (mbi.prot & 0x101) != 0 || mbi.prot == 0) room = 0; if (n > room) n = room; } if (n) { reg[nreg].p = (unsigned char*)p; reg[nreg++].n = n; } } } }
    nstatic = nreg; arena = (unsigned char*)VirtualAlloc(0, 3 * SLICE, 0x2000, 4);      /* reserved; committed as needed */
    printf("diff arena %p, static regions %d" "%c", arena, nstatic, 10);
}
/* the regions: the static ones plus the big heap blocks the game holds right now (malloc/calloc are tracked in native_hand.c) */
static void rebuild_regions(void) {
    int i, k; unsigned off = 0, tot = 0; nreg = nstatic;
    for (i = 0; i < 1024 && nreg < NREG; i++) if (native_allocs[i].p) { struct { unsigned base, abase, aprot, size, state, prot, type; } m; if (!VirtualQuery(native_allocs[i].p, &m, sizeof m) || m.state != 0x1000) continue; if (native_allocs[i].n > (16u << 20) + 64) continue; reg[nreg].p = (unsigned char*)native_allocs[i].p; reg[nreg++].n = native_allocs[i].n; }
    for (i = 0; i < nreg; i++) { off += (reg[i].n + 15) & ~15u; }
    tot = off; if (tot > SLICE) { while (nreg > nstatic && tot > SLICE) { nreg--; tot -= (reg[nreg].n + 15) & ~15u; } }
    for (k = 0; k < 3; k++) { unsigned o = 0; VirtualAlloc(arena + k * SLICE, tot, 0x1000, 4); for (i = 0; i < nreg; i++) { snap[k][i] = arena + k * SLICE + o; o += (reg[i].n + 15) & ~15u; } }
}
static int find_pf(unsigned a) { int i; for (i = 0; native_pf[i].a; i++) if (native_pf[i].a == a) return i; return -1; }
int native_diff_enter(unsigned a, int n, int conv, int isvoid) {
    int i; (void)n; (void)conv; (void)isvoid; if (diff_busy) return 0; i = find_pf(a); if (i < 0) return 0;
    { int c = calls[i]++, tested = tests[i]; if (!(c < 12 || c % 7 == 0) || tested >= 120) return 0; tests[i]++; } printf("ENTER FUN_%08x\n", a); setup_regions(); rebuild_regions(); diff_busy = 1; return 1;
}
/* copies live memory <-> snapshot, page by page, only where the pages are committed and accessible (heap blocks may be partly reserved) */
static void copy_safe(unsigned char* live, unsigned char* sn, unsigned n, int save) {
    unsigned o = 0;
    while (o < n) {
        struct { unsigned base, abase, aprot, size, state, prot, type; } m; unsigned chunk;
        if (!VirtualQuery(live + o, &m, sizeof m)) break;
        chunk = m.base + m.size - (unsigned)(live + o); if (chunk > n - o) chunk = n - o; if (!chunk) break;
        if (m.state == 0x1000 && !(m.prot & 0x101) && (m.prot & 0xee)) { if (save) memcpy(sn + o, live + o, chunk); else memcpy(live + o, sn + o, chunk); }
        o += chunk;
    }
}
void native_diff_snap(int k) { int i; for (i = 0; i < nreg; i++) copy_safe(reg[i].p, snap[k][i], reg[i].n, 1); }
void native_diff_restore(int k) { int i; for (i = 0; i < nreg; i++) copy_safe(reg[i].p, snap[k][i], reg[i].n, 0); }
void native_diff_leave(void) { diff_busy = 0; }
int native_diff_orig(unsigned a, int* av, int n, int conv) {
    int i = find_pf(a), r; unsigned char* st; unsigned sp0; int ecx = n > 0 ? av[0] : 0, edx = n > 1 ? av[1] : 0, k, *args = av;
    if (!stubs[i]) { st = (unsigned char*)VirtualAlloc(0, 64, 0x3000, 0x40); memcpy(st, native_pf[i].b, native_pf[i].n); st[native_pf[i].n] = 0xE9; *(int*)(st + native_pf[i].n + 1) = (int)(a + native_pf[i].n) - (int)(st + native_pf[i].n + 5); stubs[i] = st; }
    st = (unsigned char*)stubs[i];
    if (conv == 1) { args = av + 1; n -= 1; } else if (conv == 2) { args = av + 2; n -= 2; if (n < 0) n = 0; }
    __asm { mov sp0, esp }
    for (k = n - 1; k >= 0; k--) { int v = args[k]; __asm { push v } }
    { void* f = st; int c = ecx, d = edx, cv = conv; __asm { mov eax, f
        mov ecx, c
        mov edx, d
        cmp cv, 0
        jne skip
        xor ecx, ecx
        xor edx, edx
        skip:
        call eax
        mov r, eax } }
    __asm { mov esp, sp0 }
    return r;
}
static int masked(unsigned a) { int i; for (i = 0; native_mask[i]; i++) if (a >= native_mask[i] && a < native_mask[i] + 4) return 1; return 0; }
unsigned native_xlat(unsigned v);
void native_diff_report(unsigned a, int r1, int r2, int isvoid) {
    int i, j, nd = 0, shown = 0, k;
    for (i = 0; i < nreg; i++) for (j = 0; j < (int)reg[i].n; j += 4) {
        unsigned ow = *(unsigned*)(snap[1][i] + j), bw = *(unsigned*)(snap[2][i] + j);
        if (ow == bw) continue;
        if (native_xlat(ow) == bw) continue;      /* a pointer to a recompiled function against the same function's original address */
        for (k = 0; k < 4; k++) {
            unsigned char o = snap[1][i][j + k], b = snap[2][i][j + k]; if (o == b) continue;
            if (masked((unsigned)reg[i].p + j + k)) continue; nd++;
            if (shown < 8) { printf("   DIFF mem %08x ours=%02x orig=%02x (before %02x)\n", (unsigned)reg[i].p + j + k, o, b, snap[0][i][j + k]); shown++; }
        }
    }
    if (isvoid && (((unsigned)r1 ^ (unsigned)r2) & (unsigned)isvoid) && native_xlat(r1) != (unsigned)r2) { printf("   DIFF return ours=%08x orig=%08x\n", r1, r2); nd++; }
    if (nd && a == 0x412ec0) { int q; unsigned o = 0xa0e0a0 - 0x5c0000; printf("  OURS: "); for (q = 0; q < 260; q++) { unsigned char c = snap[1][0][o + q]; printf("%c", c >= 32 && c < 127 ? c : 46); } printf("\n  ORIG: "); for (q = 0; q < 260; q++) { unsigned char c = snap[2][0][o + q]; printf("%c", c >= 32 && c < 127 ? c : 46); } printf("\n"); }
    if (nd) printf("DIFF FUN_%08x: %d differences\n", a, nd); else printf("same FUN_%08x\n", a);
    fflush(__acrt_iob_func(1));
}
#else
int native_diff_enter(unsigned a, int n, int c, int v) { return 0; } void native_diff_snap(int k) {} void native_diff_restore(int k) {} void native_diff_leave(void) {}
int native_diff_orig(unsigned a, int* av, int n, int c) { return 0; } void native_diff_report(unsigned a, int r1, int r2, int v) {}
#endif

/* functions kept as original machine code (gen_diff.keep_original) */
#include "native_orig.inc"
int native_orig_call(unsigned a, int* av, int n, int conv) {
    static unsigned char* st[1024]; int i, k, r; unsigned sp0; unsigned char* p;
    for (i = 0; native_of[i].a; i++) if (native_of[i].a == a) break; if (!native_of[i].a) { p = (unsigned char*)a; goto go; }      /* not trampolined: intact original code */
    if (!st[i]) { p = (unsigned char*)VirtualAlloc(0, 64, 0x3000, 0x40); memcpy(p, native_of[i].b, native_of[i].n); p[native_of[i].n] = 0xE9; *(int*)(p + native_of[i].n + 1) = (int)(a + native_of[i].n) - (int)(p + native_of[i].n + 5); st[i] = p; }
    p = st[i];
  go:
    { int ecx0 = conv >= 1 && n > 0 ? av[0] : 0, edx0 = conv == 2 && n > 1 ? av[1] : 0, first = conv == 1 ? 1 : conv == 2 ? 2 : 0;
    __asm { mov sp0, esp }
    for (k = n - 1; k >= first && k >= 0; k--) { int v = av[k]; __asm { push v } }
    { void* f = p; __asm { mov ecx, ecx0
        mov edx, edx0
        call f
        mov r, eax } } }
    __asm { mov esp, sp0 }
    return r;
}
