/* self test (env RUNAWAY_X87TEST=1): the recompiled x87 functions against the original machine code, with many argument values; build/x87test.inc is generated */
#include "../build/x87test.inc"
static unsigned st_rng = 12345;
static int st_rand(void) { st_rng = st_rng * 1664525u + 1013904223u; return (int)(st_rng >> 8); }
/* x87_extra needs these functions in native/original.txt (so original and recompiled both exist): define X87_EXTRA then */
#ifdef X87_EXTRA
double native_sqrt(double x);
int FUN_0042e750(int, int, int, int, int);
int FUN_00436300(void); int FUN_00436300_recompiled(void); int FUN_00440f90(void); int FUN_00440f90_recompiled(void);
static int st_walk(int a, int b) { return (a * 7 + b * 3) & 0xffff; }
static void x87_extra(void) {      /* the ones that need a setup */
    static unsigned char bufA[0x3c0000 + 64], bufB[0x3c0000 + 64]; int k, diff = 0, i;
    struct { unsigned a; int (*o)(void); int (*r)(void); unsigned ptr; } t[2] = { { 0, FUN_00436300, FUN_00436300_recompiled, 0xa34c90 }, { 0, FUN_00440f90, FUN_00440f90_recompiled, 0x5d4cfc } };
    *(unsigned*)0xa26cec = 0x7e0; *(unsigned*)0xa2b188 = 0xf800; *(unsigned*)0x9dcd64 = 11;
    for (k = 0; k < 2; k++) {
        unsigned old = *(unsigned*)t[k].ptr; int d = 0;
        memset(bufA, 0, sizeof bufA); memset(bufB, 0, sizeof bufB);
        *(unsigned char**)t[k].ptr = bufA; t[k].o(); *(unsigned char**)t[k].ptr = bufB; t[k].r();
        *(unsigned*)t[k].ptr = old;
        d = memcmp(bufA, bufB, 0x3c0000) != 0; { int nz = 0, z; for (z = 0; z < 0x3c0000; z++) nz += bufA[z] != 0; printf("X87RESULT table %08x %s (nonzero bytes %d)\n", t[k].ptr, d ? "DIFFER" : "same", nz); }
    }
    printf("X87 consts 5a66ac=%g 5a66a8=%g 5a6520=%g\n", *(float*)0x5a66ac, *(float*)0x5a66a8, *(double*)0x5a6520);
    *(unsigned*)0xac7aa4 = (unsigned)st_walk;
    for (i = 0; i < 6; i++) ((unsigned char*)0xac6420)[i] = (unsigned char)(3 + i * 5);
    for (i = 0, k = 0; i < 4000; i++) {
        int av[5], r1, r2; av[0] = i % 7; av[1] = st_rand() & 0xffff; av[2] = st_rand() & 0xffff; av[3] = st_rand() & 0xffff; av[4] = st_rand() & 0xffff;
        if (i & 1) { av[1] &= 0x3ff; av[2] &= 0x3ff; av[3] &= 0x3ff; av[4] &= 0x3ff; }
        r1 = 0; r2 = 0; if (0) r1 = FUN_0042e750(av[0], av[1], av[2], av[3], av[4]); r2 = native_orig_call(0x0042e750, av, 5, 0);
        if ((r1 ^ r2) & 0xffff) { if (diff < 5) printf("X87 0042e750 %d %d %d %d %d ours=%x orig=%x\n", av[0], av[1], av[2], av[3], av[4], r1, r2); diff++; }
    }
    printf("X87RESULT FUN_0042e750 %d/4000 differ\n", diff);
}
#endif
static unsigned st_crc(const unsigned char* p, unsigned n) { unsigned h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
#ifdef X87_413720
int FUN_00413720(int, unsigned, unsigned); int FUN_00413720_recompiled(int, unsigned, unsigned);
static unsigned hist[0x540000 / 4];
static void x87_413720(void) {      /* subtitle line layout: whole data segment compared after the original and after the port */
    static unsigned char pre[0x540000], ra[0x540000], rb[0x540000]; int i, diff = 0, k;
    unsigned char* live = (unsigned char*)0x5c0000;
    for (i = 0; i < 4000; i++) {
        int line = i & 1; unsigned sidx = st_rand() % 40, tidx = st_rand() % 200; char* str = (char*)(0x5ffca0 + sidx * 0x141); int len = 1 + st_rand() % 60, c;
        for (c = 0; c < len; c++) { int r = st_rand() % 12; str[c] = r == 0 ? ' ' : r == 1 ? ',' : r == 2 ? '.' : r == 3 ? '!' : (char)('a' + st_rand() % 26); } str[len] = 0;
        ((unsigned*)0x80b4a0)[tidx] = (unsigned)(st_rand() % 300000); *(unsigned char*)0xa35fa3 = (unsigned char)(i / 3 % 3); ((unsigned*)0x5e2270)[0] = ((unsigned*)0x5e2270)[1] = (unsigned)(i / 5 % 2); *(unsigned*)0x6db2c0 = 0;
        memcpy(pre, live, sizeof pre);
        FUN_00413720(line, sidx, tidx); memcpy(ra, live, sizeof pre);
        memcpy(live, pre, sizeof pre);
        FUN_00413720_recompiled(line, sidx, tidx); memcpy(rb, live, sizeof pre);
        k = memcmp(ra, rb, sizeof pre);
        if (k) { int j, n = 0; for (j = 0; j < (int)sizeof pre; j++) if (ra[j] != rb[j]) { hist[j / 4]++; if (0) printf("X87 413720 mem %08x orig=%02x ours=%02x (str '%s' tidx %u)\n", 0x5c0000 + j, ra[j], rb[j], str, tidx); n++; } diff++; }
    }
    { int j; for (j = 0; j < 0x540000 / 4; j++) if (hist[j] > 20) printf("X87 413720 addr %08x differs %u times\n", 0x5c0000 + j * 4, hist[j]); }
    printf("X87RESULT FUN_00413720 %d/4000 differ\n", diff);
}
#endif
void native_selftest(void) {
    printf("X87 TABLES alpha858920=%08x colours9515e0=%08x\n", st_crc((unsigned char*)0x858920, 0x206 * 0x1c7), st_crc((unsigned char*)0x9515e0, 0x27 * 0x44 + 0x20));
    int i, k, total = 0, bad = 0;
    for (k = 0; x87_list[k].n; k++) {
        int diff = 0, n = 0;
        for (i = 0; i < 3000; i++) {
            int a0 = st_rand(), a1 = st_rand(), a2 = st_rand(), a3 = st_rand(), r1, r2;
            if (!i) { int q; for (q = 0; q < 8; q++) { ((float*)0xa0db40)[q] = 0.8f + 0.1f * q; ((float*)0x892760)[q] = 10.0f * q + 3.5f; } *(float*)0xa0db44 = 0.4444f; /* seed */ }
            *(unsigned char*)0xa839d4 = (unsigned char)(i / 7 % 7);      /* the resolution/mode byte some of the mappers switch on */
            if (i % 2) { a0 &= 0x7fff; a1 &= 0x7fff; a2 &= 0x7fff; a3 &= 0x7fff; } else { a0 &= 0xffff; a1 &= 0xffff; a2 &= 0xffff; a3 &= 0xffff; }
            r1 = x87_list[k].rec(a0, a1, a2, a3); r2 = x87_list[k].orig(a0, a1, a2, a3);
            n++; if (r1 != r2 && ((r1 ^ r2) & 0xffff)) { if (diff < 8) printf("X87 %s mode=%d a0=%d a1=%d a2=%d a3=%d ours=%08x orig=%08x\n", x87_list[k].n, *(unsigned char*)0xa839d4, a0, a1, a2, a3, r1, r2); diff++; }
        }
        printf("X87RESULT %s %d/%d differ (low 16 bits; the high half of some returns is leftover register garbage in the original)\n", x87_list[k].n, diff, n); total += n; bad += diff;
    }
#ifdef X87_EXTRA
    x87_extra();
#endif
#ifdef X87_413720
    x87_413720();
#endif
    printf("X87TOTAL %d calls, %d differ\n", total, bad); fflush(__acrt_iob_func(1));
}
