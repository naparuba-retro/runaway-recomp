#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sprites.h"

#define MAX_FRAMES 6000
#define MAXC 3000   /* coordinate sanity limits */
#define MAXR 1300

static unsigned short rd16(const unsigned char *p) { return (unsigned short)(p[0] | (p[1] << 8)); }
static unsigned int rd32(const unsigned char *p) { return (unsigned int)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }
static unsigned int argb565(unsigned short p) {
    unsigned r = ((p >> 11) & 31) * 255 / 31, g = ((p >> 5) & 63) * 255 / 63, b = (p & 31) * 255 / 31;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

/* span walkers: wide=1 -> layout A (u16 count), wide=0 -> layout B (u8 count) */
static long walk(const unsigned char *d, long len, long q, int ns, int wide, int *x0, int *y0, int *x1, int *y1) {
    int i;
    for (i = 0; i < ns; i++) {
        int x, y, c, hdr = wide ? 6 : 5;
        if (q + hdr > len) return -1;
        x = rd16(d + q); y = rd16(d + q + 2); c = wide ? rd16(d + q + 4) : d[q + 4]; q += hdr;
        if (c == 0 || x > MAXC || y > MAXR || q + 2L * c > len) return -1;
        if (x < *x0) *x0 = x;
        if (y < *y0) *y0 = y;
        if (x + c > *x1) *x1 = x + c;
        if (y + 1 > *y1) *y1 = y + 1;
        q += 2L * c;
    }
    return q;
}
static void paint(const unsigned char *d, long q, int ns, int wide, sp_frame *f) {
    int i;
    for (i = 0; i < ns; i++) {
        int x = rd16(d + q), y = rd16(d + q + 2), c = wide ? rd16(d + q + 4) : d[q + 4], k;
        q += wide ? 6 : 5;
        for (k = 0; k < c; k++) f->argb[(y - f->y) * f->w + (x - f->x) + k] = argb565(rd16(d + q + 2L * k));
        q += 2L * c;
    }
}
static int add_frame(sp_list *l, int block, int frame, const unsigned char *d, long q, int ns, int wide, int x0, int y0, int x1, int y1) {
    sp_frame *f;
    if (l->n >= MAX_FRAMES) return 0;
    l->f = (sp_frame *)realloc(l->f, (size_t)(l->n + 1) * sizeof(sp_frame));
    f = &l->f[l->n++]; f->block = block; f->frame = frame; f->x = x0; f->y = y0; f->w = x1 - x0; f->h = y1 - y0;
    f->argb = (unsigned int *)calloc((size_t)f->w * f->h, 4);
    paint(d, q, ns, wide, f);
    return 1;
}

static int try_a(const unsigned char *d, long len, int block, sp_list *l) {
    int n, x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
    if (len < 8) return 0;
    n = rd16(d);
    if (n == 0 || walk(d, len, 2, n, 1, &x0, &y0, &x1, &y1) != len) return 0;
    return add_frame(l, block, 0, d, 2, n, 1, x0, y0, x1, y1);
}
static int try_b(const unsigned char *d, long len, int block, sp_list *l) {
    int nf, i; long pos;
    for (nf = 1; nf < 700 && (long)nf * 14 <= len; nf++) {
        int ok = 1; pos = (long)nf * 14;
        for (i = 0; i < nf; i++) {
            const unsigned char *h = d + i * 14; int ns = rd16(h + 12), a = 1 << 30, b = 1 << 30, c = -1, e = -1; long end;
            if ((long)rd32(h) + (long)nf * 14 != pos) { ok = 0; break; }
            end = ns ? walk(d, len, pos, ns, 0, &a, &b, &c, &e) : pos;
            if (end < 0) { ok = 0; break; }
            pos = end;
        }
        if (ok && pos == len) {
            int added = 0; pos = (long)nf * 14;
            for (i = 0; i < nf; i++) {
                const unsigned char *h = d + i * 14; int ns = rd16(h + 12), a = 1 << 30, b = 1 << 30, c = -1, e = -1; long end;
                end = ns ? walk(d, len, pos, ns, 0, &a, &b, &c, &e) : pos;
                if (ns) added += add_frame(l, block, i, d, pos, ns, 0, a, b, c, e);
                pos = end;
            }
            return added;
        }
    }
    return 0;
}

int sp_load(const char *path, sp_list *out) {
    FILE *f = fopen(path, "rb"); unsigned T, cnt, *t; int i;
    out->f = NULL; out->n = 0;
    if (!f) return 0;
    if (fread(&T, 4, 1, f) != 1 || T < 16 || T > 4096 || (T & 7)) { fclose(f); return 0; }
    cnt = T / 8; t = (unsigned *)malloc(T);
    fseek(f, 0, SEEK_SET);
    if (fread(t, 4, T / 4, f) != T / 4) { free(t); fclose(f); return 0; }
    for (i = 4; i < (int)cnt; i++) {
        unsigned off = t[i], sz = t[cnt + i]; unsigned char *d;
        if (!sz || sz > 64u * 1024 * 1024) continue;
        d = (unsigned char *)malloc(sz);
        fseek(f, (long)off, SEEK_SET);
        if (fread(d, 1, sz, f) == sz) { if (!try_a(d, (long)sz, i, out)) try_b(d, (long)sz, i, out); }
        free(d);
    }
    free(t); fclose(f);
    return out->n;
}
void sp_free(sp_list *l) { int i; for (i = 0; i < l->n; i++) free(l->f[i].argb); free(l->f); l->f = NULL; l->n = 0; }
