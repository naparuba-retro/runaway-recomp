/* The hint notebook: definitions, rules, pages and input.  See carnet.h, docs/design-astuces.md and astuces/FORMAT.md. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "carnet.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

/* ---------------------------------------------------------------- json (our own files: UTF-8, no surprises) */
typedef struct J { int type; char* key; char* str; double num; struct J* child, * next; } J;      /* 0 null, 1 number, 2 string, 3 array, 4 object */

static void skip(const char** p) { while (**p == ' ' || **p == '\n' || **p == '\r' || **p == '\t' || **p == ',' || **p == ':') (*p)++; }
static char* jstring(const char** p) {
    const char* s = *p + 1; char* out = (char*)malloc(strlen(s) + 1), * d = out;
    while (*s && *s != '"') {
        if (*s == '\\' && s[1]) {
            s++;
            if (*s == 'n') *d++ = '\n';
            else if (*s == 'u') { unsigned c = 0; int i; for (i = 0; i < 4 && s[1]; i++) { char h = *++s; c = c * 16 + (h <= '9' ? h - '0' : (h | 32) - 'a' + 10); }
                if (c < 0x80) *d++ = (char)c; else if (c < 0x800) { *d++ = (char)(0xc0 | c >> 6); *d++ = (char)(0x80 | (c & 63)); } else { *d++ = (char)(0xe0 | c >> 12); *d++ = (char)(0x80 | (c >> 6 & 63)); *d++ = (char)(0x80 | (c & 63)); } }
            else *d++ = *s;
            s++;
        } else *d++ = *s++;
    }
    *d = 0; *p = *s ? s + 1 : s; return out;
}
static J* jparse(const char** p, int depth) {
    J* j = (J*)calloc(1, sizeof(J));
    skip(p);
    if (depth > 24) return j;
    if (**p == '{' || **p == '[') {
        int obj = **p == '{'; J** tail = &j->child; j->type = obj ? 4 : 3; (*p)++;
        for (;;) {
            char* key = 0; J* c;
            skip(p);
            if (!**p) break;
            if (**p == '}' || **p == ']') { (*p)++; break; }
            if (obj) { if (**p != '"') break; key = jstring(p); }
            c = jparse(p, depth + 1); c->key = key; *tail = c; tail = &c->next;
        }
    } else if (**p == '"') { j->type = 2; j->str = jstring(p); }
    else if (**p == '-' || (**p >= '0' && **p <= '9')) { char* e; j->type = 1; j->num = strtod(*p, &e); *p = e; }
    else { while (**p >= 'a' && **p <= 'z') (*p)++; }
    return j;
}
static void jfree(J* j) { while (j) { J* n = j->next; jfree(j->child); free(j->key); free(j->str); free(j); j = n; } }
static J* jget(J* o, const char* k) { J* c; if (!o || o->type != 4) return 0; for (c = o->child; c; c = c->next) if (c->key && !strcmp(c->key, k)) return c; return 0; }
static const char* jstr(J* o, const char* k) { J* c = jget(o, k); return c && c->type == 2 ? c->str : ""; }

/* ---------------------------------------------------------------- the definitions */
static char root[MAX_PATH];
static void find_root(int game) {
    char e[MAX_PATH], * s;
    if (GetEnvironmentVariableA("RUNAWAY_HINTS", e, sizeof e)) { _snprintf(root, sizeof root - 1, "%s\\r%d", e, game); return; }
    GetModuleFileNameA(0, e, sizeof e); s = strrchr(e, '\\'); if (s) *s = 0;
    _snprintf(root, sizeof root - 1, "%s\\astuces\\r%d", e, game);
    if (GetFileAttributesA(root) == INVALID_FILE_ATTRIBUTES) _snprintf(root, sizeof root - 1, "astuces\\r%d", game);
}
static J* load(const char* lang, const char* name) {
    char path[MAX_PATH]; FILE* f; long n; char* t; const char* p; J* j;
    _snprintf(path, sizeof path - 1, "%s\\%s%s%s", root, lang ? lang : "", lang ? "\\" : "", name); path[sizeof path - 1] = 0;
    f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    t = (char*)malloc(n + 1); n = (long)fread(t, 1, n, f); t[n] = 0; fclose(f);
    p = t; if ((unsigned char)p[0] == 0xef) p += 3;
    j = jparse(&p, 0); free(t); return j;
}
static struct { int game, chapter, have; J* keys, * steps, * text, * fr, * names; } D;
static int use_chapter(const Carnet* c) {
    int ch = c->chapter ? c->chapter() : 0; char file[32], lang[16];
    if (ch < 1 || ch > 9) return 0;
    if (D.game == c->game && D.chapter == ch) return D.have;
    jfree(D.keys); jfree(D.steps); jfree(D.text); jfree(D.fr); jfree(D.names); memset(&D, 0, sizeof D);
    D.game = c->game; D.chapter = ch;
    find_root(c->game);
    if (!GetEnvironmentVariableA("RUNAWAY_LANG", lang, sizeof lang)) strcpy(lang, "fr");
    sprintf(file, "chapitre%d.json", ch);
    D.keys = load(0, "cles.json"); D.steps = load(0, file); D.fr = load("fr", file);
    D.text = strcmp(lang, "fr") ? load(lang, file) : 0;
    D.names = load(lang, "objets.json"); if (!D.names) D.names = load("fr", "objets.json");
    D.have = D.keys && D.steps && D.fr && jget(D.steps, "etapes");
    printf("carnet: chapter %d, %s from %s\n", ch, D.have ? "hints" : "no hints", root); fflush(stdout);
    return D.have;
}
/* a text of a step: the chosen language, else French */
static const char* text_of(const char* step, const char* field) {
    const char* s = jstr(jget(D.text, step), field);
    return *s ? s : jstr(jget(D.fr, step), field);
}
static const char* gesture_text(const char* step, const char* id) {
    const char* s = jstr(jget(jget(D.text, step), "reponse"), id);
    return *s ? s : jstr(jget(jget(D.fr, step), "reponse"), id);
}

/* ---------------------------------------------------------------- the rules */
static int inv[64], inv_n;
static int address_readable(unsigned a) {
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery((void*)(uintptr_t)a, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}
static int key_true(const Carnet* c, const char* name) {
    J* k = jget(jget(D.keys, "cles"), name); const char* type; J* ch, * id;
    if (!k) k = jget(D.keys, name);
    if (!k) return 0;
    type = jstr(k, "type"); ch = jget(k, "chapitre"); id = jget(k, "id");
    if (ch && (int)ch->num != D.chapter) return 0;
    if (!strcmp(type, "objet")) {
        if (id && id->type == 1) { int i; for (i = 0; i < inv_n; i++) if (inv[i] == (int)id->num) return 1; return 0; }
        { const char* n = jstr(D.names, name); WCHAR w[128]; char ansi[128];
          if (!*n || !c->has_name) return 0;
          MultiByteToWideChar(CP_UTF8, 0, n, -1, w, 128); WideCharToMultiByte(1252, 0, w, -1, ansi, sizeof ansi, 0, 0);
          return c->has_name(ansi); }
    }
    if (!strcmp(type, "lieu")) return id && c->room && c->room() == (int)id->num;
    if (!strcmp(type, "drapeau")) {
        unsigned a = strtoul(jstr(k, "adresse"), 0, 0); J* v = jget(k, "valeur"), * min = jget(k, "au_moins"); unsigned char b;
        if (!a || !address_readable(a)) return 0;
        b = *(unsigned char*)(uintptr_t)a;
        return min ? b >= (int)min->num : v ? b == (int)v->num : b != 0;
    }
    return 0;
}
static int cond(const Carnet* c, J* e) {
    J* x;
    if (!e || e->type == 0) return 0;
    if (e->type == 2) return key_true(c, e->str);
    if ((x = jget(e, "non")) != 0) return !cond(c, x);
    if ((x = jget(e, "tous")) != 0) { J* y; for (y = x->child; y; y = y->next) if (!cond(c, y)) return 0; return 1; }
    if ((x = jget(e, "un")) != 0) { J* y; for (y = x->child; y; y = y->next) if (cond(c, y)) return 1; return 0; }
    return 0;
}
#define MAX_STEPS 96
static J* step[MAX_STEPS]; static int nstep, done[MAX_STEPS], open_[MAX_STEPS], nopen;
static int step_index(const char* id) { int i; for (i = 0; i < nstep; i++) if (!strcmp(jstr(step[i], "id"), id)) return i; return -1; }
static void evaluate(const Carnet* c) {
    J* s, * a; int i, k, again;
    nstep = 0; nopen = 0;
    inv_n = c->items ? c->items(inv, 64) : 0;
    for (s = jget(D.steps, "etapes")->child; s && nstep < MAX_STEPS; s = s->next) step[nstep++] = s;
    for (i = 0; i < nstep; i++) done[i] = cond(c, jget(step[i], "fait"));
    do {      /* rule 1: a step that comes after it is done */
        again = 0;
        for (i = 0; i < nstep; i++) if (done[i]) for (a = jget(step[i], "apres") ? jget(step[i], "apres")->child : 0; a; a = a->next) { k = a->type == 2 ? step_index(a->str) : -1; if (k >= 0 && !done[k]) done[k] = again = 1; }
    } while (again);
    for (i = 0; i < nstep; i++) {
        int ok = !done[i];
        for (a = jget(step[i], "apres") ? jget(step[i], "apres")->child : 0; a && ok; a = a->next) { k = a->type == 2 ? step_index(a->str) : -1; if (k >= 0 && !done[k]) ok = 0; }
        if (ok) open_[nopen++] = i;
    }
}
void carnet_report(const Carnet* c) {
    int i;
    if (!use_chapter(c)) { printf("carnet: report: chapter %d, no hints\n", c->chapter ? c->chapter() : 0); return; }
    evaluate(c);
    printf("carnet: report: chapter %d, items", D.chapter);
    for (i = 0; i < inv_n; i++) printf(" %d", inv[i]);
    printf(", open:");
    for (i = 0; i < nopen; i++) printf(" %s", jstr(step[open_[i]], "id"));
    printf("\n"); fflush(stdout);
}
int carnet_ready(const Carnet* c) { return use_chapter(c); }

/* how far the player has gone with each objective, until the game is closed */
static struct { int chapter; char id[48]; int level, shown; } memo[128]; static int nmemo;
static int memo_of(const char* id) {
    int i; for (i = 0; i < nmemo; i++) if (memo[i].chapter == D.chapter && !strcmp(memo[i].id, id)) return i;
    if (nmemo == 128) nmemo = 0;
    memo[nmemo].chapter = D.chapter; strncpy(memo[nmemo].id, id, 47); memo[nmemo].id[47] = 0; memo[nmemo].level = 1; memo[nmemo].shown = 1;
    return nmemo++;
}

/* ---------------------------------------------------------------- drawing.  All in the design's units (a 1280 x 800 screen), scaled to the picture */
#define INK RGB(52, 38, 26)
#define PALE RGB(135, 115, 95)
#define PAPER RGB(244, 234, 210)
#define CARD RGB(255, 250, 236)
#define GOLD RGB(248, 204, 92)
#define LINE_ RGB(205, 190, 160)
#define GREEN RGB(90, 130, 60)

static struct {
    HDC dc; HBITMAP bm; unsigned* bits; HDC bg; HBITMAP bgbm; unsigned* bgbits;
    int w, h, top; unsigned* clean;
    int sel;                    /* which open step is shown, -1 = the list */
    int mx, my, pointer, down, press; DWORD press_at; int fill;      /* press: what is under the pressed finger */
    int closing;
} U;
static int open_flag;
int carnet_is_open(void) { return open_flag; }

static int S(int v) { return v * (U.h - U.top) / 800; }
static int PX(void) { return U.w - S(620); }              /* the left edge of the page */
static int X(int x) { return PX() + S(x - 660); }         /* design x (the page starts at 660) */
static int Y(int y) { return U.top + S(y); }
static HFONT font(int size, int bold, const char* face, int strike) {
    return CreateFontA(-S(size), 0, 0, 0, bold ? 600 : 400, 0, 0, strike, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face);
}
static void box(int x0, int y0, int x1, int y1, int round, int fill, int edge, int pen) {
    HBRUSH b = fill >= 0 ? CreateSolidBrush((COLORREF)fill) : 0;
    HPEN p = edge >= 0 ? CreatePen(PS_SOLID, S(pen) < 1 ? 1 : S(pen), (COLORREF)edge) : 0;
    HGDIOBJ ob = SelectObject(U.dc, b ? (HGDIOBJ)b : GetStockObject(NULL_BRUSH)), op = SelectObject(U.dc, p ? (HGDIOBJ)p : GetStockObject(NULL_PEN));
    RoundRect(U.dc, x0, y0, x1, y1, round, round);
    SelectObject(U.dc, ob); SelectObject(U.dc, op); if (b) DeleteObject(b); if (p) DeleteObject(p);
}
static void stroke(const int* pt, int n, int width, COLORREF col) {      /* design coordinates */
    LOGBRUSH lb = { BS_SOLID, col, 0 }; HPEN p = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, S(width) < 1 ? 1 : S(width), &lb, 0, 0);
    HGDIOBJ old = SelectObject(U.dc, p); int i;
    MoveToEx(U.dc, X(pt[0]), Y(pt[1]), 0);
    for (i = 1; i < n; i++) LineTo(U.dc, X(pt[2 * i]), Y(pt[2 * i + 1]));
    SelectObject(U.dc, old); DeleteObject(p);
}
/* a paragraph at (x, y) of the design, wrapped to `width`; returns the y below it.  draw = 0: only measure */
static int para(const char* utf8, int x, int y, int width, int size, int bold, const char* face, int strike, COLORREF col, int draw) {
    WCHAR w[1200]; RECT r; HFONT f = font(size, bold, face, strike); HGDIOBJ old = SelectObject(U.dc, f); int h;
    if (!MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 1200)) w[0] = 0;
    r.left = X(x); r.top = Y(y); r.right = r.left + S(width); r.bottom = r.top + 4000;
    DrawTextW(U.dc, w, -1, &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    h = r.bottom - r.top;
    if (draw) { r.right = r.left + S(width); SetTextColor(U.dc, col); DrawTextW(U.dc, w, -1, &r, DT_WORDBREAK | DT_NOPREFIX); }
    SelectObject(U.dc, old); DeleteObject(f);
    return y + (h * 800 + (U.h - U.top) - 1) / (U.h - U.top);
}
static void centred(const char* utf8, int cx, int cy, int size, int bold, COLORREF col) {
    WCHAR w[256]; SIZE z; HFONT f = font(size, bold, "Segoe UI", 0); HGDIOBJ old = SelectObject(U.dc, f); int n;
    n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 256); if (n) n--;
    GetTextExtentPoint32W(U.dc, w, n, &z); SetTextColor(U.dc, col);
    TextOutW(U.dc, X(cx) - z.cx / 2, Y(cy) - z.cy / 2, w, n);
    SelectObject(U.dc, old); DeleteObject(f);
}

static void icon_at(HDC dc, int cx, int cy, int r, int lit) {
    HBRUSH b = CreateSolidBrush(lit ? GOLD : RGB(58, 42, 18)); HPEN p = CreatePen(PS_SOLID, r / 8, RGB(216, 168, 88)), q;
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p); int u = r, k; COLORREF c = lit ? RGB(30, 20, 10) : RGB(216, 168, 88);
    Ellipse(dc, cx - r, cy - r, cx + r, cy + r);
    q = CreatePen(PS_SOLID, r / 9 < 2 ? 2 : r / 9, c);
    SelectObject(dc, q); SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, cx - u * 2 / 5, cy - u * 11 / 20, cx + u / 2, cy + u * 11 / 20, u / 4, u / 4);
    for (k = -1; k <= 1; k++) { MoveToEx(dc, cx - u * 11 / 20, cy + k * u / 3, 0); LineTo(dc, cx - u / 4, cy + k * u / 3); }
    for (k = -1; k <= 1; k += 2) { MoveToEx(dc, cx - u / 12, cy + k * u / 7, 0); LineTo(dc, cx + u / 4, cy + k * u / 7); }
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p); DeleteObject(q);
}
void carnet_icon(void* dc, int cx, int cy, int r, int lit) { icon_at((HDC)dc, cx, cy, r, lit); }

/* the zones of the page that answer a touch */
enum { H_NONE, H_CLOSE, H_BACK, H_MORE, H_ROW };      /* H_ROW + n */
static struct { int x0, y0, x1, y1, what; } hot[40]; static int nhot;
static void zone(int x0, int y0, int x1, int y1, int what) { if (nhot < 40) { hot[nhot].x0 = X(x0); hot[nhot].y0 = Y(y0); hot[nhot].x1 = X(x1); hot[nhot].y1 = Y(y1); hot[nhot].what = what; nhot++; } }
static int zone_at(int x, int y) {
    int i; for (i = 0; i < nhot; i++) if (x >= hot[i].x0 && x < hot[i].x1 && y >= hot[i].y0 && y < hot[i].y1) return hot[i].what;
    return x < PX() ? H_CLOSE : H_NONE;
}

static void header(const char* title, int back) {
    static const int cross1[] = { 1213, 41, 1239, 67 }, cross2[] = { 1239, 41, 1213, 67 }, arrow[] = { 758, 36, 736, 54, 758, 72 };
    box(X(1190), Y(18), X(1262), Y(90), S(72), -1, LINE_, 3); stroke(cross1, 2, 5, INK); stroke(cross2, 2, 5, INK); zone(1176, 8, 1276, 104, H_CLOSE);
    if (back) { box(X(712), Y(18), X(784), Y(90), S(72), -1, LINE_, 3); stroke(arrow, 3, 5, INK); zone(700, 8, 800, 104, H_BACK); }
    para(title, back ? 804 : 714, 38, 340, 26, 0, "Segoe UI", 0, PALE, 1);
}
static void big_button(const char* label, int gold, int part) {
    box(X(712), Y(640), X(1246), Y(720), S(80), gold ? (int)GOLD : (int)PAPER, -1, 0);
    if (part > 0) {      /* it fills while the finger holds it */
        HRGN r = CreateRectRgn(X(712), Y(640), X(712) + S(534) * part / 100, Y(720));
        SelectClipRgn(U.dc, r); box(X(712), Y(640), X(1246), Y(720), S(80), (int)GOLD, -1, 0); SelectClipRgn(U.dc, 0); DeleteObject(r);
    }
    box(X(712), Y(640), X(1246), Y(720), S(80), -1, (int)INK, 3);
    centred(label, 979, 680, 30, 1, INK);
    zone(712, 640, 1246, 720, H_MORE);
}

static void draw_list(const Carnet* c) {
    int i, y = 230;
    (void)c;
    header("Carnet", 0);
    para("O\xc3\xb9 j'en suis", 714, 124, 520, 34, 1, "Segoe Print", 0, INK, 1);
    for (i = 0; i < nopen && i < 4; i++) {
        const char* id = jstr(step[open_[i]], "id"), * t = text_of(id, "titre"); int h = para(t, 736, 0, 440, 30, 1, "Segoe UI", 0, INK, 0);
        box(X(712), Y(y), X(1246), Y(y + 120), S(32), (int)CARD, (int)LINE_, 3);
        para(t, 736, y + 60 - h / 2, 440, 30, 1, "Segoe UI", 0, INK, 1);
        { int a[6] = { 1204, y + 44, 1222, y + 60, 1204, y + 76 }; stroke(a, 3, 5, INK); }
        zone(712, y, 1246, y + 120, H_ROW + i);
        y += 134;
    }
}
static void draw_step(const Carnet* c) {
    const char* id = jstr(step[open_[U.sel]], "id"); int m = memo_of(id), level = memo[m].level, y, k;
    J* g[24], * a; int ng = 0, size = 30, yt;
    for (a = jget(step[open_[U.sel]], "reponse") ? jget(step[open_[U.sel]], "reponse")->child : 0; a && ng < 24; a = a->next) g[ng++] = a;
    header(level < 3 ? "Objectif" : "Solution", nopen > 1 || level == 3);
    y = para(text_of(id, "titre"), 714, 116, 520, 32, 1, "Segoe Print", 0, INK, 1) + 12;
    box(X(714), Y(y), X(1246), Y(y + 3), 0, (int)LINE_, -1, 0); y += 22;
    if (level < 3) {
        for (;;) {      /* long texts get a smaller letter rather than running under the button */
            yt = para(text_of(id, "indice"), 714, y, 520, size, 0, "Segoe UI", 0, INK, 0) + 22;
            if (level > 1) yt = para(text_of(id, "piste"), 714, yt, 520, size, 0, "Segoe UI", 0, INK, 0);
            if (yt <= 628 || size <= 20) break;
            size -= 2;
        }
        y = para(text_of(id, "indice"), 714, y, 520, size, 0, "Segoe UI", 0, level == 1 ? INK : PALE, 1) + 22;
        if (level > 1) para(text_of(id, "piste"), 714, y, 520, size, 0, "Segoe UI", 0, INK, 1);
        big_button(level == 1 ? "Encore un peu d'aide" : "Maintenir pour la solution", 0, level == 2 ? U.fill : 0);
    } else {
        int shown = memo[m].shown > ng ? ng : memo[m].shown, first = 0; char num[32];
        for (;;) {      /* the earliest gestures leave the page when they no longer fit */
            yt = y; for (k = first; k < shown; k++) yt = para(gesture_text(id, jstr(g[k], "id")), 764, yt, 480, size, 0, "Segoe UI", 0, INK, 0) + 18;
            if (yt <= 628) break;
            if (size > 24) size -= 2; else if (first < shown - 1) first++; else break;
        }
        for (k = first; k < shown; k++) {
            int over = k < shown - 1 || cond(c, jget(g[k], "fait"));
            if (over) { int tick[6] = { 716, y + 20, 724, y + 30, 740, y + 8 }; stroke(tick, 3, 5, GREEN); }
            else { sprintf(num, "%d", k + 1); para(num, 716, y, 40, size, 1, "Segoe UI", 0, INK, 1); }
            y = para(gesture_text(id, jstr(g[k], "id")), 764, y, 480, size, 0, "Segoe UI", over, over ? PALE : INK, 1) + 18;
        }
        if (shown < ng) big_button("Geste suivant", 1, 0);
        sprintf(num, "geste %d sur %d", shown, ng); centred(num, 979, 750, 22, 0, PALE);
        return;
    }
    for (k = 0; k < 3; k++) {
        static const char* names[3] = { "indice", "piste", "solution" }; int x = 850 + k * 130;
        box(X(x - 10), Y(737), X(x + 10), Y(757), S(20), k < level ? (int)INK : -1, (int)INK, 3);
        centred(names[k], x, 778, 20, 0, PALE);
    }
}

static void render(const Carnet* c) {
    int y; HGDIOBJ op;
    memcpy(U.bits, U.bgbits, (size_t)U.w * U.h * 4);
    nhot = 0;
    box(PX(), U.top, U.w + 2, U.h + 2, 0, (int)PAPER, -1, 0);
    for (y = 40; y < 790; y += 56) {      /* the spiral */
        HPEN p; box(X(674), Y(y), X(690), Y(y + 16), S(16), (int)RGB(90, 70, 52), -1, 0);
        p = CreatePen(PS_SOLID, S(5) < 1 ? 1 : S(5), RGB(175, 175, 180)); op = SelectObject(U.dc, p);
        Arc(U.dc, X(646), Y(y - 6), X(684), Y(y + 18), X(678), Y(y - 6), X(684), Y(y + 12));
        SelectObject(U.dc, op); DeleteObject(p);
    }
    if (!nopen) { header("Carnet", 0); para("Rien \xc3\xa0 signaler ici pour le moment.", 714, 200, 500, 30, 0, "Segoe UI", 0, INK, 1); }
    else if (U.sel < 0) draw_list(c);
    else draw_step(c);
    if (U.pointer && !c->finger) {      /* the game's own cursor is not drawn while it waits */
        POINT a[7] = { { 0, 0 }, { 0, 24 }, { 6, 18 }, { 10, 27 }, { 14, 25 }, { 10, 17 }, { 17, 17 } }; int i; HGDIOBJ ob, opp;
        for (i = 0; i < 7; i++) { a[i].x += U.mx; a[i].y += U.my; }
        ob = SelectObject(U.dc, GetStockObject(WHITE_BRUSH)); opp = SelectObject(U.dc, GetStockObject(BLACK_PEN)); Polygon(U.dc, a, 7); SelectObject(U.dc, ob); SelectObject(U.dc, opp);
    }
    GdiFlush();
}
static void shot(void) {      /* tests only: RUNAWAY_CARNET_SHOT=file gets the last page drawn */
    char path[MAX_PATH]; FILE* f; BITMAPFILEHEADER bf; BITMAPINFOHEADER bi;
    if (!GetEnvironmentVariableA("RUNAWAY_CARNET_SHOT", path, sizeof path) || (f = fopen(path, "wb")) == 0) return;
    memset(&bf, 0, sizeof bf); memset(&bi, 0, sizeof bi);
    bf.bfType = 0x4d42; bf.bfOffBits = sizeof bf + sizeof bi; bf.bfSize = bf.bfOffBits + U.w * U.h * 4;
    bi.biSize = sizeof bi; bi.biWidth = U.w; bi.biHeight = -U.h; bi.biPlanes = 1; bi.biBitCount = 32;
    fwrite(&bf, sizeof bf, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(U.bits, 4, (size_t)U.w * U.h, f); fclose(f);
}

/* ---------------------------------------------------------------- input */
static void act(int what) {
    int m = -1; const char* id;
    if (what == H_CLOSE) { U.closing = 1; return; }
    if (U.sel >= 0 && nopen) { id = jstr(step[open_[U.sel]], "id"); m = memo_of(id); }
    if (what == H_BACK) {
        if (m >= 0 && memo[m].level == 3 && nopen == 1) memo[m].level = 2;
        else if (nopen > 1) U.sel = -1;
        else U.closing = 1;
    } else if (what >= H_ROW && what - H_ROW < nopen) U.sel = what - H_ROW;
    else if (what == H_MORE && m >= 0) {
        if (memo[m].level == 1) memo[m].level = 2;
        else if (memo[m].level == 2) { memo[m].level = 3; memo[m].shown = 1; }
        else { J* r = jget(step[open_[U.sel]], "reponse"), * a; int n = 0; for (a = r ? r->child : 0; a; a = a->next) n++; if (memo[m].shown < n) memo[m].shown++; }
    }
}
static int holding_wanted(void) { return U.sel >= 0 && nopen && memo[memo_of(jstr(step[open_[U.sel]], "id"))].level == 2; }

typedef struct { WORD buttons; BYTE l, r; SHORT lx, ly, rx, ry; } Pad;
typedef struct { DWORD packet; Pad pad; } PadState;
static WORD pad_buttons(void) {      /* a gamepad, if the system has the library (the Deck does) */
    static DWORD (WINAPI* get)(DWORD, PadState*); static int tried; PadState s;
    if (!tried) { HMODULE h = LoadLibraryA("xinput1_3.dll"); if (!h) h = LoadLibraryA("xinput9_1_0.dll"); tried = 1; if (h) get = (DWORD (WINAPI*)(DWORD, PadState*))GetProcAddress(h, "XInputGetState"); }
    return get && get(0, &s) == 0 ? s.pad.buttons : 0;
}

static int make_dib(HDC* dc, HBITMAP* bm, unsigned** bits, int w, int h) {
    BITMAPINFO bi; void* p = 0;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    *dc = CreateCompatibleDC(0); *bm = CreateDIBSection(*dc, &bi, DIB_RGB_COLORS, &p, 0, 0); *bits = (unsigned*)p;
    if (!*bm) return 0;
    SelectObject(*dc, *bm); SetBkMode(*dc, TRANSPARENT); return 1;
}

void carnet_open(const Carnet* c) {
    MSG msg; int dirty = 1, i, n; WORD was_pad; DWORD last = 0; HWND hwnd = (HWND)c->hwnd;
    if (open_flag || !use_chapter(c)) return;
    memset(&U, 0, sizeof U); U.w = c->w; U.h = c->h; U.top = c->top;
    if (!make_dib(&U.dc, &U.bm, &U.bits, U.w, U.h) || !make_dib(&U.bg, &U.bgbm, &U.bgbits, U.w, U.h)) goto end;
    if (c->grab) c->grab(U.bg);
    GdiFlush();
    n = U.w * U.h;
    U.clean = (unsigned*)malloc((size_t)n * 4); if (U.clean) memcpy(U.clean, U.bgbits, (size_t)n * 4);
    for (i = 0; i < n; i++) { unsigned p = U.bgbits[i]; U.bgbits[i] = ((p >> 1) & 0x7f7f7f) + ((p >> 3) & 0x1f1f1f) - ((p >> 4) & 0x0f0f0f); }      /* darkened */
    evaluate(c);
    U.sel = nopen == 1 ? 0 : -1;
    carnet_report(c);
    open_flag = 1; was_pad = pad_buttons();
    while (!U.closing && (!hwnd || IsWindow(hwnd))) {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            UINT m = msg.message;
            if (m == WM_QUIT) { PostQuitMessage((int)msg.wParam); U.closing = 1; break; }
            if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) {
                int x = (short)LOWORD(msg.lParam), y = (short)HIWORD(msg.lParam);
                if (m == WM_MOUSEWHEEL) continue;
                if (c->map) c->map(&x, &y);
                U.mx = x; U.my = y;
                if (m == WM_MOUSEMOVE) { U.pointer = 1; dirty = 1; if (U.down && zone_at(x, y) != U.press) { U.down = 0; U.fill = 0; } }
                else if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) { U.down = 1; U.press = zone_at(x, y); U.press_at = GetTickCount(); dirty = 1; }
                else if (m == WM_LBUTTONUP && U.down) {      /* an up without a down is the touch that opened us */
                    U.down = 0; U.fill = 0; dirty = 1;
                    if (zone_at(x, y) == U.press && !(U.press == H_MORE && holding_wanted())) act(U.press);
                } else if (m == WM_RBUTTONUP) { act(H_BACK); dirty = 1; }
                continue;
            }
            if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
                if (msg.wParam == 'H' || msg.wParam == VK_ESCAPE) U.closing = 1;
                else if (msg.wParam == VK_SPACE || msg.wParam == VK_RETURN) { if (U.sel < 0 && nopen) U.sel = 0; else act(H_MORE); }
                else if (msg.wParam == VK_BACK) act(H_BACK);
                else if (msg.wParam == VK_UP && U.sel < 0) {}
                else if (msg.wParam >= '1' && msg.wParam <= '4' && U.sel < 0) act(H_ROW + (int)msg.wParam - '1');
                else if (msg.wParam == VK_F4 && m == WM_SYSKEYDOWN) { DispatchMessageA(&msg); U.closing = 1; }
                dirty = 1; continue;
            }
            if (m == WM_KEYUP || m == WM_CHAR) continue;
            DispatchMessageA(&msg);
        }
        { WORD p = pad_buttons(), hit = p & ~was_pad; was_pad = p;
          if (hit & 0x8000) U.closing = 1;                                   /* Y */
          if (hit & 0x1000) { if (U.sel < 0 && nopen) U.sel = 0; else act(H_MORE); dirty = 1; }      /* A */
          if (hit & 0x2000) { act(H_BACK); dirty = 1; } }                    /* B */
        if (U.down && U.press == H_MORE && holding_wanted()) {
            int t = (int)(GetTickCount() - U.press_at);
            U.fill = t / 10; dirty = 1;
            if (t >= 1000) { U.down = 0; U.fill = 0; act(H_MORE); }
        }
        if (U.closing) break;
        if (dirty || GetTickCount() - last > 250) { render(c); c->show(U.dc); shot(); dirty = 0; last = GetTickCount(); }
        Sleep(15);
    }
    open_flag = 0;
    if (U.clean && (!hwnd || IsWindow(hwnd))) { GdiFlush(); memcpy(U.bits, U.clean, (size_t)U.w * U.h * 4); c->show(U.dc); }      /* a still scene is not redrawn by the game */
    printf("carnet: closed\n"); fflush(stdout);
end:
    if (U.dc) DeleteDC(U.dc); if (U.bm) DeleteObject(U.bm); if (U.bg) DeleteDC(U.bg); if (U.bgbm) DeleteObject(U.bgbm);
    free(U.clean); U.clean = 0; U.dc = U.bg = 0; U.bm = U.bgbm = 0;
}
