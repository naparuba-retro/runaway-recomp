/* The French letters the game's own fonts draw as an asterisk or not at all (è ê â î ô û ù ï ë œ and their capitals): composed at run time
   from that font's letters and the accents of its é, É and ü. Nothing of the game is stored here. Pure C (no Windows), tested by french_test.py.
   A font: 7-byte records {u32 offset, u8 first_row, u8 rows, u8 width}; pixels rows*width, 0 = black outline .. 32 = white, above 32 = nothing.
   The game's map gives each byte its record; the fonts use records 0..190, there is room up to 246. */
#include <string.h>
#define FR_W 68            /* the game's line buffer: 34 rows of 68 */
#define FR_H 34
#define FR_FIRST 191
#define FR_NONE 255
#define FR_INK 8           /* a letter's body (grey in the small font, white in the subtitles), not its black outline */

typedef struct { int x, y; unsigned char p[FR_H][FR_W * 2]; int w; } FrPic;     /* one glyph on the line's rows */
static int fr_on(unsigned char v) { return v <= 32; }
static void fr_clear(FrPic* g) { memset(g->p, FR_NONE, sizeof g->p); g->w = 0; }
static void fr_put(FrPic* g, int x, int y, unsigned char v) {      /* two inks on one pixel: the lighter wins (white letter over black outline) */
    if (!fr_on(v) || x < 0 || y < 0 || x >= FR_W * 2 || y >= FR_H) return;
    if (!fr_on(g->p[y][x]) || v > g->p[y][x]) g->p[y][x] = v;
}
static int fr_load(FrPic* g, const unsigned char* table, const unsigned char* pix, long size, int idx) {
    const unsigned char* r = table + idx * 7; unsigned off; int x, y, start = r[4], rows = r[5], w = r[6];
    fr_clear(g);
    memcpy(&off, r, 4);
    if (!w || !rows || w > FR_W || start + rows > FR_H || off + (long)rows * w > size) return 0;
    for (y = 0; y < rows; y++) for (x = 0; x < w; x++) fr_put(g, x, start + y, pix[off + y * w + x]);
    g->w = w;
    return 1;
}
/* bounds of the inked pixels, or of the white ones (ink >= FR_INK) */
static int fr_box(const FrPic* g, int white, int y_end, int* x0, int* y0, int* x1, int* y1) {
    int x, y; *x0 = *y0 = 999; *x1 = *y1 = -1;
    for (y = 0; y < y_end; y++) for (x = 0; x < FR_W * 2; x++) if (fr_on(g->p[y][x]) && (!white || g->p[y][x] >= FR_INK)) {
        if (x < *x0) *x0 = x; if (x > *x1) *x1 = x; if (y < *y0) *y0 = y; if (y > *y1) *y1 = y;
    }
    return *x1 >= 0;
}
/* the accent of `marked` over `plain`: its rows down to the plain letter's top; .x = its centre relative to the letter's, .y = relative to the letter's top */
static int fr_accent(const FrPic* marked, const FrPic* plain, FrPic* a) {
    int x0, y0, x1, y1, mx0, my0, mx1, my1, ax0, ay0, ax1, ay1, x, y;
    if (!fr_box(plain, 1, FR_H, &x0, &y0, &x1, &y1) || !fr_box(marked, 0, FR_H, &mx0, &my0, &mx1, &my1) || my0 >= y0) return 0;
    fr_clear(a);
    for (y = my0; y < y0; y++) for (x = 0; x < FR_W; x++) fr_put(a, x, y - my0, marked->p[y][x]);
    if (!fr_box(a, 0, FR_H, &ax0, &ay0, &ax1, &ay1)) return 0;
    for (y = 0; y < FR_H; y++) for (x = 0; x + ax0 < FR_W * 2; x++) a->p[y][x] = a->p[y][x + ax0];
    a->w = ax1 - ax0 + 1;
    a->x = (ax0 + ax1) - (x0 + x1);        /* twice the offset of the centres */
    a->y = my0 - y0;
    return 1;
}
static void fr_mirror(const FrPic* in, FrPic* out) {
    int x, y; fr_clear(out); out->w = in->w; out->x = -in->x; out->y = in->y;
    for (y = 0; y < FR_H; y++) for (x = 0; x < in->w; x++) out->p[y][x] = in->p[y][in->w - 1 - x];
}
static void fr_circumflex(const FrPic* acute, FrPic* out) {      /* the accents are too squat to make a chevron of two: drawn, in the acute's size and ink */
    int x, y, x0, y0, x1, y1, ax0, ay0, ax1, ay1, ww, hh, mid, ink = 0, top;
    fr_clear(out);
    if (!fr_box(acute, 1, FR_H, &x0, &y0, &x1, &y1) || !fr_box(acute, 0, FR_H, &ax0, &ay0, &ax1, &ay1)) return;
    for (y = y0; y <= y1; y++) for (x = x0; x <= x1; x++) if (fr_on(acute->p[y][x]) && acute->p[y][x] > ink) ink = acute->p[y][x];
    ww = (x1 - x0 + 1) * 3 / 2; if (ww < 7) ww = 7; ww |= 1; mid = ww / 2;
    hh = y1 - y0 + 1; if (hh < 4) hh = 4;
    top = y1 - hh + 1; if (top < 1) top = 1;      /* same baseline as the acute, one row left for the outline */
    for (x = 0; x < ww; x++) {
        int d = x < mid ? mid - x : x - mid, from = top + d * (hh - 2) / mid;
        for (y = from; y < from + 2 && y < FR_H; y++) out->p[y][x + 1] = (unsigned char)ink;
    }
    for (y = 0; y < FR_H; y++) for (x = 0; x < ww + 3; x++) if (out->p[y][x] != ink) {      /* black around, one more pixel below and right (the shadow) */
        int i, j, near_ = 0;
        for (j = -2; j <= 1; j++) for (i = -2; i <= 1; i++) if (y + j >= 0 && x + i >= 0 && y + j < FR_H && out->p[y + j][x + i] == ink) near_ = 1;
        if (near_) out->p[y][x] = 0;
    }
    out->w = ww + 3; out->x = 0; out->y = acute->y - (y0 - top);
}
static void fr_dotless(FrPic* g) {      /* drop the dot of i: everything above the first row without white under it */
    int x0, y0, x1, y1, y, x, seen = 0;
    if (!fr_box(g, 1, FR_H, &x0, &y0, &x1, &y1)) return;
    for (y = y0; y <= y1; y++) {
        int white = 0; for (x = 0; x < FR_W; x++) white |= fr_on(g->p[y][x]) && g->p[y][x] >= FR_INK;
        if (white) seen = 1; else if (seen) { memset(g->p, FR_NONE, y * sizeof g->p[0]); return; }
    }
}
/* letter + accent; returns the picture, widened if the accent is wider than the letter */
static int fr_compose(const FrPic* letter, const FrPic* a, FrPic* out) {
    int x0, y0, x1, y1, x, y, ax, ay, shift;
    if (!fr_box(letter, 1, FR_H, &x0, &y0, &x1, &y1)) return 0;
    ax = (x0 + x1 + a->x - (a->w - 1)) / 2; ay = y0 + a->y; if (ay < 0) ay = 0;
    shift = ax < 0 ? -ax : 0;
    fr_clear(out); out->w = letter->w + shift > ax + shift + a->w ? letter->w + shift : ax + shift + a->w;
    for (y = 0; y < FR_H; y++) for (x = 0; x < letter->w; x++) fr_put(out, x + shift, y, letter->p[y][x]);
    for (y = 0; y + ay < FR_H; y++) for (x = 0; x < a->w; x++) fr_put(out, x + ax + shift, y + ay, a->p[y][x]);
    return out->w <= FR_W;
}
static int fr_store(const FrPic* g, unsigned char* table, unsigned char* pix, long size, long* used, int idx) {
    int x0, y0, x1, y1, x, y, rows; unsigned off = (unsigned)*used; unsigned char* r = table + idx * 7;
    if (!fr_box(g, 0, FR_H, &x0, &y0, &x1, &y1)) return 0;
    rows = y1 - y0 + 1;
    if (*used + (long)rows * g->w > size) return 0;
    for (y = 0; y < rows; y++) for (x = 0; x < g->w; x++) pix[off + y * g->w + x] = g->p[y0 + y][x];
    memcpy(r, &off, 4); r[4] = (unsigned char)y0; r[5] = (unsigned char)rows; r[6] = (unsigned char)g->w;
    *used += (long)rows * g->w;
    return 1;
}
/* cp1252: the letter to make, the plain letter, the mark (` ^ ") ; œ Œ are two letters joined */
static const unsigned char fr_list[][3] = {
    {0xE8,'e','`'}, {0xEA,'e','^'}, {0xEB,'e','"'}, {0xE2,'a','^'}, {0xEE,'i','^'}, {0xEF,'i','"'}, {0xF4,'o','^'}, {0xFB,'u','^'}, {0xF9,'u','`'},
    {0xC8,'E','`'}, {0xCA,'E','^'}, {0xCB,'E','"'}, {0xC0,'A','`'}, {0xC2,'A','^'}, {0xCE,'I','^'}, {0xCF,'I','"'}, {0xD4,'O','^'}, {0xDB,'U','^'}, {0xD9,'U','`'},
    {0x9C,'o','e'}, {0x8C,'O','E'} };
#define FR_COUNT ((int)(sizeof fr_list / sizeof *fr_list))

/* Adds the glyphs to one font (table: room for 247 records). map is the game's byte -> record table, read only; `out` receives the new one.
   A letter keeps record FR_FIRST+its rank in every font, so one map serves them all. Returns how many were made (0: not this kind of font). */
static int french_font(const unsigned char* map, unsigned char* out, unsigned char* table, unsigned char* pix, long size) {
    static FrPic e, ee, u, E, EE, U, UU, acute, Acute, dots, Dots, mark, letter, other, made;
    long used = 0; int i, n = 0, x, y, have_dots, have_Dots;
    for (i = 0; i < FR_FIRST; i++) { unsigned off; long end; memcpy(&off, table + i * 7, 4); end = off + (long)table[i * 7 + 5] * table[i * 7 + 6]; if (end > used && end <= size) used = end; }
    if (!fr_load(&e, table, pix, size, map['e']) || !fr_load(&ee, table, pix, size, map[0xE9]) || !fr_accent(&ee, &e, &acute)) return 0;
    if (!fr_load(&E, table, pix, size, map['E']) || !fr_load(&EE, table, pix, size, map[0xC9]) || !fr_accent(&EE, &E, &Acute)) Acute = acute;
    have_dots = fr_load(&u, table, pix, size, map['u']) && fr_load(&other, table, pix, size, map[0xFC]) && fr_accent(&other, &u, &dots);
    have_Dots = fr_load(&U, table, pix, size, map['U']) && fr_load(&UU, table, pix, size, map[0xDC]) && fr_accent(&UU, &U, &Dots);
    for (i = 0; i < FR_COUNT; i++) {
        int c = fr_list[i][0], base = fr_list[i][1], how = fr_list[i][2], cap = base >= 'A' && base <= 'Z';
        if (!fr_load(&letter, table, pix, size, map[base])) continue;
        if (how == 'e' || how == 'E') {        /* œ: the two letters, outlines overlapping */
            int ax0, ay0, ax1, ay1, bx0, by0, bx1, by1, dx;
            if (!fr_load(&other, table, pix, size, map[how]) || !fr_box(&letter, 1, FR_H, &ax0, &ay0, &ax1, &ay1) || !fr_box(&other, 1, FR_H, &bx0, &by0, &bx1, &by1)) continue;
            dx = ax1 - bx0 - 2; if (dx < 0 || dx + other.w > FR_W) continue;
            fr_clear(&made); made.w = dx + other.w;
            for (y = 0; y < FR_H; y++) { for (x = 0; x < letter.w; x++) fr_put(&made, x, y, letter.p[y][x]); for (x = 0; x < other.w; x++) fr_put(&made, x + dx, y, other.p[y][x]); }
        } else {
            if (base == 'i') fr_dotless(&letter);
            if (how == '`') fr_mirror(cap ? &Acute : &acute, &mark);
            else if (how == '^') fr_circumflex(cap ? &Acute : &acute, &mark);
            else { if (!(cap ? have_Dots : have_dots)) continue; mark = cap ? Dots : dots; mark.x = 0; }
            if (!fr_compose(&letter, &mark, &made)) continue;
        }
        if (fr_store(&made, table, pix, size, &used, FR_FIRST + i)) { out[c] = (unsigned char)(FR_FIRST + i); n++; }
    }
    return n;
}
