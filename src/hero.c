#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hero.h"

/* RESOURCE.000: a settings prefix, then a table of u32 file offsets. Each outfit/chapter group has 17 consecutive entries:
   [0] 152 frame headers (8 headings x 19 frames, 32 bytes each: u32 offset into the heading's buffer, u32 number of spans, ...),
   [1] 256 RGB565 palette, [2..9] one span buffer per heading, [10..] other data (not used here).
   A span is {u16 x, u16 y, u16 count, count palette indices}; x,y are in the frame's own box (head at y = 32, feet at about 446). */
static unsigned char *buf[HERO_DIRS];
static unsigned int hdr[152][8];
static unsigned short pal[256], tpal[256];
static int tint_r = 100, tint_g = 100, tint_b = 100;
static int ax[HERO_DIRS], ay[HERO_DIRS];          /* foot anchor of each heading (box coordinates) */
static int loaded, dfoot;
static unsigned char *headbuf[6]; static unsigned int headhdr[240][8]; static int head_ok;      /* the talking heads: 6 head sets x 40 mouth shapes */

static unsigned int rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static int rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }

void hero_tint(int r, int g, int b) {
    int i;
    if (r == tint_r && g == tint_g && b == tint_b && tpal[1]) return;
    tint_r = r; tint_g = g; tint_b = b;
    for (i = 0; i < 256; i++) {
        int pr = ((pal[i] >> 11) & 31) * r / 100, pg = ((pal[i] >> 5) & 63) * g / 100, pb = (pal[i] & 31) * b / 100;
        if (pr > 31) pr = 31; if (pg > 63) pg = 63; if (pb > 31) pb = 31;
        tpal[i] = (unsigned short)((pr << 11) | (pg << 5) | pb);
    }
}
void hero_free(void) { int i; for (i = 0; i < HERO_DIRS; i++) { free(buf[i]); buf[i] = NULL; } for (i = 0; i < 6; i++) { free(headbuf[i]); headbuf[i] = NULL; } head_ok = 0; loaded = 0; }

int hero_load(const char *path, int group) {
    FILE *f = fopen(path, "rb"); unsigned char tab[17 * 4 + 4], *h; unsigned int o[18]; int i, j, base;
    if (!f) return 1;
    hero_free();
    base = (15 + 17 * group) * 4;
    fseek(f, base, SEEK_SET);
    if (fread(tab, 1, sizeof tab, f) != sizeof tab) { fclose(f); return 1; }
    for (i = 0; i < 18; i++) o[i] = rd32(tab + i * 4);
    h = (unsigned char *)malloc(o[1] - o[0]);
    fseek(f, (long)o[0], SEEK_SET);
    if (!h || fread(h, 1, 152 * 32, f) != 152 * 32) { free(h); fclose(f); return 1; }
    for (i = 0; i < 152; i++) for (j = 0; j < 8; j++) hdr[i][j] = rd32(h + i * 32 + j * 4);
    free(h);
    fseek(f, (long)o[1], SEEK_SET);
    { unsigned char p[512]; if (fread(p, 1, 512, f) != 512) { fclose(f); return 1; } for (i = 0; i < 256; i++) pal[i] = (unsigned short)rd16(p + i * 2); }
    for (i = 0; i < HERO_DIRS; i++) {
        size_t n = o[3 + i] - o[2 + i];
        buf[i] = (unsigned char *)malloc(n);
        fseek(f, (long)o[2 + i], SEEK_SET);
        if (!buf[i] || fread(buf[i], 1, n, f) != n) { fclose(f); hero_free(); return 1; }
    }
    head_ok = 0;      /* the heads: blocks 10..15 are one span buffer per head set, block 16 the 6 x 40 frame headers (same layout as the body's) */
    { int okh = 1;
      for (i = 0; i < 6 && okh; i++) { size_t n = o[11 + i] - o[10 + i]; headbuf[i] = (unsigned char *)malloc(n); fseek(f, (long)o[10 + i], SEEK_SET); if (!headbuf[i] || fread(headbuf[i], 1, n, f) != n) okh = 0; }
      if (okh) { unsigned char hh[240 * 32]; fseek(f, (long)o[16], SEEK_SET); if (fread(hh, 1, sizeof hh, f) == sizeof hh) { for (i = 0; i < 240; i++) for (j = 0; j < 8; j++) headhdr[i][j] = rd32(hh + i * 32 + j * 4); head_ok = 1; } }
      if (!head_ok) for (i = 0; i < 6; i++) { free(headbuf[i]); headbuf[i] = NULL; } }
    fclose(f);
    for (i = 0; i < HERO_DIRS; i++) {      /* anchor = horizontal centre and bottom of the standing frame */
        const unsigned char *d = buf[i]; unsigned int p = hdr[i * HERO_FRAMES][0], k; int x0 = 9999, x1 = -1, y1 = -1;
        for (k = 0; k < hdr[i * HERO_FRAMES][1]; k++) {
            int x = rd16(d + p), y = rd16(d + p + 2), c = rd16(d + p + 4); p += 6 + c;
            if (x < x0) x0 = x; if (x + c > x1) x1 = x + c; if (y > y1) y1 = y;
        }
        ax[i] = (x0 + x1) / 2; ay[i] = y1;
    }
    loaded = 1; tint_r = tint_g = tint_b = -1; hero_tint(100, 100, 100);
    return 0;
}

/* ---- rendering. A frame = A: colour spans {x,y,count16, count x palette index}; then the alpha layer (hdr[3] records) and the
   shadow layer (hdr[2] records), both made of {x16,y16,flag8,count16} (flag 0: a run of full value, no data; else count bytes). */
#define LW 512
#define LH 512
static unsigned short lc[LW * LH]; static unsigned char la[LW * LH], ls[LW * LH];
static const unsigned char *dmap, *didx; static const unsigned short *dthr; static int dw, don;
void hero_set_depth(const unsigned char *map, int w, const unsigned char *idx, const unsigned short *thr, int on) { dmap = map; dw = w; didx = idx; dthr = thr; don = on; }

static const unsigned char *rhead_d; static const unsigned int *rhead_h;      /* the head frame to lay over the body (talking), or NULL */
static void render(const unsigned char *d, unsigned int p, const unsigned int *hd, int ax, int ay, unsigned short *dst, int w, int h, int fx, int fy, int scale) {
    unsigned int k; int minx = LW, maxx = -1, miny = LH, maxy = -1, dx0, dx1, dy0, dy1, dx, dy; long long s16, inv;
    memset(lc, 0, sizeof lc); memset(la, 0, sizeof la); memset(ls, 0, sizeof ls);
    for (k = 0; k < hd[1]; k++) {
        int x = rd16(d + p), y = rd16(d + p + 2), c = rd16(d + p + 4), i;
        const unsigned char *px = d + p + 6; p += 6 + c;
        if (y < 0 || y >= LH) continue;
        if (y < miny) miny = y; if (y > maxy) maxy = y;
        for (i = 0; i < c && x + i < LW; i++) lc[y * LW + x + i] = tpal[px[i]];
        if (x < minx) minx = x; if (x + c > maxx) maxx = x + c;
    }
    for (k = 0; k < 2; k++) {
        unsigned int n = k == 0 ? hd[3] : hd[2], r; unsigned char *L = k == 0 ? la : ls; int full = k == 0 ? 255 : 0x7c;
        for (r = 0; r < n; r++) {
            int x = rd16(d + p), y = rd16(d + p + 2), flag = d[p + 4], c = rd16(d + p + 5), i; p += 7;
            if (flag) { for (i = 0; i < c; i++) if (y >= 0 && y < LH && x + i < LW) L[y * LW + x + i] = d[p + i]; p += c; }
            else for (i = 0; i < c; i++) if (y >= 0 && y < LH && x + i < LW) L[y * LW + x + i] = (unsigned char)full;
        }
    }
    if (rhead_h) {      /* FUN_00431d20: the rows above 0x94 are cleared (colour and alpha), then the head's spans and alpha records are drawn over the body's */
        unsigned int hp = rhead_h[0], r; int yy;
        for (yy = miny; yy < 0x94 && yy < LH; yy++) { memset(&lc[yy * LW], 0, sizeof(unsigned short) * LW); memset(&la[yy * LW], 0, LW); }
        for (r = 0; r < rhead_h[1]; r++) {
            int x = rd16(rhead_d + hp), y = rd16(rhead_d + hp + 2), c = rd16(rhead_d + hp + 4), i; const unsigned char *px = rhead_d + hp + 6; hp += 6 + c;
            if (y < 0 || y >= LH) continue;
            if (y < miny) miny = y; if (y > maxy) maxy = y;
            for (i = 0; i < c && x + i < LW; i++) lc[y * LW + x + i] = tpal[px[i]];
            if (x < minx) minx = x; if (x + c > maxx) maxx = x + c;
        }
        for (r = 0; r < rhead_h[3]; r++) {
            int x = rd16(rhead_d + hp), y = rd16(rhead_d + hp + 2), flag = rhead_d[hp + 4], c = rd16(rhead_d + hp + 5), i; hp += 7;
            if (flag) { for (i = 0; i < c; i++) if (y >= 0 && y < LH && x + i < LW) la[y * LW + x + i] = rhead_d[hp + i]; hp += c; }
            else for (i = 0; i < c; i++) if (y >= 0 && y < LH && x + i < LW) la[y * LW + x + i] = 255;
        }
    }
    if (getenv("HERO_DBG")) { static int once; if (!once++) { int hist[256] = {0}, i, mnx = LW, mxx = -1, mny = LH, mxy = -1, y, x; for (y = 0; y < LH; y++) for (x = 0; x < LW; x++) if (ls[y * LW + x]) { hist[ls[y * LW + x]]++; if (x < mnx) mnx = x; if (x > mxx) mxx = x; if (y < mny) mny = y; if (y > mxy) mxy = y; }
        fprintf(stderr, "shadow recs=%u bbox %d,%d-%d,%d colour bbox %d,%d-%d,%d ay=%d\n", hd[2], mnx, mny, mxx, mxy, minx, miny, maxx, maxy, ay); for (i = 1; i < 256; i++) if (hist[i]) fprintf(stderr, " v%d:%d", i, hist[i]); fprintf(stderr, "\n"); } }
    if (maxx < 0) return;
    s16 = (long long)scale * 65536 / 455; inv = s16 ? (65536LL * 65536) / s16 : 0;       /* inv = source pixels per destination pixel, 16.16 */
    dx0 = fx + (int)(((long long)(minx - ax) * s16) >> 16) - 1; dx1 = fx + (int)(((long long)(maxx - ax) * s16) >> 16) + 1;
    dy0 = fy + (int)(((long long)(miny - ay) * s16) >> 16) - 1; dy1 = fy + (int)(((long long)(maxy + 1 - ay) * s16) >> 16) + 1;
    for (dy = dy0; dy <= dy1; dy++) {
        int sy0, sy1;
        if (dy < 0 || dy >= h) continue;
        sy0 = ay + (int)(((long long)(dy - fy) * inv) >> 16); sy1 = ay + (int)(((long long)(dy + 1 - fy) * inv) >> 16); if (sy1 <= sy0) sy1 = sy0 + 1;
        for (dx = dx0; dx <= dx1; dx++) {
            int sx0, sx1, sx, sy, n = 0, nc = 0, sr = 0, sg = 0, sb = 0, sa = 0, ss = 0; unsigned short *o;
            if (dx < 0 || dx >= w) continue;
            sx0 = ax + (int)(((long long)(dx - fx) * inv) >> 16); sx1 = ax + (int)(((long long)(dx + 1 - fx) * inv) >> 16); if (sx1 <= sx0) sx1 = sx0 + 1;
            for (sy = sy0; sy < sy1; sy++) {
                if (sy < 0 || sy >= LH) continue;
                for (sx = sx0; sx < sx1; sx++) {
                    unsigned short c; if (sx < 0 || sx >= LW) continue;
                    c = lc[sy * LW + sx]; n++;
                    sa += la[sy * LW + sx]; ss += ls[sy * LW + sx];
                    if (c) { sr += (c >> 11) & 31; sg += (c >> 5) & 63; sb += c & 31; nc++; }
                }
            }
            if (!n || (!sa && !ss)) continue;
            if (don && dmap && dthr[didx[dmap[dy * dw + dx]]] >= dfoot) continue;      /* behind something that is in front of the hero */
            o = &dst[dy * w + dx];
            if (ss) { int f = 256 - (ss / n) * 6 / 5; if (f < 0) f = 0; int r = (((*o >> 11) & 31) * f) >> 8, g = (((*o >> 5) & 63) * f) >> 8, b = ((*o & 31) * f) >> 8; *o = (unsigned short)((r << 11) | (g << 5) | b); }
            if (sa && nc) {
                int a = sa / n, r = sr / nc, g = sg / nc, b = sb / nc;
                if (a >= 250) *o = (unsigned short)((r << 11) | (g << 5) | b);
                else { int br = (*o >> 11) & 31, bg = (*o >> 5) & 63, bb = *o & 31; r = (br * (255 - a) + r * a) / 255; g = (bg * (255 - a) + g * a) / 255; b = (bb * (255 - a) + b * a) / 255; *o = (unsigned short)((r << 11) | (g << 5) | b); }
            }
        }
    }
}

void hero_draw_talk(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int frame, int shape) {
    static const int set_of_dir[8] = {0, 1, 2, 2, 3, 4, 4, 5};      /* the game's local_1c table of FUN_00431d20 */
    int set;
    if (!loaded || scale <= 0) return;
    if (!head_ok) { hero_draw(dst, w, h, fx, fy, scale, dir, frame); return; }
    dir &= 7; if (frame < 0 || frame >= HERO_FRAMES) frame = 0; if (shape < 0 || shape >= 40) shape = 0;
    set = set_of_dir[dir]; dfoot = fy;
    rhead_d = headbuf[set]; rhead_h = headhdr[set * 40 + shape];
    render(buf[dir], hdr[dir * HERO_FRAMES + frame][0], hdr[dir * HERO_FRAMES + frame], ax[dir], ay[dir], dst, w, h, fx, fy, scale);
    rhead_d = NULL; rhead_h = NULL;
}
void hero_draw(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int frame) {
    if (!loaded || scale <= 0) return;
    dir &= 7; if (frame < 0 || frame >= HERO_FRAMES) frame = 0;
    dfoot = fy;
    render(buf[dir], hdr[dir * HERO_FRAMES + frame][0], hdr[dir * HERO_FRAMES + frame], ax[dir], ay[dir], dst, w, h, fx, fy, scale);
}

/* ---- gestures: RESOURCE.001 = 432 u32 block offsets; block = 100 frame headers (32 bytes) + payloads, same span format as the walk buffers */
static FILE *gf; static unsigned int gtab[432]; static long gsize;
static unsigned char *gblk; static int gblk_id = -1, gblk_n; static unsigned int ghdr[100][8]; static int gax, gay, gfr;
static const int gset_of_dir[8] = {0, 1, 0, 2, 3, 4, 0, 5};      /* heading -> gesture set (the game's own table; the pure side views reuse the back set) */
int hero_gesture_open(const char *path) {
    unsigned char t[432 * 4]; int i;
    if (gf) fclose(gf);
    gf = fopen(path, "rb"); if (!gf) return 1;
    if (fread(t, 1, sizeof t, gf) != sizeof t) { fclose(gf); gf = NULL; return 1; }
    for (i = 0; i < 432; i++) gtab[i] = rd32(t + i * 4);
    fseek(gf, 0, SEEK_END); gsize = ftell(gf); gblk_id = -1;
    return 0;
}
static int gesture_block(int dir, int outfit, int pos) { return ((gset_of_dir[dir & 7] + outfit * 6) * 2) * 6 + pos; }
static int gesture_load(int b) {
    long n; int i;
    if (b == gblk_id) return gblk_n > 0;
    gblk_id = b; gblk_n = 0;
    if (!gf || b < 0 || b >= 432 || !gtab[b]) return 0;
    n = 1300000; if (gtab[b] + n > (unsigned long)gsize) n = gsize - gtab[b];
    free(gblk); gblk = (unsigned char *)malloc(n);
    if (!gblk) return 0;
    fseek(gf, (long)gtab[b], SEEK_SET);
    if ((long)fread(gblk, 1, n, gf) != n || n < 3200) return 0;
    for (i = 0; i < 100; i++) { int j; for (j = 0; j < 8; j++) ghdr[i][j] = rd32(gblk + i * 32 + j * 4); if (i && !ghdr[i][1]) break; gblk_n = i + 1; }
    { /* anchor from the first frame, like the walk buffers */
        unsigned int p = 3200 + ghdr[0][0], k; int x0 = 9999, x1 = -1, y1 = -1;
        for (k = 0; k < ghdr[0][1]; k++) { int x = rd16(gblk + p), y = rd16(gblk + p + 2), c = rd16(gblk + p + 4); p += 6 + c; if (x < x0) x0 = x; if (x + c > x1) x1 = x + c; if (y > y1) y1 = y; }
        gax = (x0 + x1) / 2; gay = y1;
    }
    return gblk_n > 0;
}
int hero_gesture_frames(int dir, int outfit, int pos) { return gesture_load(gesture_block(dir, outfit, pos)) ? gblk_n : 0; }
void hero_draw_gesture(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int outfit, int pos, int frame) {
    if (!loaded || scale <= 0 || !gesture_load(gesture_block(dir, outfit, pos))) { hero_draw(dst, w, h, fx, fy, scale, dir, 0); return; }
    if (frame < 0) frame = 0; if (frame >= gblk_n) frame = gblk_n - 1;
    dfoot = fy;
    render(gblk, 3200 + ghdr[frame][0], ghdr[frame], gax, gay, dst, w, h, fx, fy, scale);
}
int hero_height(int scale) { return 415 * scale / 455; }
