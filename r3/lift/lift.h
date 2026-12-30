/* Support of the translated code (lift/translate.py): the processor state and the few helpers the generated C needs. */
#include <intrin.h>
#include <math.h>
#include <float.h>
#include <excpt.h>
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16; typedef unsigned u32; typedef int s32;
typedef unsigned __int64 u64; typedef __int64 s64;
typedef union { u64 q[2]; u32 d[4]; u16 w[8]; double f[2]; } Xmm;
typedef struct Cpu {
    u32 eax, ecx, edx, ebx, esp, ebp, esi, edi;
    u32 cf, zf, sf, of, pf, df, idflag;
    double st[8]; int ftop, fdepth; u16 fcw, fsw;
    Xmm x[8]; u32 mxcsr;
    u32 fs0;      /* the game's chain of exception handlers: kept, never registered with Windows */
} Cpu;
typedef void (*LiftFn)(Cpu*);
typedef struct { u32 a; LiftFn f; } Fn;
extern const Fn lift_table[]; extern const int lift_count; extern const u32 lift_entry, lift_code_lo, lift_code_hi;

#define M8(a) (*(volatile u8*)(a))
#define M16(a) (*(volatile u16*)(a))
#define M32(a) (*(volatile u32*)(a))
#define M64(a) (*(volatile u64*)(a))
#define MF(a) (*(volatile float*)(a))
#define MD(a) (*(volatile double*)(a))
#define PARITY(r) ((u32)(lift_parity[(u8)(r)]))
extern const u8 lift_parity[256];
extern u8 lift_cov[];      /* one byte per translated function, set when it runs */

#define LOCALS u32 eax = c->eax, ecx = c->ecx, edx = c->edx, ebx = c->ebx, esp = c->esp, ebp = c->ebp, esi = c->esi, edi = c->edi, \
    cf = c->cf, zf = c->zf, sf = c->sf, of = c->of, pf = c->pf, df = c->df
#define OUT (c->eax = eax, c->ecx = ecx, c->edx = edx, c->ebx = ebx, c->esp = esp, c->ebp = ebp, c->esi = esi, c->edi = edi, \
    c->cf = cf, c->zf = zf, c->sf = sf, c->of = of, c->pf = pf, c->df = df)
#define IN (eax = c->eax, ecx = c->ecx, edx = c->edx, ebx = c->ebx, esp = c->esp, ebp = c->ebp, esi = c->esi, edi = c->edi, \
    cf = c->cf, zf = c->zf, sf = c->sf, of = c->of, pf = c->pf, df = c->df)

void lift_icall(Cpu* c, u32 target);      /* a call through a pointer: a translated function or a function of a DLL; the return address is already pushed */
void lift_trap(u32 addr);
u32 lift_fs(u32 off);
extern __declspec(thread) u32 lift_fs0;      /* the game's chain of exception frames, per thread (eh.c) */
void lift_throw(Cpu* c);
int lift_eh_filter(unsigned long code, void* pointers, u32 node);
u32 lift_eh_catch(Cpu* c);
#define FS(off) lift_fs_addr(c, (u32)(off))
static __inline u32 lift_fs_addr(Cpu* c, u32 off) { return off == 0 ? (u32)&lift_fs0 : __readfsdword(0x18) + off; }

/* x87, in double precision (the game runs the unit with a 53-bit mantissa) */
#define ST(i) c->st[(c->ftop + (i)) & 7]
#define FPUSH(v) do { double v_ = (v); c->ftop = (c->ftop - 1) & 7; c->st[c->ftop] = v_; c->fdepth++; } while (0)
#define FPOP() (c->ftop = (c->ftop + 1) & 7, c->fdepth--)
static __inline double x87_round(Cpu* c, double v) {
    switch ((c->fcw >> 10) & 3) { case 1: return floor(v); case 2: return ceil(v); case 3: return v < 0 ? ceil(v) : floor(v); default: return nearbyint(v); }
}
static __inline s64 x87_int(Cpu* c, double v) { double r = x87_round(c, v); if (!(r >= -9223372036854775808.0 && r < 9223372036854775808.0)) return (s64)0x8000000000000000ull; return (s64)r; }
/* an integer too large for its destination is stored as the "integer indefinite" (only the top bit set) */
static __inline s64 x87_fit(s64 v, int size) { s64 top = (s64)1 << (8 * size - 1); return size < 8 && (v < -top || v >= top) ? top : v; }
static __inline s64 x87_trunc(double v) { if (!(v >= -9223372036854775808.0 && v < 9223372036854775808.0)) return (s64)0x8000000000000000ull; return (s64)v; }
/* sin / cos / tan do nothing but set C2 when the angle is 2^63 or more */
static __inline int x87_trig_ok(Cpu* c, double v) { if (fabs(v) >= 9223372036854775808.0) { c->fsw |= 0x400; return 0; } c->fsw &= ~0x400; return 1; }
static __inline void x87_cmp(Cpu* c, double a, double b) { c->fsw &= ~0x4500; if (a != a || b != b) c->fsw |= 0x4500; else if (a < b) c->fsw |= 0x100; else if (a == b) c->fsw |= 0x4000; }
static __inline u16 x87_status(Cpu* c) { return (u16)((c->fsw & ~0x3800) | ((c->ftop & 7) << 11)); }
static __inline void x87_xam(Cpu* c, double v) {
    int k = _fpclass(v); c->fsw &= ~0x4700;
    if (k & (_FPCLASS_NN | _FPCLASS_ND | _FPCLASS_NZ | _FPCLASS_NINF)) c->fsw |= 0x200;
    if (k & (_FPCLASS_SNAN | _FPCLASS_QNAN)) c->fsw |= 0x100; else if (k & (_FPCLASS_NINF | _FPCLASS_PINF)) c->fsw |= 0x500;
    else if (k & (_FPCLASS_NZ | _FPCLASS_PZ)) c->fsw |= 0x4000; else if (k & (_FPCLASS_ND | _FPCLASS_PD)) c->fsw |= 0x4400; else c->fsw |= 0x400;
}
static __inline double x87_load80(u32 a) {
    u64 m = M64(a); u16 se = M16(a + 8); int e = se & 0x7fff; double v;
    if (e == 0 && m == 0) v = 0.0; else if (e == 0x7fff) v = (m << 1) ? NAN : HUGE_VAL; else v = ldexp((double)m, e - 16383 - 63);
    return (se & 0x8000) ? -v : v;
}
static __inline void x87_store80(u32 a, double v) {
    u16 se = _copysign(1.0, v) < 0 ? 0x8000 : 0; u64 m = 0; int e; v = fabs(v);
    if (v != v) { se |= 0x7fff; m = 0xC000000000000000ull; } else if (v == HUGE_VAL) { se |= 0x7fff; m = 0x8000000000000000ull; }
    else if (v != 0) { double f = frexp(v, &e); m = (u64)ldexp(f, 64); se |= (u16)(e - 1 + 16383); }
    M64(a) = m; M16(a + 8) = se;
}
