/* The touch layer (docs/design-tactile.md), included at the end of native_hand.c.  Off unless RUNAWAY_TOUCH is set: 1 = a touch screen (the Deck: a
   finger arrives as mouse messages), 2 = the same on a PC, where the mouse plays the finger (no hovering without the button, the finger is drawn).

   In a scene, the game never gets the raw press: a short touch becomes "move there, let the game look, click"; a hold on an object shows one label per
   action it allows, and releasing on a label does that action; releasing elsewhere does nothing.  A button at the bottom left opens and closes the bag;
   in it, the same two gestures, and an item can be dragged: onto another item, or out of the grid (the bag closes) onto something in the scene.
   Menus, videos and puzzles get the mouse messages as they are. */

#define T_HOLD_MS 220
#define T_SLOP 28          /* pixels a finger may wander and still be holding still */
#define T_NEAR 40          /* a finger is blunt: how far from an object it still catches it (holding, exploring) */
#define T_NEAR_TAP 22      /* the same for a short touch, smaller so that walking next to things stays possible */
#define T_DRAG 24          /* in the bag, going this far carries the item */
#define T_BTN_X 44         /* the bag button */
#define T_BTN_Y 640
#define T_BTN_R 30
#define T_EYE_X (t_crop_on ? 900 : 980)        /* the eye, in the black band at the top (when the picture is cut at the top: inside it, with the options beside it) */
#define T_OPT_X 980
#define T_BAG_X 820        /* the bag, in the band at the top (when the picture is cut at the top, the game's own bar with the bag is gone) */
#define T_TOP_Y (t_crop_on ? 118 : 44)
#define T_LEAVE 150        /* going further than this from the object (and not on a label) drops its labels */

int __stdcall FUN_004075c0();
unsigned __stdcall GetTickCount(void);

static int t_fake, t_mode = -1, t_inject, t_labels, t_down, t_x, t_y, t_x0, t_y0, t_travel, t_zone, t_ax, t_ay, t_n, t_hot = -1, t_verb[2], t_box[2][4], t_redraw;
static int t_press_x, t_press_y, t_press_n, t_press_seen;      /* the last press, for the yes/no question */
static unsigned t_asking_at;      /* when the yes/no question was last waiting */
static int t_hovering;      /* PC test: the mouse is over the scene without its button */
static int t_arrow;      /* a pointer is hovering (mouse, trackpad): the game's arrow is wanted */
static unsigned t_t0, t_scene_at, t_tap_at; static int t_tap_zone;
static char t_text[2][100];
enum { K_SCENE, K_BUTTON, K_BAG, K_DRAG };      /* what the finger on the screen is doing */
static int t_kind, t_item, t_picking, t_pending, t_drop_x, t_drop_y, t_closing, t_icon[4];
static unsigned t_bag_at, t_pick_at;
static struct { int step, x, y, verb, zone, dbl, tries, bag; unsigned at; } t_click;      /* a click being fed to the game */

static unsigned (__stdcall *t_env)(const char*, char*, unsigned);

void* freopen(const char*, const char*, void*); int setvbuf(void*, char*, int, unsigned); void* __cdecl __acrt_iob_func(unsigned);
static int t_wine;
static void t_init(void) {
    char v[8]; void* k = LoadLibraryA("kernel32.dll");
    t_env = (unsigned (__stdcall *)(const char*, char*, unsigned))GetProcAddress(k, "GetEnvironmentVariableA");
    { unsigned (__stdcall *ga)(const char*) = (unsigned (__stdcall *)(const char*))GetProcAddress(k, "GetFileAttributesA"); if (ga && ga("snd.log.on") != 0xffffffff) { freopen("snd.log", "w", __acrt_iob_func(1)); setvbuf(__acrt_iob_func(1), 0, 4, 0); } }      /* a file snd.log.on in the game folder: messages and sound log go to snd.log (diagnosis on the Deck) */
    { char lp[260]; if (t_env("RUNAWAY_LOG", lp, sizeof lp)) { freopen(lp, "w", __acrt_iob_func(1)); setvbuf(__acrt_iob_func(1), 0, 4, 0); } }      /* the Deck shows no console: the messages go to a file */
    { void* nt = LoadLibraryA("ntdll.dll"); t_wine = nt && GetProcAddress(nt, "wine_get_version") != 0; }      /* under Wine/Proton: the Deck, a finger and nothing else */
    t_mode = t_env("RUNAWAY_TOUCH", v, sizeof v) ? v[0] - '0' : t_wine ? 1 : 0;
    t_fake = t_env("RUNAWAY_TOUCH_FAKE", v, sizeof v) ? v[0] - '0' : 0;      /* test only: 1 = pretend a puzzle is on, 2 = pretend a video is */
    if (t_mode) printf("touch layer on, mode %d fake %d\n", t_mode, t_fake);
}

static int t_zone_at(int x, int y) {      /* the object under a screen point, as the game finds it (FUN_00433ba0) */
    unsigned char* map = *(unsigned char**)0xa85968; int w = *(unsigned short*)0x7fe616;
    if (!map || y < 0x54 || y > 0x2ab || x < 0 || x > 1023) return 0;
    return ((unsigned char*)0xac5e20)[map[x + *(short*)0x691134 + (*(short*)0x809c34 - 0x54 + y) * w]];
}
/* moves a point that is on nothing to the nearest object within reach */
static int t_area(int id, int cx, int cy) {      /* how big an object looks around a point: samples of it in a 160 x 160 window */
    int n = 0, x, y; for (y = cy - 80; y <= cy + 80; y += 4) for (x = cx - 80; x <= cx + 80; x += 4) if (t_zone_at(x, y) == id) n++;
    return n;
}
/* a finger is blunt: a small object lying on or against a big one (a spool between two boots) is what it was after, so within reach the smaller one wins */
static void t_prefer_small(int* px, int* py, int reach) {
    int z0 = t_zone_at(*px, *py), r, a, b, x, y, best = 0, bx = 0, by = 0, ba = 0, seen[8], ns = 0, k;
    if (!z0) return;
    a = t_area(z0, *px, *py);
    for (y = *py - reach; y <= *py + reach; y += 4) for (x = *px - reach; x <= *px + reach; x += 4) {
        if ((x - *px) * (x - *px) + (y - *py) * (y - *py) > reach * reach) continue;
        r = t_zone_at(x, y); if (!r || r == z0) continue;
        for (k = 0; k < ns && seen[k] != r; k++) ;
        if (k < ns) { if (r == best) { if ((x - *px) * (x - *px) + (y - *py) * (y - *py) < (bx - *px) * (bx - *px) + (by - *py) * (by - *py)) { bx = x; by = y; } } continue; }
        if (ns < 8) seen[ns++] = r;
        b = t_area(r, x, y);
        if (b * 3 < a && (!best || b < ba)) { best = r; bx = x; by = y; ba = b; }
    }
    if (best) { *px = bx; *py = by; }
}
static void t_snap(int* px, int* py, int reach) {
    static const signed char dir[16][2] = { {16,0}, {0,16}, {-16,0}, {0,-16}, {11,11}, {-11,11}, {-11,-11}, {11,-11},
                                            {15,6}, {6,15}, {-6,15}, {-15,6}, {-15,-6}, {-6,-15}, {6,-15}, {15,-6} };
    int r, i, x, y;
    if (t_zone_at(*px, *py)) { t_prefer_small(px, py, reach * 3 / 4); return; }
    for (r = 4; r <= reach; r += 4)
        for (i = 0; i < 16; i++) {
            x = *px + dir[i][0] * r / 16; y = *py + dir[i][1] * r / 16;
            if (t_zone_at(x, y)) { *px = x; *py = y; return; }
        }
}
static int t_held(void) { return *(unsigned char*)0x951598; }
static unsigned t_menu_at, t_puzzle_at, t_video_at, t_video_shown; static int t_video_skippable, t_skip_now;      /* the logo videos at the start are not skippable in the original: our PASSER button skips them */
static int t_video_on(void) { return t_mode > 0 && (t_fake == 2 || GetTickCount() - t_video_at < 300); }
static unsigned t_safe_at; static int t_hold, t_hold_phase, t_hold_first, t_hold_rel, t_hold_x, t_hold_y; static unsigned t_hold_next, t_hold_cl;
int touch_safe(void) { t_safe_at = GetTickCount(); return 0; }      /* the safe's dial is on */
int touch_puzzle(void) { t_puzzle_at = GetTickCount(); return 0; }      /* the digicode, the safe or the music keys are on */
static int t_puzzle_on(void) { return t_mode > 0 && (t_fake == 1 || t_fake == 3 || GetTickCount() - t_puzzle_at < 500); }
int touch_menu(void) { t_menu_at = GetTickCount(); return 0; }      /* the options screen is on: no buttons of ours */
static int t_in_bag(void) { return GetTickCount() - t_menu_at > 400 && GetTickCount() - t_bag_at < 400 && (int)(t_bag_at - t_scene_at) >= 0; }
static int t_scene_on(void) { return !t_in_bag() && !t_video_on() && !t_puzzle_on() && GetTickCount() - t_menu_at > 400 && GetTickCount() - t_scene_at < 400; }
static int t_in_scene(int y) { return t_scene_on() && *(char*)0xa85980 && y >= 0x54 && y <= 0x2ab; }
static int t_button_on(void) { return t_mode > 0 && (t_in_bag() || (t_scene_on() && *(char*)0xa85980)); }

/* ---- the scaled screen (RUNAWAY_SCREEN=1280x800, the Deck): the real screen is that size; the game keeps drawing 1024x768 on surfaces of its own, which are
   stretched onto the screen.  In a scene the black band at the top (84 rows, empty) is cut, so that the picture fills the height. ---- */
#define T_CUT 84
static int t_sw, t_sh, t_scale, t_crop_on, *t_real, *t_back_s;
static int t_hidden(void) { static int h = -1; char v[4]; if (h < 0) { if (t_mode < 0) t_init(); h = t_env("RUNAWAY_HIDDEN", v, sizeof v) && v[0] != '0'; } return h; }
static int t_scale_on(void) {
    static int done; char v[24]; int i, w = 0, h = 0;
    if (t_mode < 0) t_init();
    if (!done) {
        done = 1;
        v[0] = 0;
        if (t_mode > 0 && !t_env("RUNAWAY_SCREEN", v, sizeof v)) {      /* nothing asked: on the Deck, the screen as it is */
            v[0] = 0;
            if (t_wine) {
                int (__stdcall *gsm)(int) = (int (__stdcall *)(int))GetProcAddress(LoadLibraryA("user32.dll"), "GetSystemMetrics");
                if (gsm) { int sw = gsm(0), sh = gsm(1); if (sw >= 640 && sh >= 480) sprintf(v, "%dx%d", sw, sh); }
            }
        }
        if (t_hidden() && !v[0] && !t_env("RUNAWAY_SCREEN", v, sizeof v)) strcpy(v, "1024x768");      /* tests: the pictures stay in memory */
        if ((t_mode > 0 || t_hidden()) && v[0] && v[0] != '0') {
            for (i = 0; v[i] >= '0' && v[i] <= '9'; i++) w = w * 10 + v[i] - '0';
            if (v[i] == 'x') for (i++; v[i] >= '0' && v[i] <= '9'; i++) h = h * 10 + v[i] - '0';
            if (w >= 640 && h >= 480) { t_sw = w; t_sh = h; t_scale = 1; printf("touch: screen %dx%d\n", w, h); }
        }
    }
    return t_scale == 1;
}
static int t_want_crop(void) { return t_scale == 1 && GetTickCount() - t_scene_at < 1500 && !t_in_bag() && !t_video_on() && !t_puzzle_on() && GetTickCount() - t_menu_at > 400; }
static void t_view(int crop, int* v) {      /* what part of the game's picture goes where on the screen: source x, y, w, h, then destination x, y, w, h */
    int sw = 1024, sh = crop ? 768 - T_CUT : 768, dw, dh;
    if (t_sw * sh <= t_sh * sw) { dw = t_sw; dh = t_sw * sh / sw; } else { dh = t_sh; dw = t_sh * sw / sh; }
    v[0] = 0; v[1] = crop ? T_CUT : 0; v[2] = sw; v[3] = sh; v[4] = (t_sw - dw) / 2; v[5] = (t_sh - dh) / 2; v[6] = dw; v[7] = dh;
}
static void t_dump_real(int* surf) {      /* test only: a file "dump.now" in the game folder makes the next picture on the real screen go to screen.raw (w, h, bits, rows) */
    unsigned d[31]; void* f; int hr, y, w = t_sw, h = t_sh, bits; unsigned char* q;
    memset(d, 0, sizeof d); d[0] = 0x7c;
    hr = (**(code**)(*surf + 0x64))(surf, 0, d, 1, 0);
    if (hr) { printf("touch: dump: lock failed %08x\n", hr); DeleteFileA("dump.now"); return; }
    bits = d[21]; q = (unsigned char*)d[9];
    if ((f = (void*)fopen("screen.raw", "wb")) != 0) { fwrite(&w, 4, 1, f); fwrite(&h, 4, 1, f); fwrite(&bits, 4, 1, f); for (y = 0; y < h; y++) fwrite(q + y * d[4], bits / 8, w, f); fclose(f); printf("touch: dump written %dx%d %d bits pitch %u\n", w, h, bits, d[4]); }
    (**(code**)(*surf + 0x80))(surf, 0);
    DeleteFileA("dump.now");
}
static void t_present(void) {      /* the game's front surface (ours, in memory) onto the real screen */
    static int lastcrop = -1; int v[8], rs[4], rd[4], hr; int* front = (int*)DAT_007a3d44;
    if (t_scale != 1 || !front || (!t_real && !t_hidden())) return;
    t_crop_on = t_want_crop(); t_view(t_crop_on, v);
    rs[0] = v[0]; rs[1] = v[1]; rs[2] = v[0] + v[2]; rs[3] = v[1] + v[3]; rd[0] = v[4]; rd[1] = v[5]; rd[2] = v[4] + v[6]; rd[3] = v[5] + v[7];
    if (t_hidden()) { void* ff = (void*)fopen("dump.now", "rb"); if (ff) { fclose(ff); t_dump_real(front); } return; }      /* tests: the picture that would be shown */
    if (t_crop_on != lastcrop) { unsigned fx[25]; memset(fx, 0, sizeof fx); fx[0] = 100; (**(code**)(*t_real + 0x14))(t_real, 0, 0, 0, 0x01000400, fx); lastcrop = t_crop_on; }
    hr = (**(code**)(*t_real + 0x14))(t_real, rd, front, rs, 0x01000000, 0);      /* Blt, wait */
    if (hr == (int)0x887601c2) (**(code**)(*t_real + 0x6c))(t_real);      /* surface lost: restore */
    { static unsigned n; if (++n % 120 == 0) { void* ff = (void*)fopen("dump.now", "rb"); if (ff) { fclose(ff); t_dump_real(t_real); } } }
}
int touch_flip(void) {      /* the game's "show the back buffer"; on the scaled screen the front surface cannot flip: copy, then stretch onto the screen */
    int* front = (int*)DAT_007a3d44; int* back = (int*)DAT_0074f498; int hr;
    if (t_scale != 1) return (**(code**)(*front + 0x2c))(front, 0, 1);
    hr = (**(code**)(*front + 0x14))(front, 0, back, 0, 0x01000000, 0);
    t_present(); return hr;
}
int touch_coop(int flags) {
    int* dd = (int*)DAT_0074fd00;
    if (t_hidden()) return (**(code**)(*dd + 0x50))(dd, 0, 8);      /* DDSCL_NORMAL */
    return (**(code**)(*dd + 0x50))(dd, DAT_007fe610, flags);
}
int touch_show(void) { if (!t_hidden()) ShowWindow(DAT_007fe610, 3); return 0; }
int touch_setmode(int bits) {
    int* dd = (int*)DAT_0074fd00; int hr;
    if (t_hidden()) return 0;
    if (t_scale_on()) {
        hr = (**(code**)(*dd + 0x54))(dd, t_sw, t_sh, bits, 0, 0);
        if (hr == 0) return 0;
        printf("touch: screen mode %dx%d refused (%08x), back to 1024x768\n", t_sw, t_sh, hr); t_scale = 0;
    }
    return (**(code**)(*dd + 0x54))(dd, 0x400, 0x300, bits, 0, 0);
}
int touch_create_front(void) {      /* the game's front surface: a copy in memory, when the screen is scaled */
    int* dd = (int*)DAT_0074fd00; unsigned d[31]; int hr;
    if (!t_scale_on()) return (**(code**)(*dd + 0x18))(dd, (void*)0xa27f00, (void*)&DAT_007a3d44, 0);
    memset(d, 0, sizeof d); d[0] = 0x7c; d[1] = 1; d[26] = 0x200;      /* the real screen: a plain primary surface */
    hr = (t_real || t_hidden()) ? 0 : (**(code**)(*dd + 0x18))(dd, d, &t_real, 0);
    if (hr) { printf("touch: no screen surface %08x\n", hr); return hr; }
    memset(d, 0, sizeof d); d[0] = 0x7c; d[1] = 7; d[2] = 768; d[3] = 1024; d[26] = 0x840;      /* offscreen, in memory, 1024x768 */
    hr = (**(code**)(*dd + 0x18))(dd, d, (void*)&DAT_007a3d44, 0);
    if (hr) return hr;
    return (**(code**)(*dd + 0x18))(dd, d, &t_back_s, 0);
}
int touch_probe_front(void) {      /* the game tries a screen surface to learn the pixel format: hidden, one in memory answers */
    int* dd = (int*)DAT_0074fd00;
    if (t_hidden()) return touch_create_front();
    return (**(code**)(*dd + 0x18))(dd, (void*)0xa27f00, (void*)&DAT_007a3d44, 0);
}
int touch_attached(void* caps) {
    int* front = (int*)DAT_007a3d44;
    if (t_scale != 1) return (**(code**)(*front + 0x30))(front, caps, (void*)&DAT_0074f498);
    *(int**)&DAT_0074f498 = t_back_s; return 0;
}
int touch_map(unsigned msg, int lp) {      /* a mouse position on the real screen -> the game's own 1024x768 */
    int v[8], x = (short)lp, y = (short)(lp >> 16);
    if (t_scale != 1 || t_inject || msg < 0x200 || msg > 0x209) return lp;
    t_view(t_crop_on, v);
    x = v[0] + (x - v[4]) * v[2] / v[6]; y = v[1] + (y - v[5]) * v[3] / v[7];
    if (x < 0) x = 0; if (x > 1023) x = 1023; if (y < v[1]) y = v[1]; if (y > 767) y = 767;
    return (y << 16) | (x & 0xffff);
}
int touch_unmap(int* px, int* py) {      /* and back, for the pointer the game moves itself */
    int v[8];
    if (t_scale != 1) return 0;
    t_view(t_crop_on, v);
    *px = v[4] + (*px - v[0]) * v[6] / v[2]; *py = v[5] + (*py - v[1]) * v[7] / v[3];
    return 1;
}
static int t_eye;      /* the eye is lit: every object and exit shows */
static int t_eye_n, t_eye_pt[40][4];      /* x, y, 1 = exit, zone */
static int t_btn;      /* the button being pressed: 1 bag, 2 eye, 3 options, 4 the hint notebook */
#include "../carnet/carnet.h"
static void* n_hwnd; static int n_shown(void); static int T_NOTE_x(void); static int n_may_open(void); static Carnet* n_host(void); static void n_open(void);
static int t_on_circle(int x, int y, int cx, int cy, int reach) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= reach * reach; }
static int t_on_button(int x, int y, int reach) {      /* which button is at this point (0: none) */
    if (t_on_circle(x, y, T_NOTE_x(), T_TOP_Y, reach) && n_shown()) return 4;
    if (t_scene_on() && t_on_circle(x, y, T_EYE_X, T_TOP_Y, reach)) return 2;
    if (t_crop_on && t_scene_on() && *(char*)0xa85980 && t_on_circle(x, y, T_BAG_X, T_TOP_Y, reach)) return 1;      /* the bag */
    if (t_crop_on && t_scene_on() && t_on_circle(x, y, T_OPT_X, T_TOP_Y, reach)) return 3;      /* the game's own top bar is cut off: the options are ours then */      /* (the game's own bar at the top has the bag and the options) */
    return 0;
}
static void t_look(void) {      /* where the objects and the exits are: the middle of each zone of the map */
    static int sx[256], sy[256], n[256]; int x, y, z, k, best;
    memset(sx, 0, sizeof sx); memset(sy, 0, sizeof sy); memset(n, 0, sizeof n);
    for (y = 0x58; y < 0x2ab; y += 6) for (x = 4; x < 1024; x += 6) { z = t_zone_at(x, y); if (z) { sx[z] += x; sy[z] += y; n[z]++; } }
    t_eye_n = 0;
    for (z = 1; z < 256 && t_eye_n < 40; z++) {
        int cx, cy, d;
        if (n[z] < 3 || !((unsigned char*)0xa69100)[z]) continue;
        cx = sx[z] / n[z]; cy = sy[z] / n[z]; best = 1 << 30;
        for (y = 0x58; y < 0x2ab; y += 6) for (x = 4; x < 1024; x += 6) if (t_zone_at(x, y) == z) {      /* a point that really is on the object, nearest its middle */
            d = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d < best) { best = d; t_eye_pt[t_eye_n][0] = x; t_eye_pt[t_eye_n][1] = y; }
        }
        k = ((unsigned char*)0xa69100)[z]; t_eye_pt[t_eye_n][2] = k >= 4; t_eye_pt[t_eye_n][3] = z; t_eye_n++;
    }
}
static int t_item_at(int x, int y) {      /* the bag item under a screen point (FUN_00411850) */
    unsigned char* map = *(unsigned char**)0xa85968;
    if (!map || y < 0x54 || y > 0x2ab || x < 0 || x > 1023) return 0;
    return ((unsigned char*)0x809c40)[map[x + (y - 0x54) * 0x400]];
}
/* where the bag draws its grid, by number of items (table at 0x5a6530: columns, left, top) */
static void t_grid(int* r) {
    int n = *(unsigned char*)0x9dcd6a; unsigned short* g = (unsigned short*)(0x5a6530 + n * 6); int cols = g[0] ? g[0] : 1;
    r[0] = g[1] - 8; r[1] = g[2] + 76; r[2] = r[0] + 96 * cols; r[3] = r[1] + 96 * ((n + cols - 1) / cols);
}
static void t_slot(int item, int* x, int* y) {
    int n = *(unsigned char*)0x9dcd6a, i; unsigned short* g = (unsigned short*)(0x5a6530 + n * 6); int cols = g[0] ? g[0] : 1;
    for (i = 0; i < n; i++) if (((unsigned char*)0x809c40)[1 + i] == item) { *x = g[1] + 40 + 96 * (i % cols); *y = g[2] + 124 + 96 * (i / cols); return; }
}

/* a puzzle looks at what is under the pointer only every tenth tick (100 ms): a finger moves and presses at once, and the press took the key it had
   left.  Asking for a look now makes the puzzle's loop do it before it reads the click. */
static void t_look_now(void) { *(unsigned char*)0xa85979 = 2; }
static void t_send(unsigned msg, unsigned wp, int x, int y) {
    t_inject++; FUN_004075c0(*(void**)0x7fe610, msg, wp, (y << 16) | (x & 0xffff)); t_inject--;
}

static void t_point(int x, int y) { t_snap(&x, &y, T_NEAR); t_send(0x200, 0, x, y); }      /* the game looks at what the finger is near */
static void t_start_click(int x, int y, int verb, int dbl) {
    t_click.step = 1; t_click.x = x; t_click.y = y; t_click.verb = verb; t_click.dbl = dbl; t_click.bag = t_in_bag(); t_click.zone = t_click.bag ? t_item_at(x, y) : t_zone_at(x, y); t_click.tries = 0; t_click.at = GetTickCount();
    t_send(0x200, 0, x, y);
}

static void t_run_click(void) {
    unsigned since = GetTickCount() - t_click.at; int seen;
    if (t_click.step == 1) {          /* wait until the game has looked at what is under the pointer */
        seen = *(unsigned char*)(t_click.bag ? 0x9d4898 : 0x858914) == t_click.zone && (!t_click.zone || *(unsigned char*)0x6db290);
        if (since < 30 || (!seen && since < 300)) return;
        if (t_click.verb > 0 && !t_held() && *(unsigned char*)0x6db290 != t_click.verb && t_click.tries < 4) {      /* the right button changes the action */
            t_click.tries++; t_send(0x204, 2, t_click.x, t_click.y); t_send(0x205, 0, t_click.x, t_click.y); t_click.step = 2; t_click.at = GetTickCount(); return;
        }
        printf("touch click %d,%d zone %d wanted %d cursor %d held %d%s\n", t_click.x, t_click.y, t_click.zone, t_click.verb, *(unsigned char*)0x6db290, t_held(), t_click.dbl ? " double" : ""); fflush(0);
        if (t_click.dbl) { t_send(0x201, 1, t_click.x, t_click.y); t_send(0x202, 0, t_click.x, t_click.y); t_send(0x203, 1, t_click.x, t_click.y); }      /* as Windows does it: the exit is taken at once */
        else t_send(0x201, 1, t_click.x, t_click.y); t_click.step = 3; t_click.at = GetTickCount();
    } else if (t_click.step == 2) {
        if (since < 60 || (*(unsigned char*)0x6db290 != t_click.verb && since < 200)) return;
        t_click.step = 1; t_click.at = GetTickCount();
    } else if (t_click.step == 3 && since >= 40) { t_send(0x202, 0, t_click.x, t_click.y); t_click.step = 0; }
}

static void t_make_labels(void) {
    static const int pairs[6][2] = { {0, 0}, {1, 2}, {1, 3}, {2, 3}, {1, 4}, {2, 4} };
    static const char* const words[5] = { "", "REGARDER", "PRENDRE", "PARLER", "ALLER" };
    int type = ((unsigned char*)0xa69100)[t_zone], def = ((unsigned char*)0x9d3d80)[t_zone], i, k;
    t_n = 0;
    if (type >= 1 && type <= 5) { t_verb[0] = pairs[type][0]; t_verb[1] = pairs[type][1]; t_n = 2; if (t_verb[1] == def) { t_verb[1] = t_verb[0]; t_verb[0] = def; } }
    else if (def >= 1 && def <= 4) { t_verb[0] = def; t_n = 1; }
    for (i = 0; i < t_n; i++) {          /* the game's own sentence for this action on this object; '#' stands for a space */
        const char* s = (const char*)(0x83cce0 + t_zone * 0x195 + 0x51 * t_verb[i]);
        if (!s[0]) s = words[t_verb[i]];
        for (k = 0; k < 80 && s[k]; k++) t_text[i][k] = s[k] == '#' ? ' ' : s[k];
        while (k && t_text[i][k - 1] == ' ') k--;
        t_text[i][k] = 0; t_box[i][0] = t_box[i][1] = t_box[i][2] = t_box[i][3] = 0;
    }
}

static void t_right_click(int x, int y) { t_send(0x204, 2, x, y); t_send(0x205, 0, x, y); }

static void t_make_item_labels(void) {      /* an item of the bag: its two actions (DAT_007a3da0), the usual one (DAT_0074f440) first */
    static const int pairs[4][2] = { {0, 0}, {1, 2}, {1, 3}, {2, 3} };
    static const char* const words[4] = { "", "REGARDER", "PRENDRE", "PARLER" };
    int type = ((unsigned char*)0x7a3da0)[t_item], def = ((unsigned char*)0x74f440)[t_item], i;
    t_n = 0;
    if (type >= 1 && type <= 3) { t_verb[0] = pairs[type][0]; t_verb[1] = pairs[type][1]; t_n = 2; if (t_verb[1] == def) { t_verb[1] = t_verb[0]; t_verb[0] = def; } }
    else if (def >= 1 && def <= 3) { t_verb[0] = def; t_n = 1; }
    for (i = 0; i < t_n; i++) { strcpy(t_text[i], words[t_verb[i]]); t_box[i][0] = t_box[i][1] = t_box[i][2] = t_box[i][3] = 0; }
}

static void t_start_drag(void) {      /* the item under the finger is taken in hand: the game's own "take" */
    int x = t_x0, y = t_y0;
    t_labels = 0; t_hot = -1; t_redraw = 1; t_travel = 1;
    if (((unsigned char*)0x7a3da0)[t_item] == 2) return;      /* look / talk only: nothing to carry */
    t_slot(t_item, &x, &y);
    t_kind = K_DRAG; t_picking = 1; t_pick_at = GetTickCount(); t_closing = 0; t_start_click(x, y, 2, 0);
}

static void t_drag_move(int x, int y) {      /* the carried item follows the finger */
    int r[4];
    if (t_in_bag()) {
        t_send(0x200, 0, x, y);
        t_grid(r);
        if (!t_closing && (x < r[0] - 50 || x > r[2] + 50 || y < r[1] - 50 || y > r[3] + 50)) { t_closing = 1; *(unsigned char*)0x6db464 = 1; }
    } else if (t_scene_on()) t_point(x, y);
}

static void t_drop(int x, int y) {      /* the finger lets go of the item: use it on what is there, or put it away */
    if (!t_held()) return;
    if (t_in_bag()) { if (t_item_at(x, y)) t_start_click(x, y, 0, 0); else t_right_click(x, y); return; }
    t_snap(&x, &y, T_NEAR);
    if (t_scene_on() && t_zone_at(x, y)) t_start_click(x, y, 0, 0); else t_right_click(x, y);
}

static int t_leave(void) {      /* how far the finger may go from the object before its labels go: far enough to reach the farthest label (they sit further when the room is short) */
    int i, k, d, m = T_LEAVE;
    for (i = 0; i < t_n; i++) for (k = 0; k < 4; k++) { int cx = t_box[i][k & 1 ? 2 : 0], cy = t_box[i][k & 2 ? 3 : 1]; d = (int)native_sqrt((double)((cx - t_ax) * (cx - t_ax) + (cy - t_ay) * (cy - t_ay))) + 30; if (d > m) m = d; }
    return m;
}
static int t_on_label(int x, int y) {
    int i;
    for (i = 0; i < t_n; i++) if (x >= t_box[i][0] - 14 && x <= t_box[i][2] + 14 && y >= t_box[i][1] - 14 && y <= t_box[i][3] + 14) return i;
    return -1;
}

/* "CONFIRMER ? [ OUI / NON ]" only listens to the O and N keys (a right click or Escape is no): a finger on one of the two words answers too.
   The sentence is drawn centred, `row` pixels down the bottom band of the screen (FUN_004224e0). */
int FUN_00412d70();
int touch_confirm_start(void) { t_press_seen = t_press_n; return 0; }
int touch_confirm(int row) {
    int left, oui, oui_end, non, non_end, y;
    t_asking_at = GetTickCount();
    if (t_mode <= 0 || t_press_n == t_press_seen) return 0;
    t_press_seen = t_press_n;
    left = 512 - (unsigned short)FUN_00412d70("CONFIRMER ? [ OUI / NON ]", 0) / 2;
    oui = left + (short)FUN_00412d70("CONFIRMER ? [ ", 0); oui_end = left + (short)FUN_00412d70("CONFIRMER ? [ OUI", 0);
    non = left + (short)FUN_00412d70("CONFIRMER ? [ OUI / ", 0); non_end = left + (short)FUN_00412d70("CONFIRMER ? [ OUI / NON", 0);
    y = 768 - *(unsigned short*)0x5c32d8 + (row & 0xff);
    printf("touch confirm press %d,%d: oui %d..%d non %d..%d row %d\n", t_press_x, t_press_y, oui, oui_end, non, non_end, y); fflush(0);
    *(unsigned char*)0xa6a46a = 0;      /* the press must not also click what lies behind */
    if (t_press_y < y - 30 || t_press_y > y + 60) return 0;
    if (t_press_x >= oui - 40 && t_press_x < (oui_end + non) / 2) *(unsigned char*)0x92eae4 = 1;
    else if (t_press_x >= (oui_end + non) / 2 && t_press_x <= non_end + 40) *(unsigned char*)0x9515c8 = 1;
    return 0;
}

int touch_bag(void) { t_bag_at = GetTickCount(); return 0; }       /* the same for the bag */
static unsigned t_saves_at;
/* conversations: the game offers lines at the bottom (rows of 28 px from y 684, or 600 over the picture); it waits while no line is picked */
static int t_dlg_big, t_dlg_n, t_dlg_hot = -1, t_dlg_step, t_dlg_row, t_dlg_y; static unsigned t_dlg_t;
static struct { int row; char text[200]; int y0, y1; } t_dlg_c[8];
static int t_dlg_on(void) { return t_mode > 0 && *(unsigned char*)0xac6429 > 0 && *(unsigned char*)0xac6429 <= 12 && *(unsigned char*)0xa85980 && !*(unsigned char*)0xa6912c && !*(unsigned char*)0xa35fa2; }
static int t_dlg_base(void) { return *(unsigned*)0xa83c78 == 0 ? 0x2ac : 600; }
static void t_dlg_make(void) {      /* the offered lines, one entry per choice (a long choice takes several rows) */
    int r, n = *(unsigned char*)0xac6429, i, last = -1; t_dlg_n = 0;
    for (r = 0; r < n && t_dlg_n < 8; r++) {
        int ch = *(unsigned char*)(0xa83c80 + r); const char* src = (const char*)(0xa0dbc0 + r * 0x82); char* d; int k, len;
        if (ch != last) { t_dlg_c[t_dlg_n].row = r; t_dlg_c[t_dlg_n].text[0] = 0; t_dlg_n++; last = ch; }
        d = t_dlg_c[t_dlg_n - 1].text; len = (int)strlen(d); if (len && len < 190) d[len++] = ' ';
        for (k = 0; src[k] && len < 198; k++) d[len++] = src[k] == '#' ? ' ' : src[k];
        d[len] = 0;
    }
    { int h = 64, gap = 10, y = 746 - t_dlg_n * (h + gap);
      for (i = 0; i < t_dlg_n; i++) { t_dlg_c[i].y0 = y + i * (h + gap); t_dlg_c[i].y1 = t_dlg_c[i].y0 + h; } }
}
static int t_dlg_hit(int x, int y) { int i; (void)x; for (i = 0; i < t_dlg_n; i++) if (y >= t_dlg_c[i].y0 - 5 && y < t_dlg_c[i].y1 + 5) return i; return -1; }
static void t_dlg_choose(int i) {      /* the pointer goes to the game's own row, then the game gets its click */
    t_dlg_row = t_dlg_c[i].row; t_dlg_y = t_dlg_base() + t_dlg_row * 28 + 14; t_send(0x200, 0, 300, t_dlg_y); t_dlg_t = GetTickCount(); t_dlg_step = 1;
}
int touch_saves(void) { t_saves_at = GetTickCount(); return 0; }      /* from the game's load/save list loop */
int touch_scene(void) { t_scene_at = GetTickCount(); return 0; }      /* from the game's hover routine: a scene is being played */

int touch_filter(void* hwnd, unsigned msg, unsigned wp, int lp) {
    int x = (short)lp, y = (short)(lp >> 16);
    n_hwnd = hwnd;
    if (t_mode < 0) t_init();
    if (carnet_is_open()) return msg >= 0x200 && msg <= 0x209;      /* the notebook takes the mouse */
    if (msg == 0x100 && wp == 'H' && !(lp & 0x40000000) && n_may_open() && carnet_ready(n_host())) { n_open(); return 1; }
    if (!t_mode || t_inject || msg < 0x200 || msg > 0x203) return 0;
    if (t_dlg_on() || t_dlg_step) {      /* a conversation: small lines grow when touched; choosing is a touch on a big line */
        static int dd, travelled, first, px, py;
        if (t_dlg_step) return 1;
        if (msg == 0x200 && !(wp & 1)) { if (t_dlg_big && t_mode == 2 && !(x == 512 && y == 384)) { t_x = x; t_y = y; t_hovering = 1; t_dlg_hot = t_dlg_hit(x, y); t_redraw = 1; } return t_dlg_big; }
        if (msg == 0x201) {
            dd = 1; px = x; py = y; travelled = 0; first = 0;
            if (!t_dlg_big) { if (y >= t_dlg_base() - 6) { t_dlg_big = 1; first = 1; t_dlg_make(); t_dlg_hot = -1; t_redraw = 1; } }
            else { int h = t_dlg_hit(x, y); if (h < 0) { t_dlg_big = 0; dd = 0; } t_dlg_hot = h; t_redraw = 1; }
            return 1;
        }
        if (msg == 0x200) { if (dd) { if ((x - px) * (x - px) + (y - py) * (y - py) > T_SLOP * T_SLOP) travelled = 1; if (t_dlg_big) { t_dlg_hot = t_dlg_hit(x, y); t_redraw = 1; } } return 1; }
        if (msg == 0x202) {
            int h = t_dlg_hit(x, y); if (dd && t_dlg_big && h >= 0 && (!first || travelled)) t_dlg_choose(h); else if (dd && t_dlg_big && first && travelled) { t_dlg_big = 0; t_redraw = 1; }
            dd = 0; t_dlg_hot = -1; t_redraw = 1; return 1;
        }
        return 1;
    }
    if (!t_down && t_scene_on() && *(unsigned char*)0x6d62d0 && (msg == 0x201 || msg == 0x202 || msg == 0x203)) {      /* the game is busy (a line is spoken, a scene plays): a touch skips, as the right button does */
        static int skipping;
        if (msg == 0x201) { skipping = 1; t_right_click(x, y); }
        else if (!skipping) return 0;
        if (msg == 0x202) skipping = 0;
        return 1;
    }
    if (t_video_on()) {      /* a video that can be skipped: a first touch shows PASSER, the next one skips */
        if (msg == 0x200 && !(wp & 1)) return 0;
        if (msg == 0x201 || msg == 0x202) {
            if (GetTickCount() - t_video_shown < 4000) { if (msg == 0x201) { t_skip_now = 1; } return 1; }      /* the button is up: an ordinary click skips (a video the game cannot skip: we do) */
            if (msg == 0x201) t_video_shown = GetTickCount();
            return 1;
        }
    }
    if (t_puzzle_on() && (t_fake == 3 || GetTickCount() - t_safe_at < 500) && !t_hold) {      /* the safe: a touch on a dial button is one notch; holding repeats about 4 a second */
        if (msg == 0x201) {
            int bx = (x > 340 - 90 && x < 340 + 90) ? 340 : (x > 696 - 90 && x < 696 + 90) ? 696 : 0;
            if (bx && y > 460 - 80 && y < 460 + 80) { t_hold = 1; t_hold_phase = 0; t_hold_first = 1; t_hold_rel = 0; t_hold_x = bx; t_hold_y = 460; t_hold_next = GetTickCount() + 40; t_send(0x200, 0, bx, 460); return 1; }
        }
    }
    if (t_hold) { if (msg == 0x202) t_hold_rel = 1; if (msg != 0x200 || (wp & 1)) return 1; }
    if (t_puzzle_on()) {      /* a puzzle: only the Back button is ours; every other touch goes on as an ordinary click */
        static int pback;
        if (msg == 0x201 && x >= 8 && x < 160 && y >= 612 && y < 684) { pback = 1; t_redraw = 1; return 1; }
        if (pback) {
            if (msg == 0x202) { pback = 0; t_redraw = 1; if (x >= 8 && x < 160 && y >= 612 && y < 684) *(unsigned char*)0x9d47d5 = 1; }      /* the game's own "leave" flag */
            return 1;
        }
    }
    if ((msg == 0x201 || msg == 0x203) && !t_in_scene(y) && !t_in_bag()) {
        if (*(short*)0x809c10 != x || *(short*)0x809c0a != y) t_send(0x200, 0, x, y);      /* the game takes the place of a click from the last MOVE, never from the press itself */
        t_look_now();
    }
    if (GetTickCount() - t_saves_at < 2500) {      /* (the list is slow to redraw when the pointer moves) */      /* the list of saved games: dragging scrolls it by a row, as the wheel does */
        static int sx, sy, dn, fired; int dx, dy;
        if (msg == 0x201) { dn = 1; sx = x; sy = y; fired = 0; t_send(0x200, 0, x, y); return 1; }      /* the press waits for the release */
        else if (msg == 0x200 && dn && (wp & 1)) {
            dx = x - sx; dy = y - sy;
            if (abs(dy) >= 60 && abs(dy) >= abs(dx)) { *(unsigned char*)(dy < 0 ? 0x9d4cac : 0xa0dbb4) = 1; sx = x; sy = y; fired = 1; }
            else if (abs(dx) >= 60) { *(unsigned char*)(dx < 0 ? 0x9d4cac : 0xa0dbb4) = 1; sx = x; sy = y; fired = 1; }
        }
        else if (msg == 0x202 && dn) { dn = 0; if (fired) { fired = 0; return 1; } t_send(0x201, 1, x, y); t_send(0x202, 0, x, y); return 1; }
    }
    if (t_mode == 2 && msg == 0x200 && !(wp & 1) && !t_down) {      /* PC test: a finger does not hover, but the player must see the mouse */
        if (!t_in_scene(y) && !t_in_bag() && GetTickCount() - t_asking_at > 400) { t_hovering = 0; return 0; }      /* menus, the yes/no question: the game's own pointer */
        t_x = x; t_y = y; t_hovering = 1; t_redraw = 1; return GetTickCount() - t_asking_at > 400;      /* the question: the game gets the move too */
    }
    if (msg == 0x201 || msg == 0x203) { t_press_x = x; t_press_y = y; t_press_n++; }
    if (t_down && (msg == 0x201 || msg == 0x203)) { t_down = 0; t_labels = 0; t_hot = -1; t_redraw = 1; }      /* the release got lost */
    if (t_down && msg == 0x200 && !(wp & 1)) return 1;      /* not the finger: the game itself moves the pointer at times */
    if (!t_down) {
        if (msg == 0x200 && !(wp & 1)) t_arrow = 1;
        if (msg == 0x201 || msg == 0x203) t_arrow = 0;
        if (msg == 0x200 || msg == 0x202) return 0;
        t_x = t_x0 = x; t_y = t_y0 = y; if (t_mode == 2) t_redraw = 1;
        if (t_click.step == 3) t_send(0x202, 0, t_click.x, t_click.y);
        if (t_mode > 0 && (t_btn = t_on_button(x, y, T_BTN_R + 14)) && (t_btn != 1 || t_button_on())) { t_down = 1; t_kind = K_BUTTON; t_click.step = 0; return 1; }
        if (t_eye) { t_eye = 0; t_redraw = 1; }
        if (t_in_bag()) {
            t_item = t_item_at(x, y); t_send(0x200, 0, x, y);
            if (t_held()) { t_down = 1; t_kind = K_DRAG; t_closing = 0; t_picking = 0; t_click.step = 0; return 1; }
            if (t_item) { t_down = 1; t_kind = K_BAG; t_travel = 0; t_t0 = GetTickCount(); t_click.step = 0; return 1; }
            return 0;      /* the two buttons at the top */
        }
        if (!t_in_scene(y)) { t_send(0x200, 0, x, y); return 0; }      /* the game learns the position from moves only */
        t_down = 1; t_kind = K_SCENE; t_travel = 0; t_t0 = GetTickCount(); t_click.step = 0; t_pending = 0; t_point(x, y);
        return 1;
    }
    if (msg == 0x200) {
        t_x = x; t_y = y; if (t_mode == 2) t_redraw = 1;
        if (t_down != 1 || t_kind == K_BUTTON) return 1;
        if (t_kind == K_DRAG) { t_redraw = 1; if (!t_picking && !t_click.step) t_drag_move(x, y); return 1; }
        if (t_kind == K_BAG) {
            if (t_labels) {
                int hot = t_on_label(x, y), item = t_item_at(x, y), r[4];
                if (hot != t_hot) { t_hot = hot; t_redraw = 1; }
                t_grid(r);      /* the labels stand on the right: leaving by any other side, or reaching another item, carries this one */
                (void)item;      /* once the labels are up, crossing other items on the way to them must not carry this one: moving fast before the hold carries, after it only leaving by a side does */
                if (hot < 0 && (x < r[0] - 60 || y < r[1] - 60 || y > r[3] + 60)) t_start_drag();
            } else if (!t_travel && (x - t_x0) * (x - t_x0) + (y - t_y0) * (y - t_y0) > T_DRAG * T_DRAG) t_start_drag();
            return 1;
        }
        if (t_labels) {
            int hot = t_on_label(x, y);
            if (hot != t_hot) { t_hot = hot; t_redraw = 1; }
            if (hot < 0 && (x - t_ax) * (x - t_ax) + (y - t_ay) * (y - t_ay) > t_leave() * t_leave()) { t_labels = 0; t_redraw = 1; t_x0 = x; t_y0 = y; t_t0 = GetTickCount(); t_travel = 1; t_point(x, y); }
        } else {
            if ((x - t_x0) * (x - t_x0) + (y - t_y0) * (y - t_y0) > T_SLOP * T_SLOP) { t_x0 = x; t_y0 = y; t_t0 = GetTickCount(); t_travel = 1; }
            t_point(x, y);                   /* the game's caption follows the exploring finger */
        }
        return 1;
    }
    if (msg == 0x202) {
        if (t_kind == K_BUTTON) {
            if (t_on_button(x, y, T_BTN_R + 30) == t_btn) {
                if (t_btn == 1) *(unsigned char*)(t_in_bag() ? 0x6db464 : 0x9d47f4) = 1;      /* close, open the bag */
                else if (t_btn == 2) { t_eye = !t_eye; if (t_eye) t_look(); }
                else if (t_btn == 4) { t_down = 0; t_eye = 0; n_open(); }
                else { *(unsigned char*)0xa0dba7 = 1; memcpy((void*)0xa67a80, (void*)0x5d4fc0, 81); t_eye = 0; }      /* the options, as the game's own click on them */
            }
        } else if (t_kind == K_DRAG) { t_pending = 1; t_drop_x = x; t_drop_y = y; }
        else if (t_kind == K_BAG) {
            if (t_labels) { if (t_hot >= 0) t_start_click(t_ax, t_ay, t_verb[t_hot], 0); }
            else if (!t_travel) t_start_click(x, y, 0, 0);
        } else if (t_down == 1 && t_labels) { if (t_hot >= 0) t_start_click(t_ax, t_ay, t_verb[t_hot], 0); }
        else if (t_down == 1 && (!t_travel || GetTickCount() - t_t0 < T_HOLD_MS)) {      /* a short touch: the default action; a second one on an exit: at once */
            int z, dbl; t_snap(&x, &y, T_NEAR_TAP);
            z = t_zone_at(x, y); dbl = z && z == t_tap_zone && GetTickCount() - t_tap_at < 400;
            t_tap_zone = z; t_tap_at = GetTickCount(); t_start_click(x, y, 0, dbl);
        }
        t_down = 0; t_labels = 0; t_hot = -1; t_redraw = 1;
        return 1;
    }
    return 1;
}

static void t_test_dump(int* back);
int FUN_004054d0();
void native_selftest(void);
int touch_tick(void) {      /* from the game's message pump */
    { static int done; char v[4]; if (!done) { done = 1; if (t_mode < 0) t_init(); if (t_env("RUNAWAY_X87TEST", v, sizeof v)) native_selftest(); } }
    if (t_mode <= 0) return 0;
    { static unsigned pt; unsigned n = GetTickCount(); if (t_scale == 1 && n - pt >= 16) { pt = n; t_present(); } }
    if (t_click.step) t_run_click();
    {      /* the B button of the Deck's pad leaves a puzzle, as the Back button does (the pad reaches the game as an XInput pad under Proton) */
        static int tried, was; static unsigned (__stdcall *get)(unsigned, void*); static unsigned last;
        if (!tried) { void* h = LoadLibraryA("xinput1_4.dll"); tried = 1; if (!h) h = LoadLibraryA("xinput1_3.dll"); if (h) *(void**)&get = (void*)GetProcAddress(h, "XInputGetState"); }
        if (get && GetTickCount() - last >= 30) {
            unsigned char st[16]; int b; last = GetTickCount();
            b = get(0, st) == 0 && (*(unsigned short*)(st + 4) & 0x2000);
            if (b && !was && t_puzzle_on()) *(unsigned char*)0x9d47d5 = 1;
            was = b;
        }
    }
    if (t_hold) {
        unsigned now = GetTickCount();
        if (t_hold_phase == 0 && (int)(now - t_hold_next) >= 0) {
            if (t_hold_rel && !t_hold_first) t_hold = 0;
            else { if (t_fake == 3) printf("NOTCH %u\n", now); t_look_now(); t_send(0x201, 1, t_hold_x, t_hold_y); t_hold_phase = 1; t_hold_cl = now; }
        } else if (t_hold_phase == 1 && now - t_hold_cl >= 60) {
            t_send(0x202, 0, t_hold_x, t_hold_y); t_hold_phase = 0; t_hold_next = now + (t_hold_first ? 500 : 250); t_hold_first = 0;
            if (t_hold_rel) t_hold = 0;
        }
    }
    if (t_eye && !t_scene_on()) { t_eye = 0; t_redraw = 1; }
    if (t_dlg_step == 1 && (*(unsigned char*)0x892741 == t_dlg_row || GetTickCount() - t_dlg_t > 700)) { t_send(0x201, 1, 300, t_dlg_y); t_dlg_t = GetTickCount(); t_dlg_step = 2; }
    else if (t_dlg_step == 2 && GetTickCount() - t_dlg_t > 60) { t_send(0x202, 0, 300, t_dlg_y); t_dlg_step = 0; t_dlg_big = 0; t_dlg_hot = -1; t_redraw = 1; }
    if (t_dlg_big && !t_dlg_on() && !t_dlg_step) { t_dlg_big = 0; t_dlg_hot = -1; t_redraw = 1; }
    if (t_picking && !t_click.step) {      /* waiting for the game to put the item in hand */
        if (t_held()) { t_picking = 0; t_redraw = 1; if (t_down) t_drag_move(t_x, t_y); }
        else if (GetTickCount() - t_pick_at > 900) { t_picking = 0; t_pending = 0; if (t_down) t_down = 2; }
    }
    if (t_pending && !t_picking && !t_click.step && (t_in_bag() ? !t_closing : t_scene_on())) { t_pending = 0; t_drop(t_drop_x, t_drop_y); }
    { static int was; int is = t_button_on() + 2 * t_in_bag(); if (is != was) { was = is; if (is || t_scene_on()) t_redraw = 1; } }
    if (t_down == 1 && t_kind == K_BAG && !t_labels && !t_travel && GetTickCount() - t_t0 >= T_HOLD_MS && t_in_bag()) {
        t_make_item_labels(); if (t_n) { t_labels = 1; t_hot = -1; t_ax = t_x; t_ay = t_y; t_slot(t_item, &t_ax, &t_ay); t_redraw = 1; }
    }
    if (t_down == 1 && t_kind == K_SCENE && !t_labels && GetTickCount() - t_t0 >= T_HOLD_MS && t_in_scene(t_y)) {
        int x = t_x, y = t_y; t_snap(&x, &y, T_NEAR); t_zone = t_zone_at(x, y);
        if (t_zone && !t_held()) { t_make_labels(); if (t_n) { t_labels = 1; t_hot = -1; t_ax = x; t_ay = y; t_redraw = 1; } }
        else if (!t_zone && t_held()) { t_send(0x204, 2, t_x, t_y); t_send(0x205, 0, t_x, t_y); t_down = 2; }      /* holding on nothing puts the item away */
    }
    { static unsigned last; if (t_down && GetTickCount() - last > 100) { last = GetTickCount(); t_test_dump((int*)DAT_007a3d44); } }      /* tests only */
    if (t_redraw) FUN_004054d0();      /* nothing may be moving in the scene: show our change ourselves */
    return 0;
}

#include "carnet_r1.inc"
static int T_NOTE_x(void) { return T_NOTE_X; }

/* ---- drawing: on top of the picture about to be shown, on a copy that is thrown away ---- */
static struct {
    void* (__stdcall *font)(int, int, int, int, int, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, const char*);
    void* (__stdcall *select)(void*, void*); int (__stdcall *del)(void*); int (__stdcall *bkmode)(void*, int); unsigned (__stdcall *color)(void*, unsigned);
    int (__stdcall *text)(void*, int, int, const char*, int); int (__stdcall *extent)(void*, const char*, int, int*); void* (__stdcall *brush)(unsigned);
    void* (__stdcall *pen)(int, int, unsigned); int (__stdcall *round)(void*, int, int, int, int, int, int); int (__stdcall *move)(void*, int, int, void*);
    int (__stdcall *line)(void*, int, int); int (__stdcall *ellipse)(void*, int, int, int, int); void* (__stdcall *stock)(int);
    int (__stdcall *textw)(void*, int, int, const unsigned short*, int); int (__stdcall *extentw)(void*, const unsigned short*, int, int*); int (__stdcall *widen)(unsigned, unsigned, const char*, int, unsigned short*, int);
} G;

static void t_load_gdi(void) {
    void* h = LoadLibraryA("gdi32.dll");
#define G_(f, n) *(void**)&G.f = (void*)GetProcAddress(h, n)
    G_(font, "CreateFontA"); G_(select, "SelectObject"); G_(del, "DeleteObject"); G_(bkmode, "SetBkMode"); G_(color, "SetTextColor"); G_(text, "TextOutA");
    G_(extent, "GetTextExtentPoint32A"); G_(brush, "CreateSolidBrush"); G_(pen, "CreatePen"); G_(round, "RoundRect"); G_(move, "MoveToEx"); G_(line, "LineTo");
    G_(ellipse, "Ellipse"); G_(stock, "GetStockObject"); G_(textw, "TextOutW"); G_(extentw, "GetTextExtentPoint32W");
    { void* k = LoadLibraryA("kernel32.dll"); *(void**)&G.widen = (void*)GetProcAddress(k, "MultiByteToWideChar"); }
#undef G_
}

static int t_dot(void);
static int t_carrying(void) { return t_down == 1 && t_kind == K_DRAG && t_held(); }
static void t_pill(int* x, int* y) {      /* the carried item, beside the finger on the side with more room */
    *x = t_x < 512 ? t_x + 82 : t_x - 82; *y = t_y - 64;
    if (*x < 40) *x = 40; if (*x > 984) *x = 984; if (*y < 40) *y = 40; if (*y > 724) *y = 724;
}
static int t_sentence_y(void) { return t_y - 180 >= 92 ? t_y - 180 : t_y + 80; }
static int t_wide(const char* src, unsigned short* out, int max) {      /* a line of the game (code page 850, its own marks) as text Windows can draw */
    char tmp[220]; int k = 0, n; if (*src == '~') src++;
    while (src[k] && k < 210) { unsigned char c = src[k]; tmp[k] = c == '%' ? '\'' : c == 0xf0 ? '<' : c == 0xf1 ? '>' : c == '#' ? ' ' : c; k++; }
    n = G.widen(850, 0, tmp, k, out, max - 1);
    { int i; for (i = 0; i < n; i++) { if (tmp[i] == '<') out[i] = 0xab; else if (tmp[i] == '>') out[i] = 0xbb; } }
    out[n] = 0; return n;
}
static void t_draw(void* dc) {
    void *font, *dark, *hot, *edge, *thin, *oldf, *oldb, *oldp; int i, w[2], size[2], x[2], y[2];
    if (!G.font) t_load_gdi();
    font = G.font(-26, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Arial");
    dark = G.brush(0x00080c12); hot = G.brush(0x005ad2ff); edge = G.pen(0, 2, 0x00ffffff); thin = G.pen(0, 3, 0x00ffffff);
    oldf = G.select(dc, font); oldb = G.select(dc, dark); oldp = G.select(dc, edge); G.bkmode(dc, 1);
    if (t_video_on() && GetTickCount() - t_video_shown < 4000) {
        void *serif = G.font(-30, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Palatino Linotype"), *oldserif = G.select(dc, serif), *plate = G.brush(0x00122a3a), *gold = G.pen(0, 3, 0x0064a0c8);
        G.select(dc, plate); G.select(dc, gold); G.round(dc, 850, 700, 1014, 758, 18, 18); G.color(dc, 0x00d8f0fa); G.text(dc, 880, 715, "PASSER", 6);
        G.select(dc, oldserif); G.select(dc, edge); G.del(serif); G.del(plate); G.del(gold);
    }
    if (t_puzzle_on()) {      /* the Back button: a plate in the game's browns and golds */
        void *serif = G.font(-27, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Palatino Linotype"), *oldserif = G.select(dc, serif), *plate = G.brush(0x00122a3a), *gold = G.pen(0, 3, 0x0064a0c8);
        G.select(dc, plate); G.select(dc, gold); G.round(dc, 10, 626, 150, 676, 18, 18); G.color(dc, 0x00d8f0fa); G.text(dc, 30, 637, "RETOUR", 6);
        G.select(dc, oldserif); G.select(dc, edge); G.del(serif); G.del(plate); G.del(gold);
    }
    if (t_dlg_big && t_dlg_on()) {      /* the offered lines, big, over the picture: plates in the game's browns and golds */
        void *serif = G.font(-27, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Palatino Linotype"), *oldserif = G.select(dc, serif), *plate = G.brush(0x00122a3a), *lit = G.brush(0x0050a0d8), *gold = G.pen(0, 3, 0x0064a0c8), *fine = G.pen(0, 1, 0x00467aa0);
        for (i = 0; i < t_dlg_n; i++) {
            unsigned short tx[220]; int len = t_wide(t_dlg_c[i].text, tx, 220), sz[2] = { 0, 0 }, y0 = t_dlg_c[i].y0;
            while (len > 1) { G.extentw(dc, tx, len, sz); if (sz[0] <= 920) break; len--; }
            G.select(dc, i == t_dlg_hot ? lit : plate); G.select(dc, gold); G.round(dc, 24, y0, 1000, y0 + 64, 18, 18);
            G.select(dc, G.stock(5)); G.select(dc, fine); G.round(dc, 29, y0 + 5, 995, y0 + 59, 10, 10);
            G.color(dc, i == t_dlg_hot ? 0x00122a3a : 0x00d8f0fa); G.textw(dc, 44, y0 + 16, tx, len);
        }
        G.select(dc, oldserif); G.select(dc, edge); G.del(serif); G.del(plate); G.del(lit); G.del(gold); G.del(fine);
    }
    if (t_carrying()) {
        const char* c = (const char*)0xa67a80; char line[100]; int k, sx, sw, sz[2] = { 0, 0 }, sy = t_sentence_y();
        for (k = 0; k < 90 && c[k]; k++) line[k] = c[k] == '#' ? ' ' : c[k];
        while (k && line[k - 1] == ' ') k--;
        line[k] = 0;
        if (k) {
            void *serif = G.font(-27, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Palatino Linotype"), *oldserif = G.select(dc, serif), *plate = G.brush(0x00122a3a), *gold = G.pen(0, 3, 0x0064a0c8), *fine = G.pen(0, 1, 0x00467aa0);
            G.extent(dc, line, k, sz); sw = sz[0] + 56; sx = t_x - sw / 2; if (sx + sw > 1016) sx = 1016 - sw; if (sx < 8) sx = 8;
            G.select(dc, plate); G.select(dc, gold); G.round(dc, sx, sy, sx + sw, sy + 52, 18, 18);      /* a plate in the game's browns and golds */
            G.select(dc, G.stock(5)); G.select(dc, fine); G.round(dc, sx + 5, sy + 5, sx + sw - 5, sy + 47, 10, 10);
            G.color(dc, 0x00d8f0fa); G.text(dc, sx + 28, sy + 12, line, k);
            G.select(dc, oldserif); G.select(dc, edge); G.del(serif); G.del(plate); G.del(gold); G.del(fine);
        }
    }
    if (t_labels) {
        for (i = 0; i < t_n; i++) { size[0] = size[1] = 0; G.extent(dc, t_text[i], (int)strlen(t_text[i]), size); w[i] = size[0] + 44; }
        y[0] = y[1] = t_ay - 150 >= 0x54 + 8 ? t_ay - 150 : t_ay + 90;
        x[0] = t_n == 1 ? t_ax - w[0] / 2 : t_ax - 18 - w[0]; x[1] = t_ax + 18;
        for (i = 0; i < t_n; i++) { if (x[i] + w[i] > 1016) x[i] = 1016 - w[i]; if (x[i] < 8) x[i] = 8; }
        if (t_n == 2 && x[0] + w[0] + 12 > x[1]) y[1] += y[0] < t_ay ? -72 : 72;      /* no room side by side */
        if (t_n == 2 && y[1] < 0x54 + 8) y[1] = y[0] + 72;
        if (t_kind == K_BAG) for (i = 0; i < t_n; i++) { x[i] = 1004 - w[i] - 40 * i; y[i] = 250 + 100 * i; }      /* in the bag: a fixed place, over Brian */
        for (i = 0; i < t_n; i++) { t_box[i][0] = x[i]; t_box[i][1] = y[i]; t_box[i][2] = x[i] + w[i]; t_box[i][3] = y[i] + 60; }
        G.select(dc, thin);
        for (i = 0; i < t_n; i++) { G.move(dc, t_ax, t_ay, 0); G.line(dc, t_kind == K_BAG ? x[i] + 20 : x[i] + w[i] / 2, t_kind == K_BAG ? y[i] + 30 : y[i] < t_ay ? y[i] + 60 : y[i]); }
        G.select(dc, hot); G.ellipse(dc, t_ax - 7, t_ay - 7, t_ax + 7, t_ay + 7);
        G.select(dc, edge);
        for (i = 0; i < t_n; i++) {
            G.select(dc, i == t_hot ? hot : dark); G.round(dc, x[i], y[i], x[i] + w[i], y[i] + 60, 56, 56);
            G.color(dc, i == t_hot ? 0x00061220 : 0x00ebf8ff); G.text(dc, x[i] + 22, y[i] + 17, t_text[i], (int)strlen(t_text[i]));
        }
    }
    if (t_mode == 2 && t_down) { G.select(dc, G.stock(5)); G.select(dc, thin); G.ellipse(dc, t_x - 34, t_y - 34, t_x + 34, t_y + 34); }
    if (t_dot()) { G.select(dc, hot); G.select(dc, edge); G.ellipse(dc, t_x - 8, t_y - 8, t_x + 8, t_y + 8); }
    if (t_scene_on() && n_shown()) carnet_icon(dc, T_NOTE_X, T_TOP_Y, 31, 0);
    G.select(dc, oldf); G.select(dc, oldb); G.select(dc, oldp); G.del(font); G.del(dark); G.del(hot); G.del(edge); G.del(thin);
}

static int t_bytes;      /* per pixel: 2 in the game's full screen mode, 4 in a window */
static int t_copy_rect(int* surf, unsigned char* buf, int out, int x0, int y0, int x1, int y1) {      /* part of the 1024x768 surface to or from buf */
    unsigned char desc[0x7c]; unsigned char* p; int row, pitch, h, off, len;
    memset(desc, 0, sizeof desc); *(unsigned*)desc = 0x7c;
    if ((**(code**)(*surf + 100))(surf, 0, desc, 1, 0) < 0) return 0;
    t_bytes = *(int*)(desc + 0x54) / 8; if (t_bytes < 2 || t_bytes > 4) t_bytes = 2;
    p = *(unsigned char**)(desc + 0x24); pitch = *(int*)(desc + 0x10); h = *(int*)(desc + 8); if (h > 768) h = 768;
    if (y1 > h) y1 = h;
    off = x0 * t_bytes; len = (x1 - x0) * t_bytes;
    for (row = y0; row < y1; row++) {
        unsigned char* a = p + row * pitch + off; unsigned char* b = buf + row * 1024 * t_bytes + off;
        if (out) memcpy(b, a, len); else memcpy(a, b, len);
    }
    (**(code**)(*surf + 0x80))(surf, 0);
    return 1;
}
static int t_copy(int* surf, unsigned char* buf, int out) { return t_copy_rect(surf, buf, out, 0, 0, 1024, 768); }

static int t_dot(void) { return t_mode == 2 && t_hovering && !t_down && (t_scene_on() || t_in_bag() || (t_dlg_big && t_dlg_on()) || GetTickCount() - t_asking_at < 400); }
static void t_grow(int* r, int x0, int y0, int x1, int y1);
/* the part of the screen our drawings cover; 0 if there are none */
static int t_bounds(int* r) {
    int i, px, py;
    r[0] = 1024; r[1] = 768; r[2] = 0; r[3] = 0;
    if (t_mode <= 0) return 0;
    if (t_scene_on()) t_grow(r, T_EYE_X - 31, T_TOP_Y - 31, T_EYE_X + 31, T_TOP_Y + 31);
    if (t_scene_on()) t_grow(r, T_NOTE_X - 32, T_TOP_Y - 32, T_NOTE_X + 32, T_TOP_Y + 32);
    if (t_scene_on() && t_crop_on) t_grow(r, T_BAG_X - 31, T_TOP_Y - 31, T_BAG_X + 31, T_TOP_Y + 31);
    if (t_scene_on() && t_crop_on) t_grow(r, T_OPT_X - 31, T_TOP_Y - 31, T_OPT_X + 31, T_TOP_Y + 31);
    if (t_eye && t_scene_on()) t_grow(r, 0, 0x54, 1024, 0x2ac);
    if (t_labels) {
        if (!t_box[0][2]) t_grow(r, 0, 0, 1024, 768);      /* not laid out yet */
        t_grow(r, t_ax - 12, t_ay - 12, t_ax + 12, t_ay + 12);
        for (i = 0; i < t_n; i++) t_grow(r, t_box[i][0] - 4, t_box[i][1] - 4, t_box[i][2] + 4, t_box[i][3] + 4);
    }
    if (t_mode == 2 && (t_down || t_dot())) t_grow(r, t_x - 38, t_y - 38, t_x + 38, t_y + 38);
    if (t_puzzle_on()) t_grow(r, 6, 622, 154, 680);
    if (t_video_on() && GetTickCount() - t_video_shown < 4000) t_grow(r, 840, 692, 1020, 764);
    if (t_dlg_big && t_dlg_on()) t_grow(r, 0, 300, 1024, 768);
    if (t_carrying()) { t_grow(r, 0, t_sentence_y() - 4, 1024, t_sentence_y() + 60); }
    return r[2] > r[0] && r[3] > r[1];
}
#include "touch_eye.inc"
static unsigned char t_ibuf[1024 * 768 * 4];
static void t_eye_button(int* back) {      /* the eye, blended with its own transparency */
    int x0 = T_EYE_X - 32, y0 = T_TOP_Y - 32, x, y; const unsigned* im = t_eye ? t_eye_on : t_eye_off;
    if (!t_copy_rect(back, t_ibuf, 1, x0, y0, x0 + 64, y0 + 64)) return;
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {
        unsigned p = im[y * 64 + x], a = p >> 24, r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255; unsigned char* d = t_ibuf + (y0 + y) * 1024 * t_bytes + (x0 + x) * t_bytes;
        if (!a) continue;
        if (t_bytes == 4) { d[0] = (d[0] * (255 - a) + b * a) / 255; d[1] = (d[1] * (255 - a) + g * a) / 255; d[2] = (d[2] * (255 - a) + r * a) / 255; }
        else { unsigned v = d[0] | d[1] << 8, vr = ((v >> 11) & 31) * 255 / 31, vg = ((v >> 5) & 63) * 255 / 63, vb = (v & 31) * 255 / 31;
               vr = (vr * (255 - a) + r * a) / 255; vg = (vg * (255 - a) + g * a) / 255; vb = (vb * (255 - a) + b * a) / 255;
               v = (vr * 31 / 255) << 11 | (vg * 63 / 255) << 5 | (vb * 31 / 255); d[0] = v & 255; d[1] = v >> 8; }
    }
    t_copy_rect(back, t_ibuf, 0, x0, y0, x0 + 64, y0 + 64);
}
static void t_bag_button(int* back) {      /* the bag: the same round plate as the options, with a sack */
    int x0 = T_BAG_X - 32, y0 = T_TOP_Y - 32, x, y;
    if (!t_copy_rect(back, t_ibuf, 1, x0, y0, x0 + 64, y0 + 64)) return;
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {
        int dx = x - 32, dy = y - 32, d2 = dx * dx + dy * dy, bx = dx, by = dy - 6, body = bx * bx + by * by < 14 * 14 + 20, neck = dx > -6 && dx < 6 && dy > -15 && dy < -4, tie = dx > -8 && dx < 8 && dy > -17 && dy < -14;
        unsigned a, r, g, b; unsigned char* d = t_ibuf + (y0 + y) * 1024 * t_bytes + (x0 + x) * t_bytes;
        if (d2 > 31 * 31) continue;
        if (body || neck || tie || d2 > 28 * 28) { a = 255; r = 0xd8; g = 0xa8; b = 0x58; } else { a = 190; r = 0x3a; g = 0x2a; b = 0x12; }
        if (t_bytes == 4) { d[0] = (d[0] * (255 - a) + b * a) / 255; d[1] = (d[1] * (255 - a) + g * a) / 255; d[2] = (d[2] * (255 - a) + r * a) / 255; }
        else { unsigned v = d[0] | d[1] << 8, vr = ((v >> 11) & 31) * 255 / 31, vg = ((v >> 5) & 63) * 255 / 63, vb = (v & 31) * 255 / 31;
               vr = (vr * (255 - a) + r * a) / 255; vg = (vg * (255 - a) + g * a) / 255; vb = (vb * (255 - a) + b * a) / 255;
               v = (vr * 31 / 255) << 11 | (vg * 63 / 255) << 5 | (vb * 31 / 255); d[0] = v & 255; d[1] = v >> 8; }
    }
    t_copy_rect(back, t_ibuf, 0, x0, y0, x0 + 64, y0 + 64);
}
static void t_opt_button(int* back) {      /* the options: a round plate in the game's browns and golds, three bars */
    int x0 = T_OPT_X - 32, y0 = T_TOP_Y - 32, x, y;
    if (!t_copy_rect(back, t_ibuf, 1, x0, y0, x0 + 64, y0 + 64)) return;
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) {
        int dx = x - 32, dy = y - 32, d2 = dx * dx + dy * dy, bar = (dx > -15 && dx < 15) && ((dy > -14 && dy < -9) || (dy > -3 && dy < 2) || (dy > 8 && dy < 13));
        unsigned a, r, g, b; unsigned char* d = t_ibuf + (y0 + y) * 1024 * t_bytes + (x0 + x) * t_bytes;
        if (d2 > 31 * 31) continue;
        if (bar || d2 > 28 * 28) { a = 255; r = 0xd8; g = 0xa8; b = 0x58; } else { a = 190; r = 0x12; g = 0x2a; b = 0x3a; r = 0x3a; g = 0x2a; b = 0x12; }
        if (t_bytes == 4) { d[0] = (d[0] * (255 - a) + b * a) / 255; d[1] = (d[1] * (255 - a) + g * a) / 255; d[2] = (d[2] * (255 - a) + r * a) / 255; }
        else { unsigned v = d[0] | d[1] << 8, vr = ((v >> 11) & 31) * 255 / 31, vg = ((v >> 5) & 63) * 255 / 63, vb = (v & 31) * 255 / 31;
               vr = (vr * (255 - a) + r * a) / 255; vg = (vg * (255 - a) + g * a) / 255; vb = (vb * (255 - a) + b * a) / 255;
               v = (vr * 31 / 255) << 11 | (vg * 63 / 255) << 5 | (vb * 31 / 255); d[0] = v & 255; d[1] = v >> 8; }
    }
    t_copy_rect(back, t_ibuf, 0, x0, y0, x0 + 64, y0 + 64);
}
static void t_eye_icons(int* back) {      /* the game's own grey icons: a magnifier or a hand on each object, its arrow on each exit */
    int i; for (i = 0; i < t_eye_n; i++) {
        int z = t_eye_pt[i][3], type = ((unsigned char*)0xa69100)[z], id, cell, rect[4], px = t_eye_pt[i][0] - 30, py = t_eye_pt[i][1] - 30;
        id = type >= 4 ? 4 + (((unsigned char*)0x8fe960)[z] & 3) : (type == 3 ? 2 : 1);
        cell = 135 + id; rect[0] = (cell % 15) * 60; rect[1] = (cell / 15) * 60; rect[2] = rect[0] + 60; rect[3] = rect[1] + 60;
        if (px < 0) px = 0; if (py < 0x54) py = 0x54; if (px > 964) px = 964; if (py > 0x2ac - 60) py = 0x2ac - 60;
        (**(code**)(*back + 0x1c))(back, px, py, (int*)DAT_007a3d40, rect, 0x11);
    }
}
static void t_paint(int* back) {
    void* dc = 0;
    { int hr = (**(code**)(*back + 0x44))(back, &dc); static int once; if (hr && !once++) printf("touch: GetDC failed %08x\n", hr); if (hr == 0) { t_draw(dc); (**(code**)(*back + 0x68))(back, dc); } }
    if (t_eye && t_scene_on()) t_eye_icons(back);
    if (t_scene_on()) t_eye_button(back);
    if (t_scene_on() && t_crop_on) t_opt_button(back);
    if (t_scene_on() && t_crop_on && *(char*)0xa85980) t_bag_button(back);
}

static void t_grow(int* r, int x0, int y0, int x1, int y1) {
    if (x0 < r[0]) r[0] = x0 < 0 ? 0 : x0; if (y0 < r[1]) r[1] = y0 < 0 ? 0 : y0;
    if (x1 > r[2]) r[2] = x1 > 1024 ? 1024 : x1; if (y1 > r[3]) r[3] = y1 > 768 ? 768 : y1;
}

/* the game also copies pieces of the picture straight to the screen: ours must be on them too, or they blink where they were copied over.
   (Replaces every BltFast onto the screen surface, gen/gen_native.py.)  The arrow is painted separately: not wanted under a finger. */
int touch_front(int* front, int x, int y, int* src, int* rect, int flags) {
    static unsigned char keep[1024 * 768 * 4];
    int* back = (int*)DAT_0074f498; int r[4], hr, drawn = 0;
    if (src == (int*)DAT_007a3d40 && t_mode > 0 && t_dlg_big && t_dlg_on()) return 0;      /* the big lines are up: only our own dot */
    if (src == (int*)DAT_007a3d40 && t_mode > 0 && (t_scene_on() || t_in_bag())) {
        if (t_held() && rect) memcpy(t_icon, rect, sizeof t_icon);
        if (t_down || (!t_arrow && !t_held())) return 0;
    }
    if (src == back && rect && t_bounds(r) && x < r[2] && x + rect[2] - rect[0] > r[0] && y < r[3] && y + rect[3] - rect[1] > r[1]
        && t_copy_rect(back, keep, 1, r[0], r[1], r[2], r[3])) { t_paint(back); drawn = 1; }
    hr = (**(code**)(*front + 0x1c))(front, x, y, src, rect, flags);
    if (drawn) t_copy_rect(back, keep, 0, r[0], r[1], r[2], r[3]);
    return hr;
}

static void t_test_dump2(int* back, const char* suffix) {      /* RUNAWAY_TOUCH_SHOT=file: keep what is about to be shown (tests) */
    static unsigned char shot[1024 * 768 * 4]; static char path[300], p2[320]; static int on = -1; void* f;
    if (on < 0) on = t_env("RUNAWAY_TOUCH_SHOT", path, sizeof path) != 0;
    sprintf(p2, "%s%s", path, suffix);
    if (on && t_copy(back, shot, 1) && (f = (void*)fopen(p2, "wb")) != 0) { fwrite(shot, t_bytes, 1024 * 768, f); fclose(f); }
}
static void t_test_dump(int* back) { t_test_dump2(back, ""); }

/* the game's "show the back buffer": flip, then bring the back buffer up to date with the screen */
int FUN_004054d0() {
    static unsigned char clean[1024 * 768 * 4];
    int* back = (int*)DAT_0074f498; int* front = (int*)DAT_007a3d44; int hr = 0, over, r[4];
    if (!DAT_00a83c8c && !t_redraw) return 0;
    over = t_bounds(r) && t_copy_rect(back, clean, 1, r[0], r[1], r[2], r[3]);
    t_redraw = 0;
    if (over) { t_paint(back); t_test_dump(back); }
    if (over || !DAT_00a83c8c || t_scale == 1) {      /* our own pictures are copied to the screen: swapping the two buffers could show an old one in between */
        hr = (**(code**)(*front + 0x14))(front, 0, back, 0, 0x01000000, 0);      /* Blt, wait */
        if (over) t_copy_rect(back, clean, 0, r[0], r[1], r[2], r[3]);      /* the picture without our drawings */
    } else {
        (**(code**)(*front + 0x2c))(front, 0, 1);      /* Flip */
        hr = (**(code**)(*back + 0x1c))(back, 0, 0, front, 0, 0x10);      /* BltFast */
    }
    { static int said; if (hr < 0 && said < 5) { said++; printf("touch: showing a picture failed %08x\n", hr); } }
    DAT_00a83c8c = 0;
    t_present();
    return hr;
}

void touch_video(int skippable, int* back) {      /* called once per video frame, after the picture is on the back surface */
    if (t_mode <= 0 || (!skippable && *(unsigned*)0x6f62f8 != 0)) return;      /* other videos the game does not allow to skip stay as they are */
    t_video_skippable = skippable; t_video_at = GetTickCount();
    if (GetTickCount() - t_video_shown < 4000) t_paint(back);
}

int touch_take_skip(void) {      /* the skip flag of the game (what its right button sets): the loops that replay the video piece by piece stop on it */
    int r = t_skip_now; t_skip_now = 0;
    if (r) *(unsigned char*)0x9d47d5 = 1;
    return r;
}
