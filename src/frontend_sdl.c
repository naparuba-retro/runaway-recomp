#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "frontend.h"
#include "gamethread.h"
#include "font_data.h"
#include "sprites.h"
#include "hero.h"
#include <math.h>
static int fastmode; static Uint32 vclock;      /* --fast: a virtual clock, 10 ms per loop pass */
static Uint32 tick_off;      /* after a --ffwd the real clock continues from the virtual one */
static Uint32 gtick(void) { return fastmode ? vclock : (SDL_GetTicks)() + tick_off; }
unsigned fe_now_ms(void) { return (unsigned)gtick(); }
#define SDL_GetTicks() gtick()
#ifdef _WIN32
#define STRDUP _strdup
#define STRTOK strtok_s
#else
#define STRDUP strdup
#define STRTOK strtok_r
#endif

#define BTN_W 64
#define BTN_M 16
#define VIEW_W 1024
#define VIEW_H 600
#define WIN_H 768            /* the original window: 1024x768, the 1024x600 picture sits 84 rows down between a top bar and a bottom bar */
#define BAR 84
#define PAN_THRESHOLD 10

static fe_scene S;
static const fe_options *O;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex_frame, *tex_ovl, *tex_font;
static unsigned int *ovl_px;
static int tex_w, tex_h;
static SDL_AudioDeviceID sdev; static SDL_AudioDeviceID mdev; static FILE *mfile; static char mpath[400]; static long moff, mlen, mpos; static int mute;
static SDL_AudioDeviceID adev; static char subtitle[400]; static Uint32 sub_until, down_ms; static int longfired;
static int opt_state[16] = { 0, 0, 0, 0, 0, 75, 51, -1, 0, 0, -1, 0, 0, 0, 0, 0 };      /* radios 0-4, volume, brightness, hover id, list mode, scroll row, hovered list index, confirm hover, target slot */
char g_save_desc[128];
/* ---- the comparison run (--timeline): recorded mouse replayed in real time, a state log in the recording's own format, the screen recorded to a video ---- */
static int iso_mode, iso_verb_code = -1, iso_verb, inv_verb_item, inv_iso_verb = 2;
static struct { unsigned ms; short x, y; unsigned char l, r; } *tl; static int tl_n, tl_i, tl_l, tl_r, tl_x = -1, tl_y = -1; static Uint32 tl_t0; static unsigned tl_until;
static FILE *slog, *capp, *flog; static unsigned slog_next, cap_next; static unsigned char *capbuf;
static void alog(const char *kind, long a, const char *s) { if (slog) { char q[200]; int n = 0; while (s && *s && n < 190) { unsigned char ch = (unsigned char)*s++; if (ch == '"' || ch == 92 || ch < 32 || ch > 126) ch = '_'; q[n++] = (char)ch; } q[n] = 0; fprintf(slog, "{\"ev\":\"%s\",\"t\":%u,\"a\":%ld,\"s\":\"%s\"}\n", kind, (unsigned)(SDL_GetTicks() - tl_t0), a, q); } }      /* options: five radio rows, volume 0..100, brightness 0..100 */
static void pcm_gain(Uint8 *b, int len, int bits, int is_signed, int music) {      /* the volume knob: scale 8- or 16-bit samples in place. The game sets DirectSound volumes of 40 hundredths of a dB per step (FUN_00429c20): voices and effects are at 0 dB from step 53 up, the music follows the knob over its whole range */
    double db = music ? 0.4 * (opt_state[5] - 75) : 0.4 * (opt_state[5] < 53 ? opt_state[5] - 53 : 0); int g, i; if (db > 0) db = 0;
    g = (int)(256.0 * pow(10.0, db / 20.0)); if (g >= 256) return;
    if (bits == 8) for (i = 0; i < len; i++) { int v = ((int)b[i] - (is_signed ? 0 : 128)) * g / 256; if (v > 127) v = 127; if (v < -128) v = -128; b[i] = (Uint8)(v + (is_signed ? 0 : 128)); }
    else for (i = 0; i + 1 < len; i += 2) { int v = (short)(b[i] | (b[i + 1] << 8)) * g / 256; if (v > 32767) v = 32767; if (v < -32768) v = -32768; b[i] = (Uint8)(v & 255); b[i + 1] = (Uint8)((v >> 8) & 255); }
}
static char invn[24][48]; static int ninv, inv_open, inv_sel;
static int busy; static Uint32 last_step; static char busy_label[220];
static fe_state ST[24]; static int nst, st_open;
static sp_list SP; static SDL_Texture **sp_tex; static int sp_sel;   /* 0 off, 1..n one frame, n+1 first frame of every bank */
static int dbg;                         /* debug UI (buttons, scene name, toasts): RUNAWAY_DEBUG=1 or F1 */
#define START_DELAY_MS 490
#define TICK_MS 10      /* the game's own timer (timeSetEvent(10) -> FUN_0040ca90): every flag the game waits on is a divider of this tick; the game runs one pump per tick */
#define FRAME_MS_OLD 55      /* the game's logic runs at the 18.2 Hz timer tick: measured on the recording (walking speed 0.72 of a 25 fps model, entry cutscene 192 s for 3660 frames) */
static char bar_msg[100]; static Uint32 bar_msg_until;
static char bar_text[200];              /* verb text shown in the bottom bar */
static int sub_in_bar;
static int vw = VIEW_W, vh = VIEW_H;          /* viewport (logical screen) size */
static int camx, camy;                         /* scene coordinates of the viewport's top-left */
static int hl, hover_mode, pressed, panning, down_sx, down_sy, last_sx, last_sy, cx = -1, cy = -1, armed;
static char names[256][5][82];
static char toast[160]; static Uint32 toast_until;
static const int verb_order[5] = {1, 2, 3, 4, 0};

static void load_names(const char *path) {
    FILE *f; char line[1024];
    memset(names, 0, sizeof names);
    f = path ? fopen(path, "rb") : NULL;
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        int code = atoi(line), s = 0; char *p = strchr(line, '\t');
        if (code < 0 || code > 255 || !p) continue;
        while (p && s < 5) {
            char *e = strchr(p + 1, '\t'); size_t n;
            if (!e) e = strchr(p + 1, '\n');
            n = e ? (size_t)(e - p - 1) : strlen(p + 1);
            if (n > 80) n = 80;
            memcpy(names[code][s], p + 1, n); names[code][s][n] = 0; s++;
            p = (e && *e == '\t') ? e : NULL;
        }
    }
    fclose(f);
}

static void clamp_cam(void) {
    int lo = S.cam_min_x ? *S.cam_min_x : 0, hi = S.w - vw;
    if (S.cam_max_x && *S.cam_max_x > 0 && *S.cam_max_x < hi) hi = *S.cam_max_x;
    if (camx > hi) camx = hi;
    if (camy > S.h - vh) camy = S.h - vh;
    if (camx < lo) camx = lo;
    if (camx < 0) camx = 0;
    if (camy < 0) camy = 0;
}
/* scene coordinates -> hotspot code */
static int code_at(int x, int y) {
    if (x < 0 || y < 0 || x >= S.w || y >= S.h) return 0;
    return S.codetbl[S.map[y * S.w + x]];
}
static const char *verb_text(int code) {
    int k;
    for (k = 0; k < 5; k++) if (names[code][verb_order[k]][0]) return names[code][verb_order[k]];
    return "";
}
static SDL_Rect btn_rect(int i) { SDL_Rect r; r.w = BTN_W; r.h = BTN_W; r.y = vh - BTN_W - BTN_M;
    r.x = (i == 0) ? vw - BTN_W - BTN_M : (i == 3) ? vw - 2 * BTN_W - BTN_M - 8 : (i == 4) ? vw - 3 * BTN_W - BTN_M - 16 : (i == 5) ? vw - 4 * BTN_W - BTN_M - 24 : (i == 1) ? BTN_M : (i == 6) ? BTN_M + 2 * (BTN_W + 8) : (i == 7) ? BTN_M + 3 * (BTN_W + 8) : BTN_M + BTN_W + 8; return r; }
static int in_btn(int i, int sx, int sy) { SDL_Rect r; if (!dbg) return 0; r = btn_rect(i); return sx >= r.x && sx < r.x + r.w && sy >= r.y && sy < r.y + r.h; }

static void rebuild_overlay(void) {
    int i, n = S.w * S.h;
    for (i = 0; i < n; i++) {
        unsigned code = S.codetbl[S.map[i]]; unsigned px = 0;
        if (code && armed && (int)code == armed) px = 0xB0FFE040u;
        else if (code && hl) px = 0x90000000u | ((60 + (code * 53) % 196) << 16) | ((60 + (code * 97) % 196) << 8) | (60 + (code * 131) % 196);
        ovl_px[i] = px;
    }
    SDL_UpdateTexture(tex_ovl, NULL, ovl_px, S.w * 4);
}

static void set_toast(const char *s) { snprintf(toast, sizeof toast, "%s", s); toast_until = SDL_GetTicks() + 2200; }

static void text(int x, int y, const char *s, int scale, Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetTextureColorMod(tex_font, r, g, b);
    for (; *s; s++, x += FONT_CW * scale) {
        int c = (unsigned char)*s; SDL_Rect src, dst;
        if (c < 32 || (c > 126 && c < 160)) c = '?';
        src.x = (c - 32) * FONT_CW; src.y = 0; src.w = FONT_CW; src.h = FONT_CH;
        dst.x = x; dst.y = y; dst.w = FONT_CW * scale; dst.h = FONT_CH * scale;
        SDL_RenderCopy(ren, tex_font, &src, &dst);
    }
}
static void text_shadow(int x, int y, const char *s, int scale) { text(x + 2, y + 2, s, scale, 0, 0, 0); text(x, y, s, scale, 255, 255, 255); }

static void button(int i, const char *label, int on) {
    SDL_Rect r = btn_rect(i);
    SDL_SetRenderDrawColor(ren, on ? 255 : 40, on ? 200 : 40, on ? 0 : 40, 255); SDL_RenderFillRect(ren, &r);
    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255); SDL_RenderDrawRect(ren, &r);
    text(r.x + (BTN_W - FONT_CW * 3) / 2, r.y + (BTN_W - FONT_CH * 3) / 2, label, 3, on ? 0 : 255, on ? 0 : 255, on ? 0 : 255);
}

static SDL_Texture *sprite_tex(int i) {
    if (!sp_tex) return NULL;
    if (!sp_tex[i]) {
        sp_frame *f = &SP.f[i];
        sp_tex[i] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, f->w, f->h);
        SDL_UpdateTexture(sp_tex[i], NULL, f->argb, f->w * 4); SDL_SetTextureBlendMode(sp_tex[i], SDL_BLENDMODE_BLEND);
    }
    return sp_tex[i];
}
static void draw_sprite(int i) {
    SDL_Rect d; SDL_Texture *t = sprite_tex(i);
    if (!t) return;
    d.x = SP.f[i].x - camx; d.y = SP.f[i].y - camy; d.w = SP.f[i].w; d.h = SP.f[i].h;
    SDL_RenderCopy(ren, t, NULL, &d);
}
static void sprites_free(void) {
    int i;
    if (sp_tex) { for (i = 0; i < SP.n; i++) if (sp_tex[i]) SDL_DestroyTexture(sp_tex[i]); free(sp_tex); sp_tex = NULL; }
    sp_free(&SP); sp_sel = 0;
}
static void sprites_load(void) {
    sprites_free();
    if (S.archive && sp_load(S.archive, &SP) > 0) sp_tex = (SDL_Texture **)calloc((size_t)SP.n, sizeof(SDL_Texture *));
}
static void sprite_select(int sel) {
    int m = SP.n + 2;
    if (SP.n == 0) { sp_sel = 0; return; }
    sp_sel = ((sel % m) + m) % m;
    if (sp_sel >= 1 && sp_sel <= SP.n) {            /* bring the frame into view */
        sp_frame *f = &SP.f[sp_sel - 1];
        camx = f->x + f->w / 2 - vw / 2; camy = f->y + f->h / 2 - vh / 2; clamp_cam();
    }
}

static int play_clip(int id) {       /* returns the clip length in ms (0: nothing played) */
    alog("voice", id, "");
    int k; char path[600]; SDL_AudioSpec spec; Uint8 *buf; Uint32 len;
    if (!adev || id < 0 || !O->audio_dir) return 0;
    for (k = 0; k < 7; k++) {
        snprintf(path, sizeof path, "%s/ACA%d/%04d.wav", O->audio_dir, k, id);
        if (SDL_LoadWAV(path, &spec, &buf, &len)) {
            pcm_gain(buf, (int)len, SDL_AUDIO_BITSIZE(spec.format), SDL_AUDIO_ISSIGNED(spec.format), 0); SDL_ClearQueuedAudio(adev); SDL_QueueAudio(adev, buf, len); SDL_FreeWAV(buf);
            return (int)((double)len * 1000.0 / ((double)spec.freq * spec.channels * (SDL_AUDIO_BITSIZE(spec.format) / 8)));
        }
    }
    return 0;
}
/* spoken lines play one after the other: the subtitle stays while the clip runs, and the game's speech wait (fe_speech_busy) follows */
extern int g_say_color, g_say_hero, g_hero_talking, g_hero_mouth;
static int sub_color;
static struct { char t[400]; int clip, col; } sq[16]; static int sq_n, sq_left;
static int sq_tail(void) { static int v = -1; if (v < 0) { const char *e = getenv("SQ_TAIL"); v = e ? atoi(e) : 15; } return v; }      /* the script stops waiting 15 ticks (0xf, DAT_005c32d1/d2 after a line) before the line's tail is over: fitted on the subtitle onsets, offset 0.00 s, mean error 0.05 s */
int fe_speech_busy(void) { return sq_n > 0 || sq_left > sq_tail(); }
int fe_speech_pending(void) { return sq_n; }      /* lines queued behind the one being spoken */
static void set_subtitle_for(const char *s, int ms);
static void sq_push(const char *t, int clip, int col) { if (getenv("TRACE_SQ")) printf("queued (%d waiting, left %d): %.40s%c", sq_n, sq_left, t, 10); if (sq_n < 16) { snprintf(sq[sq_n].t, sizeof sq[sq_n].t, "%s", t); sq[sq_n].clip = clip; sq[sq_n].col = col; sq_n++; } }
static void sq_frame(void) {                 /* once per game frame (40 ms) */
    if (sq_left > 0) sq_left--;
    if (sq_left == 0 && sq_n > 0) {
        int ms = play_clip(sq[0].clip), tx = 1500 + (int)strlen(sq[0].t) * 55;
        if (ms <= 0) ms = tx; else if (ms < 800) ms = 800;
        if (O->lips_cb) O->lips_cb(sq[0].t, sq[0].clip | ((sq[0].col >> 8) << 16)); sub_color = sq[0].col & 0xff; set_subtitle_for(sq[0].t, ms - 80); printf("say: %s (clip %d, %d ms)\n", sq[0].t, sq[0].clip, ms);
        sq_left = (ms + TICK_MS - 1) / TICK_MS + 28;      /* a line stays on screen 0.12 s longer than its voice, then 0.16 s pass before the next one starts (measured on the recording) */ memmove(&sq[0], &sq[1], sizeof sq[0] * (size_t)(sq_n - 1)); sq_n--;
    }
}
/* a click or key while a line is spoken ends that line only (FUN_004397b0 / FUN_00412000): the voice stops, the text goes, the next call of the script goes on */
static void speech_skip(void) { if (adev) SDL_ClearQueuedAudio(adev); subtitle[0] = 0; sub_until = 0; sq_left = 0; }
static void set_subtitle(const char *s) {
    snprintf(subtitle, sizeof subtitle, "%s", s);
    sub_until = SDL_GetTicks() + 2500 + (Uint32)strlen(s) * 55;
}
static void set_subtitle_for(const char *s, int ms) { snprintf(subtitle, sizeof subtitle, "%s", s); sub_until = SDL_GetTicks() + (Uint32)ms + 200; }
/* text in the bottom bar with the game's own font when available; returns 0 when it is not */
static int g_bar_x0, g_bar_x1;      /* horizontal extent of the last bar text drawn (for the OUI / NON words) */
static int bar_game_text(const char *s, int col) {
    static SDL_Texture *tt; static char last[400]; static int lines, lastcol = -1; static unsigned *buf;
    SDL_Rect src, dst;
    if (!O->text_cb || !s[0]) return 0;
    if (!buf) buf = (unsigned *)malloc(1024 * 90 * 4);
    if (strcmp(last, s) || col != lastcol) { lastcol = col; lines = O->text_cb(s, col, buf); if (getenv("TRACE_FONT")) { int k, nz = 0; for (k = 0; k < 1024 * 90; k++) if (buf[k]) nz++; printf("font: %d lines, %d pixels for [%s]\n", lines, nz, s); } snprintf(last, sizeof last, "%s", s); if (!tt) { tt = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 1024, 90); SDL_SetTextureBlendMode(tt, SDL_BLENDMODE_BLEND); } SDL_UpdateTexture(tt, NULL, buf, 1024 * 4); }
    { int x, y, x0 = 1024, x1 = 0; for (y = 0; y < 30 && lines > 0; y++) for (x = 0; x < 1024; x++) if (buf[y * 1024 + x] >> 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; } if (x1 > x0) { g_bar_x0 = x0; g_bar_x1 = x1; } }
    if (lines <= 0) return 0;
    src.x = 0; src.y = 0; src.w = 1024; src.h = 30 * lines; dst.x = 0; dst.y = VIEW_H + BAR + (BAR - 30 * lines) / 2; dst.w = 1024; dst.h = 30 * lines;
    SDL_RenderCopy(ren, tt, &src, &dst); return 1;
}
static void draw_subtitle(void) {        /* in the bottom bar, centred (the original puts the spoken text under the picture) */
    char line[80]; const char *p = subtitle; int n = 0, nl = 0, y;
    if (!sub_in_bar) return;
    if (SDL_GetTicks() >= sub_until || !subtitle[0]) return;
    if (bar_game_text(subtitle, sub_color)) return;
    { const char *q = p; while (*q && nl < 3) { int len = 0, last = -1; while (q[len] && len < 62) { if (q[len] == ' ') last = len; len++; } if (q[len] && last > 0) len = last; q += len; while (*q == ' ') q++; nl++; } }
    y = VIEW_H + BAR + (BAR - nl * 22) / 2;
    while (*p && n < 3) {
        int len = 0, last = -1;
        while (p[len] && len < 62) { if (p[len] == ' ') last = len; len++; }
        if (p[len] && last > 0) len = last;
        memcpy(line, p, (size_t)len); line[len] = 0;
        text_shadow((VIEW_W - (int)strlen(line) * FONT_CW) / 2, y + n * 22, line, 1); n++;
        p += len; while (*p == ' ') p++;
    }
}

static void inv_refresh(void) { ninv = O->inv_cb ? O->inv_cb(invn, 24) : 0; }
static void draw_inventory(void) {
    int k; SDL_Rect r;
    r.x = vw - 400; r.y = 44; r.w = 388; r.h = 28 + (ninv ? ninv : 1) * 26;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, 175); SDL_RenderFillRect(ren, &r);
    SDL_SetRenderDrawColor(ren, 120, 200, 255, 255); SDL_RenderDrawRect(ren, &r);
    text_shadow(r.x + 8, r.y + 6, "INVENTORY", 1);
    for (k = 0; k < ninv; k++) {
        if (inv_sel == k + 1) { SDL_Rect h; h.x = r.x + 4; h.y = r.y + 28 + k * 26; h.w = r.w - 8; h.h = 24; SDL_SetRenderDrawColor(ren, 255, 200, 0, 160); SDL_RenderFillRect(ren, &h); }
        text_shadow(r.x + 8, r.y + 30 + k * 26, invn[k], 1);
        if (inv_sel == k + 1) { SDL_Rect b; b.y = r.y + 28 + k * 26; b.h = 24; b.x = r.x + r.w - 128; b.w = 60; SDL_SetRenderDrawColor(ren, 40, 90, 160, 220); SDL_RenderFillRect(ren, &b); text_shadow(b.x + 6, b.y + 6, "LOOK", 1); b.x = r.x + r.w - 62; b.w = 58; SDL_RenderFillRect(ren, &b); text_shadow(b.x + 6, b.y + 6, "OPEN", 1); }
    }
    if (!ninv) text_shadow(r.x + 8, r.y + 30, "(empty)", 1);
}
/* Music: stream the track from the original archive in small chunks, looping at the end. */
static void music_set(const char *path, long off, long len) {
    alog("music", off, path ? path : "");
    if (!mdev || !path || len <= 0) return;
    if (mfile && !strcmp(mpath, path) && moff == off) return;       /* same track keeps playing across scenes */
    if (mfile) fclose(mfile);
    mfile = fopen(path, "rb"); snprintf(mpath, sizeof mpath, "%s", path); moff = off; mlen = len; mpos = 0;
    SDL_ClearQueuedAudio(mdev);
    printf("music: %s track at %ld (%.0f s)\n", path, off, (double)len / 64000.0);
}
static void music_pump(void) {
    Uint8 buf[16000]; long n, want;
    if (!mdev || !mfile || mute) return;
    while (SDL_GetQueuedAudioSize(mdev) < 64000) {
        want = mlen - mpos; if (want > (long)sizeof buf) want = (long)sizeof buf;
        if (want <= 0) { mpos = 0; continue; }
        fseek(mfile, moff + mpos, SEEK_SET); n = (long)fread(buf, 1, (size_t)want, mfile);
        if (n <= 0) { mpos = 0; break; }
        pcm_gain(buf, (int)n, 16, 1, 1); SDL_QueueAudio(mdev, buf, (Uint32)n); mpos += n;
    }
}
/* Sound effects: raw 16-bit mono 16 kHz PCM read from the effect archive and queued. */
static void sfx_play(const char *path, long off, long len) {
    alog("sfx", off, "");
    FILE *f; Uint8 *buf;
    if (!sdev || len <= 0 || len > 4000000) return;
    f = fopen(path, "rb"); if (!f) return;
    buf = (Uint8 *)malloc((size_t)len); fseek(f, off, SEEK_SET);
    if (fread(buf, 1, (size_t)len, f) == (size_t)len) { pcm_gain(buf, (int)len, 16, 1, 0); SDL_QueueAudio(sdev, buf, (Uint32)len); }
    free(buf); fclose(f);
}
static void music_set(const char *path, long off, long len);
static void sounds_poll(void) {
    fe_sound snd[8]; int n, i;
    if (!O->sound_cb) return;
    n = O->sound_cb(snd, 8);
    for (i = 0; i < n; i++) {
        if (snd[i].kind == 3) { sfx_play(snd[i].path, snd[i].off, snd[i].len); printf("sfx %ld bytes\n", snd[i].len); }
        else if (snd[i].kind == 0) music_set(snd[i].path, snd[i].off, snd[i].len);
    }
}
static void states_refresh(void) { nst = O->states_cb ? O->states_cb(ST, 24) : 0; }
static SDL_Rect st_row(int k) { SDL_Rect r; r.x = 12; r.y = 44 + k * 40; r.w = 360; r.h = 36; return r; }
static void draw_states(void) {
    int k; SDL_Rect r;
    for (k = 0; k < nst; k++) {
        char t[96]; r = st_row(k);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, 170); SDL_RenderFillRect(ren, &r);
        SDL_SetRenderDrawColor(ren, 255, 200, 0, 255); SDL_RenderDrawRect(ren, &r);
        snprintf(t, sizeof t, "%s : %d / %d  (tap)", ST[k].label, ST[k].value, ST[k].nvals - 1);
        text_shadow(r.x + 8, r.y + 7, t, 1);
    }
    if (!nst) text_shadow(12, 44, "no story state in this scene", 1);
}

static void activate(int code, int verb);
extern int g_vid_inset[5], g_vid_crop, g_hero_place[9], g_cutscene, g_hero_walking, g_anim_room, g_acq_on; void fe_armed(int v);
extern unsigned short g_disp[]; extern int g_disp_on;      /* what the game draws straight onto the display surface (1024x768, game area from row 84), colour key 0xF81F = untouched */      /* on, x, y, w, h: a video drawn inside a window of the game screen (set by the game's own intro code) */

/* ---------------------------------------------------------------- cutscene videos: ffmpeg decodes the rebuilt Bink files to raw RGB565 */
#ifdef _WIN32
#define POPEN _popen
#define PCLOSE _pclose
#else
#define POPEN popen
#define PCLOSE pclose
#endif
static struct { FILE *p; char name[64]; int w, h, idx; unsigned char *buf; SDL_Texture *tex; int ok; } V;
static void video_close(void) { if (V.p) { PCLOSE(V.p); V.p = NULL; } }
static int video_open(const char *name) {
    char path[600], cmd[900]; FILE *f; unsigned char hd[40];
    video_close(); V.idx = -1; V.ok = 0; snprintf(V.name, sizeof V.name, "%s", name);
    snprintf(path, sizeof path, "%s/%s.bik", O->video_dir ? O->video_dir : ".", name);
    f = fopen(path, "rb"); if (!f) return 0;
    if (fread(hd, 1, 40, f) != 40) { fclose(f); return 0; }
    fclose(f);
    V.w = hd[20] | (hd[21] << 8); V.h = hd[24] | (hd[25] << 8);
    if (V.w <= 0 || V.h <= 0 || V.w > 2048 || V.h > 2048) return 0;
    snprintf(cmd, sizeof cmd, "ffmpeg -v quiet -i \"%s\" -f rawvideo -pix_fmt rgb565le -", path);
    V.p = POPEN(cmd, "rb"); if (!V.p) return 0;
    free(V.buf); V.buf = (unsigned char *)malloc((size_t)V.w * V.h * 2);
    if (V.tex) SDL_DestroyTexture(V.tex);
    V.tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, V.w, V.h);
    V.ok = V.buf && V.tex;
    return V.ok;
}
/* make frame n the current one (decoding forward; restarting the decoder to go backwards) */
static int video_frame(const char *name, int n) {
    if (strcmp(name, V.name) || !V.p) { if (!video_open(name)) return 0; }
    if (n < V.idx) { if (!video_open(name)) return 0; }
    while (V.idx < n) {
        if (!V.p || fread(V.buf, 1, (size_t)V.w * V.h * 2, V.p) != (size_t)V.w * V.h * 2) { if (V.idx < 0) return 0; break; }   /* past the end: keep the last frame */
        V.idx++;
    }
    SDL_UpdateTexture(V.tex, NULL, V.buf, V.w * 2);
    return 1;
}
static int busy_dummy;
/* ---------------------------------------------------------------- the hero: click-to-walk on the walkable zones */
static unsigned short *hbuf; static size_t hbuf_n; static int hero_grp = -1, hero_on;
static float hx, hy; static int hdir = 4, hfr, hwalk, hstep;
static short hpath[1500][2]; static int npath, pidx;
static int pend_code, pend_verb;

static int walk_ok(int x, int y) { return S.walk && x >= 0 && y >= 0 && x < S.w && y < S.h && S.walk[S.map[y * S.w + x]] != 0; }
static int hero_scale_at(int x, int y) {
    int s = O->scale_cb ? O->scale_cb(x, y) : 0;     /* the game's own per-scene scale function */
    if (s <= 0) s = S.sc_v[0] ? S.sc_v[0] : 230;
    return s < 12 ? 12 : (s > 455 ? 455 : s);
}
/* light zone under the hero: the nearest zone-bearing pixel below, then above (like the game's own search) */
static int zone_at(int x, int y) {
    int yy;
    if (!S.zone || x < 0 || x >= S.w) return 0;
    for (yy = y < 0 ? 0 : y; yy < S.h; yy++) if (S.zone[S.map[yy * S.w + x]]) return S.zone[S.map[yy * S.w + x]];
    for (yy = y < S.h ? y : S.h - 1; yy >= 0; yy--) if (S.zone[S.map[yy * S.w + x]]) return S.zone[S.map[yy * S.w + x]];
    return 0;
}
static int los(int x0, int y0, int x1, int y1) {
    int n = (abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0)) / 3 + 1, i;
    for (i = 0; i <= n; i++) if (!walk_ok(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n)) return 0;
    return 1;
}
static int nearest_walkable(int x, int y, int *ox, int *oy) {
    int r, a, b;
    if (walk_ok(x, y)) { *ox = x; *oy = y; return 1; }
    for (r = 3; r < 600; r += 3)
        for (a = -r; a <= r; a += 3) for (b = -r; b <= r; b += 3) {
            if (abs(a) != r && abs(b) != r) continue;
            if (walk_ok(x + a, y + b)) { *ox = x + a; *oy = y + b; return 1; }
        }
    return 0;
}
/* plan a path from the hero to (tx,ty): straight line when clear, else breadth-first search over an 8 px grid, then shortcut it */
/* The original's route (FUN_004505f0): the picture's walk map gives a zone id at the start and at the target; the zone route table
   lists the zones to cross, and for every crossing the doorway point is chosen among the candidates of that zone pair: the nearest to
   where the hero is (FUN_00432510), or, for the last crossing, the one minimising the distance to both the hero and the target
   (FUN_00432670). Every leg is a straight line. */
static int zone_of(int x, int y) {
    int id; if (!S.walk || !S.map || x < 0 || y < 0 || x >= S.w || y >= S.h) return 0;
    id = S.map[y * S.w + x]; return S.walk[id];
}
static int plan_walk_zone(int tx, int ty) {
    int zs = zone_of((int)hx, (int)hy), zt = zone_of(tx, ty), k, hop, px = (int)hx, py = (int)hy, cur;
    if (!S.zroute || !S.portals || zs <= 0 || zt <= 0 || zs > 20 || zt > 20) return 0;
    npath = 0; pidx = 0;
    if (zs != zt) {
        cur = zs;
        for (hop = 0; hop < 19; hop++) {
            int next = S.zroute[(zs * 21 + zt) * 19 + hop], best = -1, bestd = 0x7fffffff, last = next == zt;
            if (next <= 0 || next > 20) return 0;
            for (k = 0; k < 20; k++) {
                const unsigned short *pt = S.portals + ((cur * 21 + next) * 20 + k) * 2; int ux, uy, d;
                if (pt[0] == 0xffff) break;
                ux = pt[0]; uy = pt[1];
                d = (px - ux) * (px - ux) + (py - uy) * (py - uy); if (last) d += (tx - ux) * (tx - ux) + (ty - uy) * (ty - uy);
                if (d < bestd) { bestd = d; best = k; }
            }
            if (best < 0) return 0;
            { const unsigned short *pt = S.portals + ((cur * 21 + next) * 20 + best) * 2; px = pt[0]; py = pt[1]; }
            hpath[npath][0] = (short)px; hpath[npath][1] = (short)py; npath++;
            cur = next; if (last) break;
        }
        if (cur != zt) return 0;
    }
    hpath[npath][0] = (short)tx; hpath[npath][1] = (short)ty; npath++;
    return 1;
}
static int plan_walk(int tx, int ty) {
    enum { G = 8 };
    int cw = (S.w + G - 1) / G, ch = (S.h + G - 1) / G, n = cw * ch, sx, sy, gx, gy, head = 0, tail = 0, i, found = 0, cur;
    int *prev, *q; int cells[1500], nc = 0, px, py;
    if (!nearest_walkable(tx, ty, &tx, &ty)) return 0;
    if (plan_walk_zone(tx, ty)) return 1;
    npath = 0; pidx = 0;
    if (los((int)hx, (int)hy, tx, ty)) { hpath[0][0] = (short)tx; hpath[0][1] = (short)ty; npath = 1; return 1; }
    prev = (int *)malloc((size_t)n * sizeof(int)); q = (int *)malloc((size_t)n * sizeof(int));
    if (!prev || !q) { free(prev); free(q); return 0; }
    for (i = 0; i < n; i++) prev[i] = -2;
    sx = (int)hx / G; sy = (int)hy / G; gx = tx / G; gy = ty / G;
    if (sx >= cw) sx = cw - 1; if (sy >= ch) sy = ch - 1;
    prev[sy * cw + sx] = -1; q[tail++] = sy * cw + sx;
    while (head < tail && !found) {
        int c = q[head++], cx0 = c % cw, cy0 = c / cw, d;
        for (d = 0; d < 8; d++) {
            static const int dx8[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy8[8] = {0, 0, 1, -1, 1, -1, 1, -1};
            int nx = cx0 + dx8[d], ny = cy0 + dy8[d], k;
            if (nx < 0 || ny < 0 || nx >= cw || ny >= ch) continue;
            k = ny * cw + nx;
            if (prev[k] != -2 || !walk_ok(nx * G + G / 2, ny * G + G / 2)) continue;
            prev[k] = c; q[tail++] = k;
            if (nx == gx && ny == gy) { found = 1; break; }
        }
    }
    if (!found) { free(prev); free(q); hpath[0][0] = (short)tx; hpath[0][1] = (short)ty; npath = 1; return 1; }   /* no route: walk straight anyway */
    for (cur = gy * cw + gx; cur >= 0 && nc < 1500; cur = prev[cur]) cells[nc++] = cur;
    free(prev); free(q);
    /* cells[] runs goal -> start: reverse into waypoints, skipping those a straight line can bypass */
    px = (int)hx; py = (int)hy;
    for (i = nc - 2; i >= 0; ) {
        int j = i, k;
        for (k = i; k >= 0; k--) { int wx = cells[k] % cw * G + G / 2, wy = cells[k] / cw * G + G / 2; if (los(px, py, wx, wy)) { j = k; break; } }
        px = cells[j] % cw * G + G / 2; py = cells[j] / cw * G + G / 2;
        if (npath < 1499) { hpath[npath][0] = (short)px; hpath[npath][1] = (short)py; npath++; }
        i = j - 1;
    }
    hpath[npath][0] = (short)tx; hpath[npath][1] = (short)ty; npath++;
    return 1;
}
static void hero_reset(void) {
    int c, ok = 0, x = S.w / 2, y = S.h - 60;
    hwalk = 0; hfr = 0; hdir = 4; pend_code = 0; npath = 0;
    if (S.stand) for (c = 1; c < 100 && !ok; c++) if ((S.stand[c * 2] || S.stand[c * 2 + 1]) && walk_ok(S.stand[c * 2], S.stand[c * 2 + 1])) { x = S.stand[c * 2]; y = S.stand[c * 2 + 1]; ok = 1; }
    if (S.entry_code && S.stand && walk_ok(S.stand[S.entry_code * 2], S.stand[S.entry_code * 2 + 1])) { x = S.stand[S.entry_code * 2]; y = S.stand[S.entry_code * 2 + 1]; ok = 1; }
    if (!ok) { int ox, oy; if (nearest_walkable(x, y, &ox, &oy)) { x = ox; y = oy; } }
    hx = (float)x; hy = (float)y;
    camx = x - vw / 2; camy = y - vh / 2; clamp_cam();
    if (S.gesture_path) { static int gopen; if (!gopen) { hero_gesture_open(S.gesture_path); gopen = 1; } }
    if (S.hero_path && S.hero_group != hero_grp) { hero_on = hero_load(S.hero_path, S.hero_group) == 0; hero_grp = S.hero_group; }
    if (hero_on) { size_t need = (size_t)S.w * S.h * 2; if (need > hbuf_n) { free(hbuf); hbuf = (unsigned short *)malloc(need); hbuf_n = hbuf ? need : 0; } if (!hbuf) hero_on = 0; }
}
int fe_cam_lo(void), fe_cam_hi(void); void fe_set_cam(int x, int y);
static void hero_follow(void) {      /* keep the hero inside the viewport, scrolling like the original does near the edges */
    if (getenv("HERO_TRACE")) printf("hs %d %d %d %d%c", hdir, hfr, (int)hx, (int)hy, 10);
    int mx = vw / 4, my = vh / 4, lo = fe_cam_lo(), hi = fe_cam_hi();
    if (hi > 0) { int c = (int)hx - 504; if (c < lo) c = lo; if (c > hi) c = hi; camx = c; }      /* the game's camera: it keeps the hero about 504 px from the left edge, between the scene's limits (measured on the recording: 503..504) */
    else if (hx - camx < mx) camx = (int)hx - mx; else if (hx - camx > vw - mx) camx = (int)hx - (vw - mx);
    if (hy - camy < my) camy = (int)hy - my; else if (hy - camy > vh - my) camy = (int)hy - (vh - my);
    clamp_cam();
}
/* Walking like the original: one animation frame per game frame; a segment is cut into n steps where n = measure / (mean scale *
   stepLen[heading] / 455), the measure being |dy| for north/south, |dx| for east/west and the length for the diagonals. */
static const int step_len[8] = {8, 11, 19, 11, 8, 11, 19, 11};
static int heading_of(float dx, float dy) {      /* thresholds tan 10 and tan 50 degrees, like FUN_0042e860 */
    float ax_ = fabsf(dx), ay_ = fabsf(dy); double sl;
    if (ax_ < 0.5f) return dy <= 0 ? 0 : 4;
    sl = ay_ / ax_;
    if (dx > 0) { if (dy < 0) return sl <= 1.191754 ? (sl >= 0.176327 ? 1 : 2) : 0; return sl <= 1.191754 ? (sl >= 0.176327 ? 3 : 2) : 4; }
    if (dy < 0) return sl <= 1.191754 ? (sl >= 0.176327 ? 7 : 6) : 0;
    return sl <= 1.191754 ? (sl >= 0.176327 ? 5 : 6) : 4;
}
/* The way the original turns and starts/stops (FUN_0042e860 and its table at 0x5a6418, read from the executable):
   - leaving the standing pose: two start frames (13, 14) at the old heading, then frame 11 while turning;
   - a change of heading goes through the intermediate headings, one game tick each (table row = to + from * 8);
   - the last segment is lengthened or shortened so that the walk ends on frame 3 or 9 (feet together);
   - arriving: frames 15, 16 when the walk ends on frame 3, else 17, 18; then the standing frame 0; the pure side headings stand as the diagonal ones. */
static const unsigned char turn_tbl[64][4] = {
    {0,0,0,0},{1,0,0,0},{1,2,0,0},{1,2,3,0},{1,2,3,4},{7,6,5,0},{7,6,0,0},{7,0,0,0},{0,0,0,0},{1,1,1,1},{2,0,0,0},{2,3,0,0},{2,3,4,0},{2,3,4,5},{0,7,6,0},{0,7,0,0},
    {1,0,0,0},{1,0,0,0},{2,2,2,2},{3,0,0,0},{3,4,0,0},{3,4,5,0},{3,4,5,6},{1,0,7,0},{2,1,0,0},{2,1,0,0},{2,0,0,0},{3,3,3,3},{4,0,0,0},{4,5,0,0},{4,5,6,0},{4,5,6,7},
    {5,6,7,0},{3,2,1,0},{3,2,0,0},{3,0,0,0},{4,4,4,4},{5,0,0,0},{5,6,0,0},{5,6,7,0},{6,7,0,0},{6,7,0,1},{4,3,2,0},{4,3,0,0},{4,0,0,0},{5,5,5,5},{6,0,0,0},{6,7,0,0},
    {7,0,0,0},{7,0,1,0},{7,0,1,2},{5,4,3,0},{5,4,0,0},{5,0,0,0},{6,6,6,6},{7,0,0,0},{0,0,0,0},{0,1,0,0},{0,1,2,0},{0,1,2,3},{6,5,4,0},{6,5,0,0},{6,0,0,0},{7,7,7,7} };
static int start_extra; static float seg_x0, seg_y0, seg_n; static int seg_i = -1, seg_k, start_frames, seg_h, turn_h[4], turn_n, turn_i, turn_frame, stop_n, stop_base, final_h = -1, arrived, turn_only;
static void turn_plan(int from, int to) {
    int k; turn_n = 0; turn_i = 0; if (from == to) return;
    for (k = 0; k < 4; k++) { turn_h[turn_n++] = turn_tbl[to + from * 8][k]; if (turn_tbl[to + from * 8][k] == to) break; }
}
static int adjust_steps(int n, int endf) {      /* the end-of-walk correction of FUN_0042e860 */
    if (endf == 3 || endf == 9) return n;
    switch (endf) {
    case 1: case 7: return n + 2;
    case 2: case 8: return n + 1;
    case 4: case 10: return n == 0 ? 5 : n - 1;
    case 5: case 11: return n < 2 ? n + 4 : n - 2;
    default: return n + 3;
    }
}
static void hero_step(void) {
    float dx, dy;
    if (!hwalk) return;
    if (turn_only) {      /* turning on the spot (FUN_0042e860 with the same start and end point): start frames 13, 14, then the intermediate headings at frame 14, then the standing frame */
        if (start_frames > 0) { hfr = 14 - (start_frames - 1); start_frames--; hero_follow(); return; }
        if (turn_i < turn_n) { hdir = turn_h[turn_i++]; hfr = 14; hero_follow(); return; }
        hfr = 0; hero_follow(); hwalk = 0; turn_only = 0;
        if (pend_code) { int c = pend_code, v = pend_verb; pend_code = 0; activate(c, v); }
        return;
    }
    if (arrived && turn_i < turn_n) { hdir = turn_h[turn_i++]; hfr = turn_frame; hero_follow(); return; }      /* the final heading, before the stop frames */
    if (stop_n > 0) {      /* arriving: stop frames, then the standing frame */
        int fr = stop_n == 3 ? stop_base : stop_n == 2 ? stop_base + 1 : 0;
        stop_n--; hfr = fr; hero_follow();
        if (stop_n == 0) {
            hwalk = 0; start_frames = 0; arrived = 0; if (hdir == 2) hdir = 3; else if (hdir == 6) hdir = 5;
            if (pend_code) { int c = pend_code, v = pend_verb; pend_code = 0; activate(c, v); }
        }
        return;
    }
    if (seg_i != pidx) {                                    /* a new segment: fix its heading and step count */
        float len, meas; int s0, s1, n;
        seg_i = pidx; seg_x0 = hx; seg_y0 = hy; seg_k = 0;
        dx = hpath[pidx][0] - hx; dy = hpath[pidx][1] - hy; seg_h = heading_of(dx, dy);
        len = sqrtf(dx * dx + dy * dy); meas = (seg_h == 0 || seg_h == 4) ? fabsf(dy) : (seg_h == 2 || seg_h == 6) ? fabsf(dx) : len;
        s0 = hero_scale_at((int)hx, (int)hy); s1 = hero_scale_at(hpath[pidx][0], hpath[pidx][1]);
        seg_n = meas / (((s0 + s1) * 0.5f) * step_len[seg_h] / 455.0f); if (seg_n < 1) seg_n = 1;
        n = (int)(seg_n + 0.5f);
        if (pidx == npath - 1) { int endf = (hstep + (hfr == 0 ? 11 : 0) + n - 2) % 12 + 1; if (n >= 2) n = adjust_steps(n, endf);      /* the arrival tick shows no walking frame: the last one drawn is n - 2 steps on */ if (n < 1) n = 1; seg_n = (float)n; }
        if (hfr == 0 && start_frames == 0) { start_frames = 2; start_extra = 1; turn_frame = 11; hstep = 11; } else turn_frame = hfr;
        turn_plan(hdir, seg_h);
    }
    if (start_frames > 0) { hfr = 14 - (start_frames - 1); start_frames--; hero_follow(); return; }
    if (start_extra) { start_extra = 0; hfr = 11; hero_follow(); return; }      /* the recording: frames 13, 14 and a third tick (frame 11) at the old heading, then the turning ticks */
    if (turn_i < turn_n) { hdir = turn_h[turn_i++]; hfr = turn_frame; hero_follow(); return; }
    hdir = seg_h;
    seg_k++;
    if (seg_k >= (int)(seg_n + 0.5f)) {
        hx = (float)hpath[pidx][0]; hy = (float)hpath[pidx][1]; pidx++;
        if (pidx >= npath) { arrived = 1; stop_base = hfr == 3 ? 15 : 17; stop_n = 3; turn_frame = hfr; if (final_h >= 0 && final_h != hdir) turn_plan(hdir, final_h); else turn_n = turn_i = 0; hero_follow(); return; }
    } else {
        float t = seg_k / seg_n;
        hx = seg_x0 + (hpath[pidx][0] - seg_x0) * t; hy = seg_y0 + (hpath[pidx][1] - seg_y0) * t;
    }
    hfr = 1 + (hstep++ % 12);                               /* 12-frame walk cycle */
    hero_follow();
}
static void hero_go(int tx, int ty, int code, int verb) {
    if (!hero_on) { if (code) activate(code, verb); return; }
    pend_code = code; pend_verb = verb; turn_only = 0; final_h = -1;
    if (plan_walk(tx, ty)) { hwalk = 1; hstep = 0; seg_i = -1; stop_n = 0; turn_n = turn_i = 0; start_frames = 0; arrived = 0; turn_only = 0; }
    else if (code) { pend_code = 0; activate(code, verb); }
}
/* the point to walk to for an object: its standing point when the scene defines one, else the tapped point */
static int heading_toward(int x0, int y0, int x1, int y1) {      /* FUN_00432800: only the diagonals and the two vertical headings */
    float ax_ = (float)abs(x1 - x0), ay_ = (float)abs(y1 - y0), sl;
    if (x1 == x0) return y1 <= y0 ? 0 : 4;
    sl = ay_ / ax_;
    if (x1 > x0) { if (y1 < y0) return sl >= 1.191754f ? 0 : 1; return sl >= 1.191754f ? 4 : 3; }
    if (y1 < y0) return sl >= 1.191754f ? 0 : 7;
    return sl >= 1.191754f ? 4 : 5;
}
static void hero_act(int code, int verb, int tx, int ty) {      /* what FUN_004328d0 does for a click on an object: the mode table says whether the hero walks to the object's stand point (and then turns to its heading) or only turns toward it */
    int d[6], mode = 1000, held = 0;
    if (O->walkmode_cb) { if (inv_sel && inv_sel <= ninv && O->inv_item_cb) held = O->inv_item_cb(inv_sel); mode = O->walkmode_cb(code, verb, held, d); }
    if (getenv("HERO_TRACE")) printf("act code %d verb %d held %d mode %d stand %d,%d dir %d anchor %d,%d hero %d,%d exitflag %d%c", code, verb, held, mode, d[0], d[1], d[2], d[3], d[4], (int)hx, (int)hy, d[5], 10);
    final_h = -1;
    if (mode == 1000) {
        if (S.stand && (S.stand[code * 2] || S.stand[code * 2 + 1])) { tx = S.stand[code * 2]; ty = S.stand[code * 2 + 1]; }
        hero_go(tx, ty, code, verb); return;
    }
    if (mode == -1 || mode == 0) {      /* no walking: turn toward the object (mode -1: stay as is) */
        pend_code = code; pend_verb = verb;
        if (mode == 0 && hero_on && (d[3] || d[4])) { int th = heading_toward((int)hx, (int)hy, d[3], d[4]); if (th != hdir) { turn_plan(hdir, th); turn_only = 1; start_frames = 2; hwalk = 1; npath = 0; pidx = 0; stop_n = 0; arrived = 0; return; } }
        { int c = pend_code, v = pend_verb; pend_code = 0; activate(c, v); } return;
    }
    if (d[0] || d[1]) { tx = d[0]; ty = d[1]; }
    hero_go(tx, ty, code, verb);
    if (hwalk && mode == 1) final_h = (int)d[2] & 7;
}
static void drain_walk(void) { int n = 0; while (hwalk && !busy && n++ < 4000) hero_step(); }


static void draw_invscreen(const unsigned short *px) {
    static SDL_Texture *itex;
    if (!itex) itex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, 1024, 600);
    SDL_UpdateTexture(itex, NULL, px, 1024 * 2); SDL_RenderCopy(ren, itex, NULL, NULL);
}
static int opt_open, quit_flag, opt_drag, opt_drag_x0, opt_drag_v0;
#define opt_mode opt_state[8]
#define opt_scroll opt_state[9]
#define opt_target opt_state[12]
/* hover zones of the options screen, from the game's own handlers (FUN_00424xxx): label rectangles and the hint it puts in the bottom bar */
static const struct { int x0, y0, x1, y1; const char *hint; } OPT_HOT[10] = {
    { 80, 250, 290, 278, "CHARGEZ UNE PARTIE SAUVEGARDEE" }, { 80, 292, 290, 320, "SAUVEGARDER VOTRE PARTIE DE RUNAWAY" }, { 80, 334, 290, 362, "EFFACEZ UNE SAUVEGARDE" },
    { 80, 376, 290, 404, "CONTINUER LA PARTIE" }, { 80, 418, 290, 446, "QUITTEZ RUNAWAY" }, { 440, 308, 610, 336, "VOIR LE GENERIQUE" },
    { 640, 320, 960, 348, "SAUVEGARDER LA CONFIGURATION ACTUELLE" }, { 640, 362, 960, 390, "RETABLIR LA CONFIGURATION PAR DEFAUT" },
    { 465, 498, 590, 526, "AJUSTEZ LE VOLUME SONORE" }, { 740, 498, 870, 526, "AJUSTEZ LA LUMINOSITE DU JEU" } };
static int mpx = -1, mpy = -1;
static void list_clamp(void);
static int list_count(void);
static int cell_at(int gx, int gy);
static int list_slot(int k);
static int slot_n;
static void draw_options(void) {
    static SDL_Texture *otx; const unsigned *px; SDL_Rect d; int k, gx = mpx - (VIEW_W - vw) / 2, gy = mpy - BAR;
    opt_state[7] = -1; opt_state[10] = -1; opt_state[11] = 0;
    if (opt_mode == 5) { if (gy >= 296 && gy < 346) opt_state[11] = (gx >= 540 && gx < 680) ? 1 : (gx >= 700 && gx < 840) ? 2 : 0; }
    else if (opt_mode == 4) { if (gy >= 296 && gy < 346) opt_state[11] = (gx >= 520 && gx < 680) ? 1 : (gx >= 700 && gx < 860) ? 2 : 0; }
    else if (opt_drag == 1) opt_state[7] = 8; else if (opt_drag == 2) opt_state[7] = 9;
    else if (mpx >= 0) {
        int top = opt_mode ? 5 : 10;      /* in a list only the left menu is live */
        for (k = 0; k < top; k++) if (gx >= OPT_HOT[k].x0 && gx < OPT_HOT[k].x1 && gy >= OPT_HOT[k].y0 && gy < OPT_HOT[k].y1) opt_state[7] = k;
        if (opt_mode) { int c = cell_at(gx, gy); list_clamp(); opt_state[10] = c; }
    }
    if (opt_mode == 5) snprintf(bar_text, sizeof bar_text, "CONFIRMER ? [ OUI / NON ]");
    else if (opt_mode == 4) snprintf(bar_text, sizeof bar_text, "%d ~ %s_", opt_target, g_save_desc);      /* the original types after \"N ~ \" with a caret */
    else if (opt_drag == 1) snprintf(bar_text, sizeof bar_text, "DEPLACEZ LA SOURIS LATERALEMENT POUR AJUSTER LE VOLUME");
    else if (opt_drag == 2) snprintf(bar_text, sizeof bar_text, "DEPLACEZ LA SOURIS LATERALEMENT POUR AJUSTER LA LUMINOSITE");
    else if (opt_state[7] >= 0) snprintf(bar_text, sizeof bar_text, "%s", OPT_HOT[opt_state[7]].hint);
    else if (opt_mode && opt_state[10] >= 0) { char d[128]; int s = list_slot(opt_state[10]); d[0] = 0; if (opt_state[10] < slot_n && O->slot_info_cb) O->slot_info_cb(s, d, sizeof d); snprintf(bar_text, sizeof bar_text, "%d ~ %s", s, d); }      /* the original: number ~ description of the slot under the pointer */
    else if (opt_mode == 3) snprintf(bar_text, sizeof bar_text, "CHOISISSEZ LA PARTIE A EFFACER");
    else if (opt_mode == 1) snprintf(bar_text, sizeof bar_text, "CHOISISSEZ LA PARTIE A CHARGER");
    else if (opt_mode == 2) snprintf(bar_text, sizeof bar_text, "CHOISISSEZ UN EMPLACEMENT");
    if (SDL_GetTicks() < bar_msg_until && opt_mode != 4 && opt_mode != 5) snprintf(bar_text, sizeof bar_text, "%s", bar_msg);
    px = O->options_cb(opt_state);
    if (!px) return;
    if (!otx) otx = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 1024, 600);
    SDL_UpdateTexture(otx, NULL, px, 1024 * 4); SDL_RenderCopy(ren, otx, NULL, NULL);
    /* the picture of where you are, in its frame */
    d.x = 80; d.y = 81; d.w = 212; d.h = 128; SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderFillRect(ren, &d);
    SDL_UpdateTexture(tex_frame, NULL, S.frame, S.w * 2);
    d.x = 84; d.y = 85; d.w = 204; d.h = 120; { SDL_Rect s; s.x = camx; s.y = camy; s.w = vw; s.h = vh; SDL_RenderCopy(ren, tex_frame, &s, &d); }
}
extern unsigned short g_patch[]; extern int g_patch_on, g_patch_w;
static int hm_n;
static void patch_apply(unsigned short *dst) {      /* what the game draws over the room by itself (breathing ...) */
    int x, y, w = g_patch_w < S.w ? g_patch_w : S.w, h = S.h < 600 ? S.h : 600;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { unsigned short c = g_patch[y * g_patch_w + x]; if (c != 0xF81F) dst[y * S.w + x] = c; }
}
static void draw_game(void) {
    char line[256]; int code; SDL_Rect src;
    if (opt_open && O->options_cb) { draw_options(); draw_subtitle(); return; }
    if (inv_open && O->invscreen_cb) { int c, x0, y0; const unsigned short *px = O->invscreen_cb(&c, &x0, &y0); if (px) { draw_invscreen(px); draw_subtitle(); return; } }
    { int ow, oh, ocx = 0, ocy = 0; const unsigned short *op = O->overlay_cb ? O->overlay_cb(&ow, &oh, &ocx, &ocy) : NULL;
      if (op) {
          static SDL_Texture *otex; static int otw, oth;
          if (!otex || otw != ow || oth != oh) { if (otex) SDL_DestroyTexture(otex); otex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, ow, oh); otw = ow; oth = oh; }
          SDL_UpdateTexture(otex, NULL, op, ow * 2);
          SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
          { SDL_Rect dst, srcr; int sw = ow < 1024 ? ow : 1024, sh = oh < 600 ? oh : 600; float sc = (float)VIEW_W / sw; if (ocx < 0) ocx = 0; if (ocy < 0) ocy = 0; if (ocx > ow - sw) ocx = ow - sw; if (ocy > oh - sh) ocy = oh - sh;
            srcr.x = ocx; srcr.y = ocy; srcr.w = sw; srcr.h = sh; if ((float)vh / sh < sc) sc = (float)vh / sh; dst.w = (int)(sw * sc); dst.h = (int)(sh * sc); dst.x = (VIEW_W - dst.w) / 2; dst.y = (vh - dst.h) / 2; SDL_RenderCopy(ren, otex, &srcr, &dst);
            if (g_vid_inset[0]) { char vn[64]; int vf; if (O->video_cb && O->video_cb(vn, &vf) && video_frame(vn, vf)) { SDL_Rect r; r.x = dst.x + (int)((g_vid_inset[1] - ocx) * sc); r.y = dst.y + (int)((g_vid_inset[2] - BAR - ocy) * sc);      /* the game gives screen coordinates (picture at y 84), the viewport starts at 84 */ r.w = (int)(g_vid_inset[3] * sc); r.h = (int)(g_vid_inset[4] * sc); SDL_RenderCopy(ren, V.tex, NULL, &r); } } }
          draw_subtitle(); return;
      } }
    { char vn[64]; int vf;
      if (O->video_cb && O->video_cb(vn, &vf) && video_frame(vn, vf)) {
          SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
          { SDL_Rect dst, vs; float sc = (float)vw / V.w; if ((float)vh / V.h < sc) sc = (float)vh / V.h; dst.w = (int)(V.w * sc); dst.h = (int)(V.h * sc); dst.x = (vw - dst.w) / 2; dst.y = (vh - dst.h) / 2;
            vs.x = 0; vs.y = 0; vs.w = V.w; vs.h = V.h; if (g_vid_crop > 0 && g_vid_crop < V.w) { vs.w = g_vid_crop; SDL_RenderCopy(ren, V.tex, &vs, &(SDL_Rect){ dst.x, dst.y, (int)(g_vid_crop * sc), dst.h }); } else SDL_RenderCopy(ren, V.tex, NULL, &dst);
            if (g_disp_on) { static SDL_Texture *dtex; static Uint32 *conv; int i; SDL_Rect sr; sr.x = 0; sr.y = 84; sr.w = 1024; sr.h = 600;
              if (!dtex) { dtex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 1024, 768); SDL_SetTextureBlendMode(dtex, SDL_BLENDMODE_BLEND); conv = (Uint32 *)malloc(1024 * 768 * 4); }
              for (i = 0; i < 1024 * 768; i++) { unsigned short c = g_disp[i]; conv[i] = c == 0xF81F ? 0 : 0xFF000000u | (((c >> 11) & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c & 31) * 255 / 31); }
              SDL_UpdateTexture(dtex, NULL, conv, 1024 * 4); SDL_RenderCopy(ren, dtex, &sr, &dst); } }
          draw_subtitle(); return;
      } }
    src.x = camx; src.y = camy; src.w = vw; src.h = vh;
    if (hero_on && hbuf && hbuf_n >= (size_t)S.w * S.h * 2) {
        memcpy(hbuf, S.frame, (size_t)S.w * S.h * 2); if (g_patch_on) patch_apply(hbuf);
        { int z = zone_at((int)hx, (int)hy); if (z && S.light) hero_tint(S.light[z * 3], S.light[z * 3 + 1], S.light[z * 3 + 2]); else hero_tint(100, 100, 100); }
        hero_set_depth(S.map, S.w, S.depth_idx, S.depth_thr, S.depth_on ? *S.depth_on : 0);
        { int pp, pf;
          if (getenv("TRACE_HM") && (++hm_n % 30) == 0) printf("draw hero: talking %d frame %d mouth %d pose %d\n", g_hero_talking, hfr, g_hero_mouth, O->pose_cb ? O->pose_cb(&pp, &pf) : -1);
          if (O->pose_cb && O->pose_cb(&pp, &pf)) hero_draw_gesture(hbuf, S.w, S.h, (int)hx, (int)hy, hero_scale_at((int)hx, (int)hy), hdir, S.hero_group / 2, pp, pf);
          else if (g_hero_talking && hfr == 0) hero_draw_talk(hbuf, S.w, S.h, (int)hx, (int)hy, hero_scale_at((int)hx, (int)hy), hdir, hfr, g_hero_mouth);
          else hero_draw(hbuf, S.w, S.h, (int)hx, (int)hy, hero_scale_at((int)hx, (int)hy), hdir, hfr); }
        SDL_UpdateTexture(tex_frame, NULL, hbuf, S.w * 2);
    } else if (g_patch_on && hbuf && hbuf_n >= (size_t)S.w * S.h * 2) { memcpy(hbuf, S.frame, (size_t)S.w * S.h * 2); patch_apply(hbuf); SDL_UpdateTexture(tex_frame, NULL, hbuf, S.w * 2);
    } else SDL_UpdateTexture(tex_frame, NULL, S.frame, S.w * 2);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex_frame, &src, NULL);
    if (sp_sel >= 1 && sp_sel <= SP.n) draw_sprite(sp_sel - 1);
    else if (sp_sel == SP.n + 1 && SP.n) { int i, last = -1; for (i = 0; i < SP.n; i++) if (SP.f[i].block != last) { last = SP.f[i].block; draw_sprite(i); } }
    SDL_RenderCopy(ren, tex_ovl, &src, NULL);
    if (dbg) { button(0, "?", hl); button(1, "<", 0); button(2, ">", 0); button(3, "S", sp_sel != 0); button(4, "T", st_open); button(5, "I", inv_open); button(6, "W", 0); button(7, "R", 0); }
    if (inv_open) draw_inventory();
    if (st_open) draw_states();
    if (sp_sel >= 1 && sp_sel <= SP.n) {
        sp_frame *f = &SP.f[sp_sel - 1];
        snprintf(line, sizeof line, "SPRITE %d/%d  block %d frame %d  at %d,%d  %dx%d", sp_sel, SP.n, f->block, f->frame, f->x, f->y, f->w, f->h);
        text_shadow(12, vh - 104, line, 1);
    } else if (sp_sel == SP.n + 1 && SP.n) text_shadow(12, vh - 104, "ALL BANKS (first frame of each)", 1);
    if (dbg) { char t[96]; snprintf(t, sizeof t, "%s", S.title); text_shadow(vw - 12 - (int)strlen(t) * FONT_CW, 8, t, 1); }
    if (dbg && (S.w > vw || S.h > vh)) { /* scroll hint bars */
        SDL_Rect b; SDL_SetRenderDrawColor(ren, 255, 255, 255, 140);
        if (S.w > vw) { b.h = 4; b.y = vh - 4; b.w = vw * vw / S.w; b.x = camx * vw / S.w; SDL_RenderFillRect(ren, &b); }
        if (S.h > vh) { b.w = 4; b.x = vw - 4; b.h = vh * vh / S.h; b.y = camy * vh / S.h; SDL_RenderFillRect(ren, &b); }
    }
    if ((pressed || hover_mode || armed) && cx >= 0 && !panning) {
        code = code_at(cx, cy);
        if (pressed || hover_mode) snprintf(line, sizeof line, "%s", code ? verb_text(code) : "");
        else line[0] = 0;
        if (!line[0] && armed) snprintf(line, sizeof line, "%s  (tap again)", verb_text(armed));
        if (line[0]) snprintf(bar_text, sizeof bar_text, "%s", line);
    }
    draw_subtitle();
    if (inv_sel && inv_sel <= ninv) { char t[80]; snprintf(t, sizeof t, "HOLDING: %s", invn[inv_sel - 1]); text_shadow(12, vh - 190, t, 1); }
    if (dbg && SDL_GetTicks() < toast_until) text_shadow(12, vh - 40, toast, 1);
}
/* the game's own cursors: one 60x60 cell of the chapter sheet per cursor type; item cursors from cell 41 (two cells per item) */
static int cursor_idx(void) {      /* the picture of the pointer: the verb under it, an exit arrow, or the item in hand */
    int idx = 0, gx = mpx - (VIEW_W - vw) / 2, gy = mpy - BAR;
    if (inv_sel && inv_sel <= ninv && O->inv_item_cb) { int id = O->inv_item_cb(inv_sel); idx = id > 0 ? 39 + 2 * id : 0; }
    else if (inv_open && iso_mode && O->invscreen_cb) {      /* the inventory screen: take (2) or look (1) over an item */
        int c, x0, y0, k; (void)O->invscreen_cb(&c, &x0, &y0);
        for (k = 0; k < ninv && c > 0; k++) { int ix = x0 + (k % c) * 96, iy = y0 + (k / c) * 96; if (gx >= ix && gx < ix + 80 && gy >= iy && gy < iy + 80) { idx = inv_verb_item == k + 1 ? inv_iso_verb : 2; break; } }
    }
    else if (gy >= 0 && gy < vh && !inv_open) {
        int c = code_at(gx + camx, gy + camy), t = c && O->cursor_type_cb ? O->cursor_type_cb(c) : 0;
        if (iso_mode) { if (c && iso_verb_code == c && iso_verb) t = iso_verb; else if (iso_verb_code != c) iso_verb_code = -1; }
        if (t == 4) idx = gx < vw / 2 ? (gy < vh / 2 ? 4 : 7) : (gy < vh / 2 ? 5 : 6);     /* exit: a diagonal arrow towards the side of the picture */
        else idx = t;
    }
    return idx;
}
static void draw_cursor(void) {
    static SDL_Texture *ct; static const unsigned short *sheet; int idx = 0; SDL_Rect s, d;
    if (!O->cursor_sheet_cb || mpx < 0 || (g_cutscene && busy)) return;
    if (!sheet || !ct) {
        Uint32 *px; int i; sheet = O->cursor_sheet_cb(); if (!sheet) return;
        px = (Uint32 *)malloc(904 * 540 * 4);
        for (i = 0; i < 904 * 540; i++) { unsigned c = sheet[i]; px[i] = c == 0x6841 ? 0 : 0xFF000000u | (((c >> 11) & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c & 31) * 255 / 31); }
        ct = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 904, 540); SDL_UpdateTexture(ct, NULL, px, 904 * 4); SDL_SetTextureBlendMode(ct, SDL_BLENDMODE_BLEND); free(px);
    }
    idx = cursor_idx();
    s.x = (idx % 15) * 60; s.y = (idx / 15) * 60; s.w = 60; s.h = 60; d.x = mpx - 30; d.y = mpy - 30; d.w = 60; d.h = 60;
    SDL_RenderCopy(ren, ct, &s, &d);
}
/* the top-bar icons of the game (inventory bag at x 312, options at x 612): they fade in while the pointer is in the bar and light up under it */
static void draw_topicons(void) {
    if (g_cutscene && busy) return;
    static SDL_Texture *tx[2]; static int fr[2]; int w, inbar = mpy >= 0 && mpy < BAR;
    for (w = 0; w < 2; w++) {
        const unsigned short *st; int x0 = w ? 612 : 312, hover = inbar && mpx >= x0 + 20 && mpx < x0 + 80, target = hover ? 6 : (inbar ? 5 : 0);
        SDL_Rect s, d;
        if (!O->topicon_cb) return;
        if (!tx[w]) { Uint32 *px; int i; st = O->topicon_cb(w); if (!st) continue; px = (Uint32 *)malloc(700 * 74 * 4);
            for (i = 0; i < 700 * 74; i++) { unsigned c = st[i]; px[i] = 0xFF000000u | (((c >> 11) & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c & 31) * 255 / 31); }
            tx[w] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 700, 74); SDL_UpdateTexture(tx[w], NULL, px, 700 * 4); free(px); }
        if (fr[w] < target) fr[w]++; else if (fr[w] > target) fr[w]--;
        if (fr[w] <= 0) continue;
        s.x = fr[w] * 100; s.y = 0; s.w = 100; s.h = 74; d.x = x0; d.y = 5; d.w = 100; d.h = 74; SDL_RenderCopy(ren, tx[w], &s, &d);
        if (hover) snprintf(bar_text, sizeof bar_text, "%s", w ? (opt_open ? "CONTINUER LA PARTIE" : "OPTIONS") : (inv_open ? "CONTINUER LA PARTIE" : "INVENTAIRE"));
    }
}
/* what the pointer is over, in the bottom bar: "REGARDER <name>", or "UTILISER <held> AVEC <name>" while an item is held */
static void hover_label(void) {
    int gx = mpx - (VIEW_W - vw) / 2, gy = mpy - BAR; char name[96] = "";
    if (mpx < 0 || gy < 0 || gy >= vh || opt_open || bar_text[0]) return;
    if (inv_open && O->invscreen_cb) {
        int c, x0, y0, k; (void)O->invscreen_cb(&c, &x0, &y0);
        for (k = 0; k < ninv && c > 0; k++) {
            int ix = x0 + (k % c) * 96, iy = y0 + (k / c) * 96;
            if (gx >= ix && gx < ix + 80 && gy >= iy && gy < iy + 80) { snprintf(name, sizeof name, "%s", invn[k]); break; }
        }
        if (k >= ninv || c <= 0) return;
        if (inv_sel && inv_sel <= ninv) { if (inv_sel == k + 1) snprintf(bar_text, sizeof bar_text, "UTILISER %s", name); else snprintf(bar_text, sizeof bar_text, "UTILISER %s AVEC %s", invn[inv_sel - 1], name); }
        else snprintf(bar_text, sizeof bar_text, "REGARDER %s", name);
        return;
    }
    if (inv_open) return;
    { int c = code_at(gx + camx, gy + camy); if (!c) return; snprintf(name, sizeof name, "%s", verb_text(c)); if (!name[0]) return;
      { char *h = strchr(name, '#'); if (h) { if (h > name && h[-1] == ' ') h--; *h = 0; if (!name[0]) return; } } }      /* '#' = a placeholder for the object's own name, which the table does not hold */
    if (inv_sel && inv_sel <= ninv) snprintf(bar_text, sizeof bar_text, "UTILISER %s AVEC %s", invn[inv_sel - 1], name);
    else snprintf(bar_text, sizeof bar_text, "%s", name);
}
static void draw_bars(void) {
    SDL_Rect r;
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    r.x = 0; r.y = 0; r.w = VIEW_W; r.h = BAR; SDL_RenderFillRect(ren, &r); r.y = BAR + VIEW_H; SDL_RenderFillRect(ren, &r);
    draw_topicons();
    draw_cursor();
    hover_label();
    sub_in_bar = 1; draw_subtitle(); sub_in_bar = 0;
    if (!(SDL_GetTicks() < sub_until && subtitle[0]) && bar_text[0] && !bar_game_text(bar_text, 0)) text_shadow((VIEW_W - (int)strlen(bar_text) * FONT_CW) / 2, VIEW_H + BAR + (BAR - FONT_CH) / 2, bar_text, 1);
    bar_text[0] = 0;
}
extern int g_blank;
static void draw(void) {
    SDL_Rect vp;
    SDL_RenderSetViewport(ren, NULL);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
    vp.x = (VIEW_W - vw) / 2; vp.y = BAR; vp.w = vw; vp.h = vh;
    { int ow_, oh_, cx_, cy_; if (!opt_open && !inv_open && O->overlay_cb && O->overlay_cb(&ow_, &oh_, &cx_, &cy_)) { vp.x = 0; vp.w = VIEW_W; } }      /* what the game draws itself fills the whole 1024 width, whatever scene is loaded */
    SDL_RenderSetViewport(ren, &vp);
    if (g_blank) return;
    draw_game();
    if (opt_state[6] != 51) { SDL_Rect f; f.x = 0; f.y = 0; f.w = vw; f.h = vh; SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        if (opt_state[6] < 51) SDL_SetRenderDrawColor(ren, 0, 0, 0, (51 - opt_state[6]) * 170 / 51); else SDL_SetRenderDrawColor(ren, 255, 255, 255, (opt_state[6] - 51) * 110 / 51);
        SDL_RenderFillRect(ren, &f); }
    SDL_RenderSetViewport(ren, NULL);
    draw_bars();
}

static int change_scene(int step);
static int change_scene(int step);
static void finish_event(int r, char *ev, int clip) {
    fe_armed(0);
    char msg[640], *bar;
    if (g_hero_place[0]) { g_hero_place[0] = 0; hx = (float)g_hero_place[1]; hy = (float)g_hero_place[2]; hdir = g_hero_place[3]; hwalk = 0; npath = 0; camx = (int)hx - vw / 2; camy = (int)hy - vh / 2; clamp_cam(); if (g_hero_place[4]) { g_hero_place[4] = 0; hpath[0][0] = (short)g_hero_place[5]; hpath[0][1] = (short)g_hero_place[6]; npath = 1; pidx = 0; hwalk = 1; hstep = 0; pend_code = 0; }      /* the script walks the hero in a straight line */ printf("hero placed by the script at %d,%d facing %d\n", g_hero_place[1], g_hero_place[2], g_hero_place[3]); }
    snprintf(msg, sizeof msg, "%s", busy_label);
    bar = strchr(ev, '|');
    if (bar) { *bar = 0; set_subtitle(bar + 1); play_clip(clip); }
    if (ev[0]) { size_t n = strlen(msg); snprintf(msg + n, sizeof msg - n, "  >> %s", ev); }
    printf("%s\n", msg); set_toast(msg);
    sounds_poll(); inv_refresh();
    if (r == 1) { armed = 0; rebuild_overlay(); states_refresh(); inv_refresh(); }
    else if (r == 2) { change_scene(0); }
}
/* an action whose target is an inventory item (row 1..n): look / open it, or use the held item (held_slot) on it */
static int row_of_id(int id) { int r; for (r = 1; r <= ninv && r <= 40; r++) if (O->inv_item_cb && O->inv_item_cb(r) == id) return r; return 0; }
static void activate_item(int row, int verb, int held_slot) {
    int r = 0, clip = -1, id = O->inv_item_cb ? O->inv_item_cb(row) : 0; char ev[420];
    if (!id || !O->event_cb) return;
    snprintf(busy_label, sizeof busy_label, "%s %s", verb == 1 ? "LOOK" : verb == 3 ? "OPEN" : "USE", invn[row - 1]);
    ev[0] = 0;
    r = O->event_cb(200 + id, verb, ev, sizeof ev, &clip, held_slot);
    if (r == -2) { busy = 1; last_step = SDL_GetTicks(); return; }
    finish_event(r, ev, clip);
}
static int clear_held_after;      /* scripted tests: drop the item in hand once the walk to the object is over and the action has started */
static void activate(int code, int verb) {
    int r = 0, clip = -1; char ev[420];
    snprintf(busy_label, sizeof busy_label, "%s code %d: %s", verb == 1 ? "LOOK" : "ACTION", code, verb_text(code));
    ev[0] = 0;
    if (O->event_cb) r = O->event_cb(code, verb, ev, sizeof ev, &clip, inv_sel <= ninv ? inv_sel : 0);   /* the scene's handler for this object */
    if (clear_held_after) { clear_held_after = 0; inv_sel = 0; }
    if (r == -2) {                                              /* a script that waits for frames: run it one frame at a time */
        busy = 1; last_step = SDL_GetTicks();
        if (S.cam_x) { *S.cam_x = (short)camx; *S.cam_y = (short)camy; }
        return;
    }
    finish_event(r, ev, clip);
}
/* one frame of the running script; returns 1 while it is still running */
static int busy_step(void) {
    int res = 0, clip = -1, rc; char ev[420]; ev[0] = 0;
    rc = O->step_cb ? O->step_cb(ev, sizeof ev, &clip, &res) : 0;
    if (S.cam_x) { camx = *S.cam_x; camy = *S.cam_y; clamp_cam(); }
    sounds_poll();
    if (O->say_cb) { char t[400]; int c = -1; while (O->say_cb(t, sizeof t, &c)) { sq_push(t, c, g_say_color | (g_say_hero << 8)); c = -1; } sq_frame(); }
    if (rc && g_hero_place[0] && g_hero_place[7]) {      /* the script walks (or turns) the hero: same animation as a walk of the player, the script waits for the end */
        int x0 = g_hero_place[1], y0 = g_hero_place[2], dir = g_hero_place[3], x1 = g_hero_place[5], y1 = g_hero_place[6], moving = g_hero_place[4];
        g_hero_place[0] = 0; g_hero_place[4] = 0; g_hero_place[7] = 0; hero_on = 1; pend_code = 0; final_h = -1;
        if ((int)hx != x0 || (int)hy != y0) { hx = (float)x0; hy = (float)y0; }
        if (!moving) { if (dir != hdir) { turn_plan(hdir, dir); turn_only = 1; start_frames = 2; hwalk = 1; npath = 0; pidx = 0; stop_n = 0; arrived = 0; } else hwalk = 0; }
        else { hero_go(x1, y1, 0, 0); final_h = dir; }
        printf("hero walks for the script %d,%d -> %d,%d facing %d%c", x0, y0, moving ? x1 : x0, moving ? y1 : y0, dir, 10);
    }
    if (rc && g_hero_place[0]) { g_hero_place[0] = 0; hx = (float)g_hero_place[1]; hy = (float)g_hero_place[2]; hdir = g_hero_place[3]; hwalk = 0; npath = 0; hero_on = 1; if (g_hero_place[4]) { g_hero_place[4] = 0; hpath[0][0] = (short)g_hero_place[5]; hpath[0][1] = (short)g_hero_place[6]; npath = 1; pidx = 0; hwalk = 1; hstep = 0; } printf("hero placed during the script at %d,%d facing %d%c", g_hero_place[1], g_hero_place[2], g_hero_place[3], 10); }
    if (!rc) { busy = 0; finish_event(res, ev, clip); return 0; }
    return 1;
}


static int alloc_textures(void) {
    if (tex_frame) SDL_DestroyTexture(tex_frame);
    if (tex_ovl) SDL_DestroyTexture(tex_ovl);
    free(ovl_px);
    vw = S.w < VIEW_W ? S.w : VIEW_W; vh = S.h < VIEW_H ? S.h : VIEW_H;
    SDL_RenderSetLogicalSize(ren, VIEW_W, WIN_H);
    tex_frame = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, S.w, S.h);
    tex_ovl = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, S.w, S.h);
    SDL_SetTextureBlendMode(tex_ovl, SDL_BLENDMODE_BLEND);
    ovl_px = (unsigned int *)calloc((size_t)S.w * S.h, 4);
    tex_w = S.w; tex_h = S.h;
    return (tex_frame && tex_ovl && ovl_px) ? 0 : 1;
}

static int change_scene(int step) {
    fe_scene n;
    memset(&n, 0, sizeof n);
    if (O->scene_cb(step, &n) != 0) return 1;
    S = n; armed = 0; pressed = 0; panning = 0; cx = cy = -1; camx = camy = 0;
    load_names(S.names_tsv);
    if (S.w != tex_w || S.h != tex_h) { if (alloc_textures()) return 1; }
    hero_reset(); clamp_cam(); rebuild_overlay(); sprites_load(); states_refresh(); inv_refresh(); music_set(S.music_path, S.music_off, S.music_len);
    if (S.enter_pending && O->enter_cb) { char ev[420]; int clip = -1; ev[0] = 0; if (O->enter_cb(ev, sizeof ev, &clip) == -2) { busy = 1; last_step = SDL_GetTicks(); snprintf(busy_label, sizeof busy_label, "ENTER %s", S.title); } }
    printf("scene %s  %dx%d\n", S.title, S.w, S.h);
    return 0;
}

static void do_save(void) { if (O->save_cb) { int r = O->save_cb(1); set_toast(r ? "save failed" : "game saved (slot 1)"); printf("save slot 1: %s\n", r ? "failed" : "ok"); } }
static void do_load(void) {
    if (O->load_cb) {
        int r = O->load_cb(1);
        if (r) { set_toast("no saved game"); printf("load slot 1: none\n"); }
        else { change_scene(0); set_toast("game loaded (slot 1)"); printf("load slot 1: ok\n"); }
    }
}
static void advance_state(int k) {
    if (!O->state_set || O->state_set(k)) return;
    armed = 0; rebuild_overlay(); states_refresh();
    printf("state %s -> %d\n", ST[k].label, ST[k].value);
}

/* Pointer events come in screen (viewport) coordinates. */
/* volume and brightness: press on the knob or the slider's handle and move the pointer sideways, one pixel = one step (the game's own FUN_00429c20 / FUN_00429f10) */
static void opt_set_drag(int sx, int sy) {
    int d = sx - opt_drag_x0; (void)sy;
    if (opt_drag == 1) { int v = opt_drag_v0 + d; opt_state[5] = v < 0 ? 0 : v > 100 ? 100 : v; }
    else if (opt_drag == 2) { int v = opt_drag_v0 + d * 10000 / 18252; opt_state[6] = v < 0 ? 0 : v > 102 ? 102 : v; }
}
static void opt_cfg_save(void) { FILE *f = fopen("port_options.cfg", "w"); if (f) { int k; for (k = 0; k < 7; k++) fprintf(f, "%d ", opt_state[k]); fclose(f); } }
static void opt_cfg_load(void) { FILE *f = fopen("port_options.cfg", "r"); if (f) { int v[7], k, ok = 1; for (k = 0; k < 7; k++) if (fscanf(f, "%d", &v[k]) != 1) ok = 0; fclose(f); if (ok) { for (k = 0; k < 7; k++) opt_state[k] = v[k]; mute = opt_state[0]; } } }
static void opt_msg(const char *s) { snprintf(bar_msg, sizeof bar_msg, "%s", s); bar_msg_until = SDL_GetTicks() + 2500; }
/* the list of saved games (load / save / erase screens): 3 columns x 4 rows of 204x120 thumbnails, scrolled by rows */
#define SLOT_MAX 200
static int slot_order[SLOT_MAX + 1], slot_n;
static void slots_refresh(void) { int s; slot_n = 0; if (!O->slot_info_cb) return; for (s = 1; s <= SLOT_MAX; s++) if (O->slot_info_cb(s, NULL, 0)) slot_order[slot_n++] = s; }
static int next_free_slot(void) { int s, k; for (s = 1; s <= SLOT_MAX; s++) { int used = 0; for (k = 0; k < slot_n; k++) if (slot_order[k] == s) used = 1; if (!used) return s; } return 0; }
static int list_count(void) { return slot_n + (opt_mode == 2 && next_free_slot() ? 1 : 0); }
static int list_slot(int k) { return k < slot_n ? slot_order[k] : next_free_slot(); }
static void list_clamp(void) { int rows = (list_count() + 2) / 3, maxs = rows > 4 ? rows - 4 : 0; if (opt_scroll > maxs) opt_scroll = maxs; if (opt_scroll < 0) opt_scroll = 0; }
static int cell_at(int gx, int gy) {      /* list index under a point, or -1 */
    int col = (gx - 377) / 210, row = (gy - 23) / 139, k;
    if (gx < 377 || gy < 23 || col > 2 || row > 3 || (gx - 377) % 210 >= 204 || (gy - 23) % 139 >= 138) return -1;
    k = (opt_scroll + row) * 3 + col; return k < list_count() ? k : -1;
}
static void opt_open_list(int mode) { opt_mode = mode; opt_scroll = 0; slots_refresh(); if (mode != 2 && !slot_n) { opt_mode = 0; opt_msg("AUCUNE PARTIE SAUVEGARDEE"); } }
static void do_load_slot(int slot) {
    if (O->load_cb) { int r = O->load_cb(slot); if (r) opt_msg("PARTIE ILLISIBLE"); else { change_scene(0); opt_open = 0; opt_mode = 0; printf("load slot %d: ok\n", slot); } }
}
static void do_save_slot(int slot) {
    if (O->save_cb) { int r = O->save_cb(slot); opt_msg(r ? "ECHEC DE LA SAUVEGARDE" : "PARTIE SAUVEGARDEE"); printf("save slot %d: %s\n", slot, r ? "failed" : "ok"); }
    opt_mode = 0;
}
static void text_stop(void) { SDL_StopTextInput(); }
/* the mouse the way the game reads it (FUN_00433740, FUN_00411d..): the left button acts with the verb under the pointer, the right button cycles the verbs of the object, or drops the item in hand */
static unsigned dbl_t; static int dbl_x, dbl_y;      /* the last left click (Windows double-click: 500 ms, 4 x 4 px) */
static void iso_scene_click(int sx, int sy) {
    unsigned now = SDL_GetTicks(); int dbl = dbl_t && (now - dbl_t) <= 500 && abs(sx - dbl_x) <= 2 && abs(sy - dbl_y) <= 2;
    int c = code_at(sx + camx, sy + camy), v = 0;
    dbl_t = dbl ? 0 : now; dbl_x = sx; dbl_y = sy;      /* after a double click the next click starts a new pair */
    if (inv_sel) { if (c) hero_act(c, 2, sx + camx, sy + camy); else hero_go(sx + camx, sy + camy, 0, 0); return; }
    if (c && O->cursor_type_cb) { v = O->cursor_type_cb(c); if (iso_verb_code == c && iso_verb) v = iso_verb; }
    if (!c || v <= 0) { hero_go(sx + camx, sy + camy, 0, 0); return; }
    if (dbl && v == 4 && O->walkmode_cb) {      /* WM_LBUTTONDBLCLK on an exit region (window procedure 0x4075c0): DAT_009d4499 is armed and the hero loop runs the exit action at once, without waiting for the walk the first click started */
        int d[6]; O->walkmode_cb(c, v, 0, d);
        if (d[5]) { hwalk = 0; npath = 0; turn_only = 0; arrived = 0; stop_n = 0; pend_code = 0; printf("double click on exit %d: leaving at once%c", c, 10); fe_armed(1); activate(c, v); return; }
    }
    hero_act(c, v, sx + camx, sy + camy);
}
static int cycle_verb(int kind, int v) {
    switch (kind) {
    case 1: return (v == 1) + 1;
    case 2: return v != 1 ? 1 : 3;
    case 3: return (v == 2) + 2;
    case 4: return v != 1 ? 1 : 4;
    case 5: return v == 2 ? 4 : 2;
    }
    return v;
}
static void iso_right_click(int sx, int sy) {
    if (inv_sel) { inv_sel = 0; return; }
    if (inv_open && O->invscreen_cb) {
        int c, x0, y0, k; (void)O->invscreen_cb(&c, &x0, &y0);
        for (k = 0; k < ninv && c > 0; k++) {
            int ix = x0 + (k % c) * 96, iy = y0 + (k / c) * 96;
            if (sx >= ix && sx < ix + 80 && sy >= iy && sy < iy + 80) {
                int id = O->inv_item_cb ? O->inv_item_cb(k + 1) : 0, cur = inv_verb_item == k + 1 ? inv_iso_verb : 2;
                inv_iso_verb = cycle_verb(O->cycle_cb ? O->cycle_cb(id, 1) : 0, cur); inv_verb_item = k + 1; return;
            }
        }
        return;
    }
    { int c = code_at(sx + camx, sy + camy), cur;
      if (!c) return;
      cur = (iso_verb_code == c && iso_verb) ? iso_verb : (O->cursor_type_cb ? O->cursor_type_cb(c) : 0);
      iso_verb = cycle_verb(O->cycle_cb ? O->cycle_cb(c, 0) : 0, cur); iso_verb_code = c; }
}
static void iso_inv_click(int k) {
    if (inv_sel) { if (inv_sel == k + 1) { inv_sel = 0; return; } { int held = inv_sel; inv_sel = 0; activate_item(k + 1, 2, held); } return; }
    { int v = inv_verb_item == k + 1 ? inv_iso_verb : 2; if (v == 2) { inv_sel = k + 1; return; } activate_item(k + 1, v == 3 ? 3 : 1, 0); }
}
static void pointer_down(int sx, int sy) {
    if (!busy && fe_speech_busy()) { speech_skip(); return; }      /* the script ended but a line is still spoken: the click ends it, as in the original (FUN_00433740 takes the click first while the hero speaks) */
    if (busy) { if (fe_speech_busy()) { speech_skip(); return; } if (iso_mode) return; if (O->abort_cb) O->abort_cb(); return; }          /* a tap ends the spoken line; with nothing spoken it skips the running script */
    if (in_btn(0, sx, sy)) { hl = !hl; rebuild_overlay(); printf("highlight %s\n", hl ? "on" : "off"); return; }
    if (in_btn(1, sx, sy)) { change_scene(-1); return; }
    if (in_btn(2, sx, sy)) { change_scene(+1); return; }
    if (in_btn(3, sx, sy)) { sprite_select(sp_sel + 1); return; }
    if (in_btn(4, sx, sy)) { st_open = !st_open; states_refresh(); return; }
    if (in_btn(5, sx, sy)) { inv_open = !inv_open; inv_refresh(); return; }
    if (in_btn(6, sx, sy)) { do_save(); return; }
    if (in_btn(7, sx, sy)) { do_load(); return; }
    if (opt_open && O->options_cb) {      /* options screen */
        int r, i;
        if (opt_mode >= 4) return;      /* typing a description or confirming: answered in the bottom bar */
        for (i = 0; i < 5; i++) if (sx >= OPT_HOT[i].x0 && sx < OPT_HOT[i].x1 && sy >= OPT_HOT[i].y0 && sy < OPT_HOT[i].y1) {
            if (i == 0) opt_open_list(1); else if (i == 1) opt_open_list(2); else if (i == 2) opt_open_list(3);
            else if (i == 3) { opt_open = 0; opt_mode = 0; } else if (i == 4) quit_flag = 1;
            return;
        }
        if (opt_mode) {      /* a list of saved games is showing */
            int k;
            if (sx >= 975 && sx < 1008 && sy >= 20 && sy < 60) { opt_scroll--; list_clamp(); return; }
            if (sx >= 975 && sx < 1008 && sy >= 540 && sy < 580) { opt_scroll++; list_clamp(); return; }
            k = cell_at(sx, sy);
            if (k >= 0) {
                int slot = list_slot(k); opt_target = slot;
                if (opt_mode == 1) do_load_slot(slot);
                else if (opt_mode == 2) { g_save_desc[0] = 0; opt_mode = 4; SDL_StartTextInput(); }
                else if (opt_mode == 3) opt_mode = 5;
            }
            return;
        }
        if (sx >= OPT_HOT[8].x0 && sx < OPT_HOT[8].x1 && sy >= 380 && sy < 495) { opt_drag = 1; opt_drag_x0 = sx; opt_drag_v0 = opt_state[5]; return; }
        { int hl_ = 699 + opt_state[6] * 18252 / 10000; if (sx >= hl_ - 12 && sx < hl_ + 28 && sy >= 430 && sy < 490) { opt_drag = 2; opt_drag_x0 = sx; opt_drag_v0 = opt_state[6]; return; } }
        if (sx >= OPT_HOT[5].x0 && sx < OPT_HOT[5].x1 && sy >= OPT_HOT[5].y0 && sy < OPT_HOT[5].y1 && O->credits_cb) { char ev[420]; int clip = -1; ev[0] = 0; opt_open = 0; subtitle[0] = 0; sub_until = 0; if (O->credits_cb(ev, sizeof ev, &clip) == -2) { busy = 1; last_step = SDL_GetTicks(); snprintf(busy_label, sizeof busy_label, "CREDITS"); } return; }
        if (sx >= OPT_HOT[6].x0 && sx < OPT_HOT[6].x1 && sy >= OPT_HOT[6].y0 && sy < OPT_HOT[6].y1) { opt_cfg_save(); opt_msg("CONFIGURATION ACTUELLE SAUVEGARDEE"); return; }
        if (sx >= OPT_HOT[7].x0 && sx < OPT_HOT[7].x1 && sy >= OPT_HOT[7].y0 && sy < OPT_HOT[7].y1) { int k; for (k = 0; k < 5; k++) opt_state[k] = 0; opt_state[5] = 75; opt_state[6] = 51; mute = 0; opt_msg("CONFIGURATION PAR DEFAUT RETABLIE"); return; }
        for (r = 0; r < 5; r++) if (abs(sy - (90 + 42 * r)) < 18) {
            if (sx >= 700 && sx < 830) opt_state[r] = 0; else if (sx >= 840 && sx < 1000) opt_state[r] = 1;
            if (r == 0) { mute = opt_state[0]; if (mdev) SDL_ClearQueuedAudio(mdev); }
            return;
        }
        return;
    }
    if (inv_open && O->invscreen_cb) {      /* the game's own inventory screen: tap an icon to take it, tap another to combine, tap the same again to look at it */
        int c, x0, y0, k; (void)O->invscreen_cb(&c, &x0, &y0);
        for (k = 0; k < ninv && c > 0; k++) {
            int ix = x0 + (k % c) * 96, iy = y0 + (k / c) * 96;
            if (sx >= ix && sx < ix + 80 && sy >= iy && sy < iy + 80) {
                if (iso_mode) { iso_inv_click(k); return; }
                if (inv_sel && inv_sel != k + 1) { int held = inv_sel; inv_sel = 0; activate_item(k + 1, 2, held); }
                else if (inv_sel == k + 1) { inv_sel = 0; activate_item(k + 1, 1, 0); }
                else { inv_sel = k + 1; printf("holding: %s\n", invn[k]); }
                return;
            }
        }
        return;
    }
    if (inv_open) {      /* tap an inventory row to hold that item; tap it again to put it away */
        int k;
        for (k = 0; k < ninv; k++) {
            int x0 = vw - 400, y0 = 44 + 28 + k * 26;
            if (inv_sel == k + 1 && sy >= y0 && sy < y0 + 26 && sx >= x0 + 388 - 128 && sx < x0 + 388 - 66) { activate_item(k + 1, 1, 0); return; }     /* LOOK */
            if (inv_sel == k + 1 && sy >= y0 && sy < y0 + 26 && sx >= x0 + 388 - 62 && sx < x0 + 388) { activate_item(k + 1, 3, 0); return; }          /* OPEN / search */
            if (sx >= x0 && sx < x0 + 388 && sy >= y0 && sy < y0 + 26) {
                if (inv_sel && inv_sel != k + 1) { int held = inv_sel; inv_sel = 0; activate_item(k + 1, 2, held); return; }     /* combine the held item with this one */
                inv_sel = (inv_sel == k + 1) ? 0 : k + 1; printf("holding: %s\n", inv_sel ? invn[k] : "nothing"); return;
            }
        }
    }
    if (st_open) { int k; for (k = 0; k < nst; k++) { SDL_Rect r = st_row(k); if (sx >= r.x && sx < r.x + r.w && sy >= r.y && sy < r.y + r.h) { advance_state(k); return; } } }
    if (iso_mode) { iso_scene_click(sx, sy); return; }
    cx = sx + camx; cy = sy + camy; down_sx = last_sx = sx; down_sy = last_sy = sy; panning = 0;
    if (hover_mode) { int c = code_at(cx, cy); if (c) hero_act(c, 2, cx, cy); else hero_go(cx, cy, 0, 0); return; }
    pressed = 1; longfired = 0; down_ms = SDL_GetTicks();
}
static void pointer_move(int sx, int sy) {
    if (opt_drag) { opt_set_drag(sx, sy); return; }
    if (hover_mode) { cx = sx + camx; cy = sy + camy; return; }
    if (!pressed) return;
    if (!panning && (abs(sx - down_sx) > PAN_THRESHOLD || abs(sy - down_sy) > PAN_THRESHOLD)) panning = 1;
    if (panning) { camx -= sx - last_sx; camy -= sy - last_sy; clamp_cam(); }
    last_sx = sx; last_sy = sy; cx = sx + camx; cy = sy + camy;
}
/* window (logical 1024x768) -> picture coordinates; the top bar holds the bag and the options icon */
static void opt_bar_click(int wx) {      /* the words OUI / NON of "CONFIRMER ? [ OUI / NON ]" in the bottom bar (positions from the text's own extent), or a tap on the description line to validate it */
    if (opt_mode == 4) { text_stop(); do_save_slot(opt_target); return; }
    if (opt_mode == 5) {
        int w = g_bar_x1 - g_bar_x0, o0 = g_bar_x0 + w * 13 / 25, o1 = g_bar_x0 + w * 18 / 25, n0 = g_bar_x0 + w * 19 / 25, n1 = g_bar_x0 + w * 24 / 25;
        if (wx >= o0 - 16 && wx < o1 + 8) { if (O->erase_cb) O->erase_cb(opt_target); opt_msg("PARTIE EFFACEE"); slots_refresh(); list_clamp(); opt_mode = slot_n ? 3 : 0; }
        else if (wx >= n0 - 8 && wx < n1 + 16) opt_mode = 3;
    }
}
static int map_ptr(int *x, int *y, int down) {
    mpx = *x; mpy = *y;
    *x -= (VIEW_W - vw) / 2; *y -= BAR;
    if (down && (*y < 0 || *y >= vh) && fe_speech_busy()) { speech_skip(); return 0; }      /* FUN_00433740 first of all takes a click that falls during speech: it ends the line, wherever it is, bars included */
    if (*y < 0) {      /* the top bar: only the two icons answer (FUN_00433740: bag for x 0x138-0x19b, options for x 0x264-0x2c7, y under 0x4a) */
        if (down && !(g_cutscene && busy) && mpy < 0x4a) { if (mpx > 0x137 && mpx < 0x19c) { inv_open = !inv_open; opt_open = 0; inv_refresh(); } else if (mpx > 0x263 && mpx < 0x2c8) { opt_open = !opt_open; inv_open = 0; } }
        return 0; }
    if (*y >= vh) { if (down && opt_open && opt_mode >= 4) opt_bar_click(mpx); return 0; }
    return 1;
}
static void pointer_up(void) {
    int c;
    if (opt_drag) { opt_drag = 0; return; }
    if (hover_mode || !pressed) return;
    pressed = 0;
    if (longfired) { longfired = 0; return; }                /* a long press already did its LOOK */
    if (panning) { panning = 0; return; }          /* a drag scrolls the scene, it is not a tap */
    c = code_at(cx, cy);
    if (c && c == armed) { hero_act(c, 2, cx, cy); armed = 0; }
    else if (!c) { armed = 0; hero_go(cx, cy, 0, 0); }
    else { armed = c; if (c) printf("armed code %d: %s\n", c, verb_text(c)); }
    rebuild_overlay();
}

static int setup(int hidden) {
    SDL_ShowCursor(SDL_DISABLE);      /* the game draws its own cursor */
    Uint32 f = SDL_WINDOW_RESIZABLE | (hidden ? SDL_WINDOW_HIDDEN : 0);
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0"); SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
    win = SDL_CreateWindow("Runaway (recompiled) - ? or H: zones, < > or PgUp/PgDn: scenes, drag/arrows: scroll, tap twice to act", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, VIEW_W, WIN_H, f);
    ren = SDL_CreateRenderer(win, -1, hidden ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!win || !ren) { printf("SDL window/renderer: %s\n", SDL_GetError()); return 1; }
    { /* font atlas -> ARGB texture, white with alpha */
        int n = FONT_CW * FONT_N * FONT_CH, i; unsigned int *p = (unsigned int *)malloc(n * 4);
        for (i = 0; i < n; i++) p[i] = ((unsigned)font_atlas[i] << 24) | 0x00FFFFFFu;
        tex_font = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, FONT_CW * FONT_N, FONT_CH);
        SDL_UpdateTexture(tex_font, NULL, p, FONT_CW * FONT_N * 4); SDL_SetTextureBlendMode(tex_font, SDL_BLENDMODE_BLEND); free(p);
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want, have; SDL_zero(want); want.freq = 16000; want.format = AUDIO_U8; want.channels = 1; want.samples = 1024;
        adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (adev) SDL_PauseAudioDevice(adev, 0);
        want.format = AUDIO_S16LSB; want.channels = 2; want.samples = 2048;
        mdev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (mdev) SDL_PauseAudioDevice(mdev, 0);
        want.channels = 1;
        sdev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (sdev) SDL_PauseAudioDevice(sdev, 0);
    }
    return alloc_textures();
}

static void save_shot(const char *path) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, VIEW_W, WIN_H, 32, SDL_PIXELFORMAT_ARGB8888);
    draw();
    SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    SDL_SaveBMP(s, path); SDL_FreeSurface(s); printf("shot %s\n", path);
}

static void drain_busy(void);
static int nodrain;
static void run_script(const char *script) {
    char *buf = STRDUP(script), *tok, *save = NULL;
    for (tok = STRTOK(buf, ";", &save); tok; tok = STRTOK(NULL, ";", &save)) {
        char cmd[32], arg[260]; int x = 0, y = 0, n;
        while (*tok == ' ') tok++;
        n = sscanf(tok, "%31s %d %d", cmd, &x, &y);
        if (n >= 1 && !strcmp(cmd, "tap")) { pointer_down(x, y); pointer_up(); }
        else if (n >= 1 && !strcmp(cmd, "down")) pointer_down(x, y);
        else if (n >= 1 && !strcmp(cmd, "move")) pointer_move(x, y);
        else if (n >= 1 && !strcmp(cmd, "up")) pointer_up();
        else if (n >= 1 && !strcmp(cmd, "click")) {        /* click SX SY VERB CAMX: a recorded click (game coordinates, the verb the original cursor showed, the camera the player saw) */
            int sx = 0, sy = 0, vb = 0, cxx = 0, c, ccx, ccy;
            if (sscanf(tok, "click %d %d %d %d", &sx, &sy, &vb, &cxx) >= 4) {
                camx = cxx; camy = 0; clamp_cam(); mpx = sx + (VIEW_W - vw) / 2; mpy = sy + BAR; ccx = sx + camx; ccy = sy + camy; c = code_at(ccx, ccy); inv_refresh();
                if (!c || vb == 0) hero_go(ccx, ccy, 0, 0); else hero_act(c, vb, ccx, ccy);
                printf("click %d,%d verb %d cam %d -> code %d%s\n", sx, sy, vb, camx, c, c ? "" : " (walk)");
            }
        }
        else if (n >= 1 && !strcmp(cmd, "dropheld")) inv_sel = 0;      /* put the item in hand back */
        else if (n >= 2 && !strcmp(cmd, "holdid")) { int r = row_of_id(x); if (r) inv_sel = r; else printf("holdid %d: not carried\n", x); }      /* take an item in hand */
        else if (n >= 1 && !strcmp(cmd, "clickuse")) {      /* clickuse SX SY CAMX ID: use the item in hand on what is under a recorded click */
            int sx = 0, sy = 0, cxx = 0, id = 0, c, r;
            if (sscanf(tok, "clickuse %d %d %d %d", &sx, &sy, &cxx, &id) >= 4) {
                camx = cxx; camy = 0; clamp_cam(); inv_refresh(); c = code_at(sx + camx, sy + camy); r = row_of_id(id);
                printf("clickuse %d,%d cam %d item %d -> code %d%s\n", sx, sy, camx, id, c, r ? "" : " (item not carried)");
                if (c && r) { inv_sel = r; clear_held_after = 1; hero_act(c, 2, sx + camx, sy + camy); } else if (!c) hero_go(sx + camx, sy + camy, 0, 0);
            }
        }
        else if (n >= 1 && !strcmp(cmd, "flags")) { int k; printf("flags:"); for (k = 0; k < 256; k++) printf("%02x", ((unsigned char *)0x9d4400)[k]); printf("\n"); }
        else if (n >= 1 && !strcmp(cmd, "invids")) { int r; inv_refresh(); printf("inv ids:"); for (r = 1; r <= ninv; r++) printf(" %d", O->inv_item_cb ? O->inv_item_cb(r) : 0); printf("\n"); }
        else if (n >= 1 && !strcmp(cmd, "credits") && O->credits_cb) { char ev[420]; int clip = -1; ev[0] = 0; subtitle[0] = 0; sub_until = 0; if (O->credits_cb(ev, sizeof ev, &clip) == -2) { busy = 1; last_step = SDL_GetTicks(); } continue; }
        else if (n >= 1 && !strcmp(cmd, "barclick")) { if (opt_open && opt_mode >= 4) opt_bar_click(x); }
        else if (!strncmp(tok, "type ", 5)) { size_t m = strlen(g_save_desc); snprintf(g_save_desc + m, sizeof g_save_desc - m, "%s", tok + 5); }
        else if (n >= 2 && !strcmp(cmd, "wait")) SDL_Delay((Uint32)x);      /* real milliseconds: lets subtitles expire */
        else if (n >= 3 && !strcmp(cmd, "mouse")) { int k; mpx = x; mpy = y; for (k = 0; k < 8; k++) draw(); }      /* pointer in window coordinates (drawing lets the icons fade) */
        else if (n >= 1 && !strcmp(cmd, "options")) { opt_open = !opt_open; inv_open = 0; }
        else if (n >= 1 && !strcmp(cmd, "hl")) { hl = !hl; rebuild_overlay(); }
        else if (n >= 1 && !strcmp(cmd, "save")) do_save();
        else if (n >= 1 && !strcmp(cmd, "load")) do_load();
        else if (n >= 1 && !strcmp(cmd, "next")) change_scene(+1);
        else if (n >= 1 && !strcmp(cmd, "prev")) change_scene(-1);
        else if (n >= 3 && !strcmp(cmd, "look")) { int c = code_at(x + camx, y + camy); if (c) hero_act(c, 1, x + camx, y + camy); }
        else if (n >= 2 && !strcmp(cmd, "sprite")) sprite_select(x);
        else if (n >= 1 && !strcmp(cmd, "states")) { st_open = 1; states_refresh(); }
        else if (n >= 1 && !strcmp(cmd, "inv")) { inv_open = 1; inv_refresh(); }
        else if (n >= 3 && !strcmp(cmd, "useid")) { int r = row_of_id(x); if (r) { inv_sel = r; activate(y, 2); inv_sel = 0; } else printf("useid %d: not carried\n", x); }      /* useid ID CODE: use a carried item on a scene object */
        else if (n >= 3 && !strcmp(cmd, "itemid")) { int r = row_of_id(x); if (r) activate_item(r, y, 0); else printf("itemid %d: not carried\n", x); }      /* itemid ID VERB */
        else if (n >= 3 && !strcmp(cmd, "combineid")) { int r1 = row_of_id(x), r2 = row_of_id(y); if (r1 && r2) activate_item(r2, 2, r1); else printf("combineid %d %d: not carried\n", x, y); }
        else if (n >= 3 && !strcmp(cmd, "item")) activate_item(x, y, 0);          /* item ROW VERB: act on an inventory item */
        else if (n >= 3 && !strcmp(cmd, "combine")) activate_item(y, 2, x);       /* combine HELDROW TARGETROW */
        else if (n >= 2 && !strcmp(cmd, "hold")) { inv_open = 1; inv_refresh(); inv_sel = x; }
        else if (n >= 2 && !strcmp(cmd, "state")) advance_state(x);
        else if (n >= 3 && !strcmp(cmd, "cam")) { camx = x; camy = y; clamp_cam(); }
        else if (n >= 3 && !strcmp(cmd, "act")) activate(x, y);      /* act CODE VERB directly, no walking */
        else if (n >= 2 && !strcmp(cmd, "nodrain")) nodrain = x;
        else if (n >= 2 && !strcmp(cmd, "walk")) { int k; for (k = 0; k < x && hwalk && !busy; k++) hero_step(); printf("hero %d,%d dir %d scale %d cam %d\n", (int)hx, (int)hy, hdir, hero_scale_at((int)hx, (int)hy), camx); continue; }
        else if (n >= 2 && !strcmp(cmd, "steps")) { int k; for (k = 0; k < x && busy; k++) busy_step(); if (getenv("RUNAWAY_DEBUG_STEPS")) printf("steps %d -> busy=%d\n", x, busy); continue; }      /* run only x frames of the running script */
        else if (sscanf(tok, "shot %259s", arg) == 1) save_shot(arg);
        if (!nodrain) { drain_walk(); drain_busy(); }
    }
    free(buf);
}
static void drain_busy(void) { int n = 0; while (busy && n++ < 80000) busy_step(); }

static void to_logical(float nx, float ny, int *x, int *y) {
    int ww, wh; float lx, ly; SDL_GetWindowSize(win, &ww, &wh);
    SDL_RenderWindowToLogical(ren, (int)(nx * ww), (int)(ny * wh), &lx, &ly);
    *x = (int)lx; *y = (int)ly;
}

static void push_motion(int x, int y) { SDL_Event e; SDL_zero(e); e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y; e.motion.which = 0; SDL_PushEvent(&e); }
static void push_button(int b, int down, int x, int y) { SDL_Event e; SDL_zero(e); e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; e.button.button = (Uint8)b; e.button.x = x; e.button.y = y; e.button.which = 0; e.button.state = down ? SDL_PRESSED : SDL_RELEASED; e.button.clicks = 1; SDL_PushEvent(&e); }
static unsigned pz_at[16], pz_dur[16]; static int pz_n;      /* periods in which the recorded original was paused (its window lost the focus: the game stops its clock) */
static int in_pause(unsigned el) { int i; for (i = 0; i < pz_n; i++) if (el >= pz_at[i] && el < pz_at[i] + pz_dur[i]) return 1; return 0; }
static void pz_load(const char *path) {
    char pp[700]; FILE *fp; unsigned a, d; snprintf(pp, sizeof pp, "%s.pauses", path); fp = fopen(pp, "r"); if (!fp) return;
    while (pz_n < 16 && fscanf(fp, "%u %u", &a, &d) == 2) { pz_at[pz_n] = a; pz_dur[pz_n] = d; pz_n++; }
    fclose(fp);
}
static int tl_load(const char *path) {
    FILE *fp = fopen(path, "r"); unsigned ms; int x, y, l, r, cap = 0;
    if (!fp) return 0;
    while (fscanf(fp, "%u %d %d %d %d", &ms, &x, &y, &l, &r) == 5) {
        if (tl_n >= cap) { cap = cap ? cap * 2 : 4096; tl = realloc(tl, (size_t)cap * sizeof *tl); }
        tl[tl_n].ms = ms; tl[tl_n].x = (short)x; tl[tl_n].y = (short)y; tl[tl_n].l = (unsigned char)l; tl[tl_n].r = (unsigned char)r; tl_n++;
    }
    fclose(fp); pz_load(path); return tl_n;
}
static void tl_pump(void) {      /* inject the recorded pointer at its recorded time */
    unsigned el = SDL_GetTicks() - tl_t0;
    while (tl_i < tl_n && tl[tl_i].ms <= el) {
        if (in_pause(tl[tl_i].ms)) { tl_i++; continue; }
        if (tl[tl_i].x != tl_x || tl[tl_i].y != tl_y) { tl_x = tl[tl_i].x; tl_y = tl[tl_i].y; push_motion(tl_x, tl_y); }
        if (tl[tl_i].l != tl_l) { tl_l = tl[tl_i].l; push_button(SDL_BUTTON_LEFT, tl_l, tl_x, tl_y); }
        if (tl[tl_i].r != tl_r) { tl_r = tl[tl_i].r; push_button(SDL_BUTTON_RIGHT, tl_r, tl_x, tl_y); }
        tl_i++;
    }
}
static void json_text(FILE *fo, const char *s) { fputc('"', fo); while (s && *s) { unsigned char ch = (unsigned char)*s++; if (ch == '"' || ch == 92) fprintf(fo, "\\%c", ch); else if (ch < 32 || ch > 126) fprintf(fo, "\\u%04x", ch); else fputc(ch, fo); } fputc('"', fo); }
static void slog_tick(void) {      /* one line per 40 ms, the fields of the original recording */
    unsigned el = SDL_GetTicks() - tl_t0; int room = 0, k, held = 0; char fl[520];
    if (!slog || el < slog_next) return;
    slog_next += 40; fl[0] = 0; inv_refresh();      /* the list the game holds now, not the one of the last event */ if (O->room_flags_cb) O->room_flags_cb(&room, fl);
    if (inv_sel && inv_sel <= ninv && O->inv_item_cb) held = O->inv_item_cb(inv_sel);
    fprintf(slog, "{\"t\":%.3f,\"mx\":%d,\"my\":%d,\"l\":%s,\"r\":%s,\"room\":%d,\"hero\":{\"x\":%d,\"y\":%d,\"heading\":%d,\"frame\":%d,\"scale\":%d},\"cam\":[%d,%d],\"cursor\":%d,\"held\":%d,\"inv\":[", el / 1000.0, mpx, mpy, tl_l ? "true" : "false", tl_r ? "true" : "false", room, (int)hx, (int)hy, hdir, hfr, hero_on ? hero_scale_at((int)hx, (int)hy) : 0, camx, camy, cursor_idx(), held);
    for (k = 1; k <= ninv && O->inv_item_cb; k++) fprintf(slog, "%s%d", k > 1 ? "," : "", O->inv_item_cb(k));
    fprintf(slog, "],\"gtf\":%d,\"busy\":%d,\"inv_open\":%d,\"opt_open\":%d,\"scene\":", gt_frames(), busy, inv_open, opt_open); json_text(slog, S.title);
    fprintf(slog, ",\"sub\":"); json_text(slog, (SDL_GetTicks() < sub_until) ? subtitle : "");
    fprintf(slog, ",\"flags\":\"%s\"}\n", fl);
}
static void cap_tick(void) {      /* the screen as a 5 fps video: what the player sees, compared with the recording of the original */
    unsigned el = SDL_GetTicks() - tl_t0;
    if (!capp && !flog) return;
    if (!capbuf) capbuf = (unsigned char *)malloc(1024 * 768 * 4);
    if (el >= cap_next) {
        SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, capbuf, 1024 * 4);
        while (cap_next <= el) {
            if (capp) fwrite(capbuf, 1, 1024 * 768 * 4, capp);
            if (flog) {      /* the picture as 256x192 grey, for the live comparison with the original */
                static unsigned char g[256 * 192]; int x, y, i, j;
                for (y = 0; y < 192; y++) for (x = 0; x < 256; x++) { int s = 0; for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) { const unsigned char *q = capbuf + ((y * 4 + j) * 1024 + x * 4 + i) * 4; s += (q[0] * 29 + q[1] * 150 + q[2] * 77) >> 8; } g[y * 256 + x] = (unsigned char)(s / 16); }
                fwrite(g, 1, sizeof g, flog); fflush(flog);
            }
            cap_next += 200;
        }
    }
}
int fe_run(const fe_options *opt) {
    int running = 1; SDL_Event e; fe_scene first;
    opt_cfg_load(); O = opt; hl = opt->highlight; hover_mode = opt->hover_mode; dbg = getenv("RUNAWAY_DEBUG") != NULL;
    memset(&first, 0, sizeof first);
    if (opt->scene_cb(0, &first) != 0) { printf("cannot load first scene\n"); return 1; }
    S = first; load_names(S.names_tsv);
    if (setup(opt->script != NULL)) return 1;
    hero_reset(); clamp_cam(); rebuild_overlay(); sprites_load(); states_refresh(); music_set(S.music_path, S.music_off, S.music_len);
    if (opt->start_cb) {
        char ev[420]; int clip = -1; ev[0] = 0;
        if (opt->start_cb(ev, sizeof ev, &clip) == -2) { busy = 1; last_step = SDL_GetTicks(); snprintf(busy_label, sizeof busy_label, "NEW GAME"); }
    }
    if (opt->script) { run_script(opt->script); return 0; }
    if (opt->iso || opt->timeline) iso_mode = 1;
    fastmode = opt->fast || opt->ffwd != 0; vclock = 0;
    tl_t0 = SDL_GetTicks(); tl_until = opt->until_ms;
    last_step = tl_t0 + START_DELAY_MS;      /* game time starts here; the original needed about half a second more than the port to set the new game up before its first frame (fitted on the subtitle onsets of the recording) */
    if (opt->timeline && !tl_load(opt->timeline)) printf("cannot read the timeline %s\n", opt->timeline);
    if (opt->statelog) slog = fopen(opt->statelog, "w");
    if (opt->framelog) flog = fopen(opt->framelog, "wb");
    if (opt->capture) { char cmd[600]; snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s 1024x768 -r 5 -i - -c:v libx264 -preset veryfast -crf 20 -pix_fmt yuv420p \"%s\"", opt->capture); capp = POPEN(cmd, "wb"); }
    while (running) {
        if (quit_flag) running = 0;
        if (tl_until && SDL_GetTicks() - tl_t0 >= tl_until) running = 0;
        if (fastmode && opt->ffwd && vclock >= opt->ffwd) {      /* --ffwd: the game has run its first seconds on the virtual clock; from here on in real time, drawn, recorded */
            fastmode = 0; tick_off = vclock - (SDL_GetTicks)(); cap_next = (vclock + 199) / 200 * 200;
            if (adev) SDL_ClearQueuedAudio(adev); if (mdev) SDL_ClearQueuedAudio(mdev); if (sdev) SDL_ClearQueuedAudio(sdev);
            printf("fast-forward done at %u ms, real time from here%c", (unsigned)vclock, 10);
        }
        tl_pump();
        { static int acq_opened; if (g_acq_on && !inv_open) { inv_open = 1; opt_open = 0; acq_opened = 1; inv_refresh(); } else if (!g_acq_on && acq_opened) { inv_open = 0; acq_opened = 0; } }      /* the item-taken screen is the inventory screen, shown by the game itself while it runs */
        while (SDL_PollEvent(&e)) {
            int x, y;
            switch (e.type) {
            case SDL_QUIT: running = 0; break;
            case SDL_TEXTINPUT:
                if (opt_open && opt_mode == 4) { const unsigned char *u = (const unsigned char *)e.text.text; size_t n = strlen(g_save_desc);
                    while (*u && n < 60) { unsigned c = *u++; if (c >= 0xC0 && *u >= 0x80) { c = ((c & 31) << 6) | (*u++ & 63); } else if (c >= 0x80) continue; if (c >= 32 && c < 256) g_save_desc[n++] = (char)c; }
                    g_save_desc[n] = 0; }
                break;
            case SDL_KEYDOWN:
                if (opt_open && opt_mode == 4 && e.key.keysym.sym != SDLK_ESCAPE && e.key.keysym.sym != SDLK_BACKSPACE && e.key.keysym.sym != SDLK_RETURN) break;      /* typing: no shortcuts */
                switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: if (opt_open && opt_mode) { if (opt_mode == 4) text_stop(); opt_mode = opt_mode == 4 ? 2 : opt_mode == 5 ? 3 : 0; } else running = 0; break;
                case SDLK_BACKSPACE: if (opt_open && opt_mode == 4) { size_t n = strlen(g_save_desc); if (n) g_save_desc[n - 1] = 0; } break;
                case SDLK_RETURN: if (opt_open && opt_mode == 4) { text_stop(); do_save_slot(opt_target); } break;
                case SDLK_F1: dbg = !dbg; break;
                case SDLK_h: hl = !hl; rebuild_overlay(); break;
                case SDLK_F5: do_save(); break;
                case SDLK_F9: do_load(); break;
                case SDLK_m: mute = !mute; if (mdev) SDL_ClearQueuedAudio(mdev); printf("music %s\n", mute ? "off" : "on"); break;
                case SDLK_s: sprite_select(sp_sel + ((e.key.keysym.mod & KMOD_SHIFT) ? -1 : 1)); break;
                case SDLK_PAGEDOWN: change_scene(+1); break;
                case SDLK_PAGEUP: change_scene(-1); break;
                case SDLK_RIGHT: camx += 64; clamp_cam(); break;
                case SDLK_LEFT: camx -= 64; clamp_cam(); break;
                case SDLK_DOWN: camy += 64; clamp_cam(); break;
                case SDLK_UP: camy -= 64; clamp_cam(); break;
                case SDLK_f: SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP); break;
                }
                break;
            case SDL_MOUSEWHEEL: if (opt_open && opt_mode >= 1 && opt_mode <= 3) { opt_scroll -= e.wheel.y; list_clamp(); break; } camx -= e.wheel.x * 64; camy -= e.wheel.y * 64; clamp_cam(); break;
            case SDL_MOUSEBUTTONDOWN: if (e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) { x = e.button.x; y = e.button.y; if (map_ptr(&x, &y, 1)) pointer_down(x, y); }
                else if (e.button.button == SDL_BUTTON_RIGHT && iso_mode) { if (busy) { if (fe_speech_busy()) speech_skip(); } else if (!opt_open) { x = e.button.x; y = e.button.y; if (map_ptr(&x, &y, 0)) iso_right_click(x, y); } }
                break;
            case SDL_MOUSEMOTION: if (e.motion.which != SDL_TOUCH_MOUSEID) { x = e.motion.x; y = e.motion.y; if (map_ptr(&x, &y, 0)) pointer_move(x, y); } break;
            case SDL_MOUSEBUTTONUP: if (e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) pointer_up(); break;
            case SDL_FINGERDOWN: to_logical(e.tfinger.x, e.tfinger.y, &x, &y); if (map_ptr(&x, &y, 1)) pointer_down(x, y); break;
            case SDL_FINGERMOTION: to_logical(e.tfinger.x, e.tfinger.y, &x, &y); if (map_ptr(&x, &y, 0)) pointer_move(x, y); break;
            case SDL_FINGERUP: pointer_up(); break;
            }
        }
        if (pressed && !panning && !longfired && SDL_GetTicks() - down_ms > 600) {      /* hold = LOOK verb */
            int c = code_at(cx, cy); longfired = 1;
            if (c) hero_act(c, 1, cx, cy);
        }
        {   /* one game tick per 10 ms of real time; the hero moves every 5 ticks (DAT_00a8595c, 50 ms) */
            static int hero_div; Uint32 now = SDL_GetTicks(); int nt = 0;
            if ((!busy && !hwalk && !fe_speech_busy() && !g_anim_room) || in_pause(now - tl_t0)) { last_step = now; hero_div = 0; }
            else if (getenv("TRACE_TICK") && (int)(now - last_step) > 500) { static int q; if (q++ < 10) printf("tick lag %d ms, busy %d gtf %d%c", (int)(now - last_step), busy, gt_frames(), 10); }
            if (busy || hwalk || fe_speech_busy() || g_anim_room) while ((int)(now - last_step) >= TICK_MS && nt++ < 40) { last_step += TICK_MS; if (busy) busy_step(); else { if (fe_speech_busy()) sq_frame(); if (O->mouth_cb) O->mouth_cb(); } if (hwalk && ++hero_div >= 6) { hero_div = 0; hero_step(); } g_hero_walking = hwalk || g_hero_place[0]; if (!busy && !hwalk && !fe_speech_busy() && !g_anim_room) break; }
        }
        music_pump();
        if (fastmode) { vclock += 10; slog_tick(); continue; }
        draw(); cap_tick(); SDL_RenderPresent(ren); slog_tick();
    }
    if (slog) fclose(slog);
    if (flog) fclose(flog);
    if (capp) PCLOSE(capp);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
