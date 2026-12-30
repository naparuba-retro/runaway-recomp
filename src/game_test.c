#include "stdafx.h"
#undef DAT_0080a480
#define DAT_0080a480 (*(undefined4*)0x0080a480)
int setup_memory(const char*); int load_raw(const char*,long,unsigned,unsigned); void* alloc_buf(unsigned); int dump_mem(const char*,unsigned,unsigned);
int printf(const char*,...); int sprintf(char*,const char*,...); int strcmp(const char*,const char*); int atoi(const char*);
#include "frontend.h"
#include "gamethread.h"
int shim_open(const char*,const char*); int shim_read(void*,int,int,int); int shim_seek(int,int,int); int shim_close(int); int shim_block_size(const char*,int);
int FUN_0040bf60(name,mode) char*name; char*mode; { return shim_open(name,mode); }
int FUN_0044ec90();
int FUN_00590700(p,size,count,f) void*p; int size; int count; int f; { return shim_read(p,size,count,f); }
int FUN_00590160(p,size,count,f) void*p; int size; int count; int f; { return shim_read(p,size,count,f); }
int FUN_005903c0(f,off,wh) int f; int off; int wh; { return shim_seek(f,off,wh); }
int FUN_0058fef0(f) int f; { return shim_close(f); }
/* Recording versions of the game's "speak a line" and "pick up an item" calls. Handlers run for real; what they
   say is collected here and shown by event_cb. Inventory = the game's own arrays: count at 0x9dcd6a,
   slot -> item at 0x809c40, item -> slot at 0x7a7180 (0 = not carried). */
static int g_say_read, g_say_k;
static struct { int speaker, group, variant, room; long roff; int color; int hero; } g_say[64]; static int g_in_414110;      /* hero: the line was queued by the hero-speech call FUN_004139b0 (not through the low-level FUN_00414110 of the narrator and the other speakers) */
int g_say_hero, g_hero_talking, g_hero_mouth; static int g_hero_line;
int g_say_color;      /* subtitle colour id of the line say_cb returned last (the game's own colour ids, see the font colour table) */ static int g_say_n, g_picked[8], g_picked_n;
static int g_speaking, g_speak_left;
unsigned fe_now_ms(void);
int FUN_004139b0(a, b, c) int a; int b; int c; {
    if (g_say_n >= 64 && g_say_read >= g_say_n) { g_say_n = 0; g_say_read = 0; g_say_k = 0; }      /* the list of lines of the running script is only a queue: reuse it once everything was spoken */
    if (g_say_n < 64) { g_say[g_say_n].speaker = a & 0xff; g_say[g_say_n].group = b & 0xffff; g_say[g_say_n].variant = c & 0xff; g_say[g_say_n].room = *(unsigned short*)0x6f62f8; g_say[g_say_n].roff = 0; g_say[g_say_n].color = (unsigned char)DAT_009514a2; g_say[g_say_n].hero = !g_in_414110; g_say_n++; }
    if (getenv("TRACE_HW")) { unsigned char* cl = (unsigned char*)0xa0e600 + ((c & 0xff) + (b & 0xffff) * 100) * 5; printf("say call %d,%d,%d at %u cell %02x %02x %02x %02x %02x"+0, a, b, c, fe_now_ms(), cl[0], cl[1], cl[2], cl[3], cl[4]), putchar(10); }
    g_speaking = 1; DAT_005ffbe0 = 1; if (g_speak_left < 3) g_speak_left = 3;      /* a line is being spoken from now on: the scripts that wait for it (while DAT_005ffbe0) wait for our sequencer */
    return 0;
}
int g_acq_on, g_acq_frame, g_acq_anim;      /* g_acq_anim: 0 before the portrait comes alive, 1 while it does, 2 after */      /* the item-taken screen (FUN_004107e0): the inventory screen with Brian's portrait coming alive */
int FUN_00409070(); int FUN_004139b0(); int FUN_004073f0();
int FUN_004107e0(item, sp, g, v, x, y, z) int item; int sp; int g; int v; int x; int y; int z; {
    unsigned char it = (unsigned char)item, *cnt = (unsigned char*)0x9dcd6a, *slot = (unsigned char*)0x809c40, *own = (unsigned char*)0x7a7180;
    static const unsigned char fr[19] = {0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51};
    int step = 0, guard = 0;
    g_acq_on = 1; g_acq_frame = 0x40; g_acq_anim = 0;
    if ((sp & 0xff) != 3) { FUN_004139b0(sp, g, v); while (DAT_005ffbe0 != 0 && guard++ < 60000) FUN_004073f0(); }      /* the first line, then wait for it (FUN_004122c0) */
    guard = 0;
    for (;;) {      /* the portrait: a frame every 60 ms (DAT_00a6912e), the item joins the bag at the 12th */
        if (DAT_00a6912e == 2) {
            if (step < 0x12) { step++; g_acq_frame = fr[step]; g_acq_anim = 1; }
            if (step == 12) {
                if (it < 200 && !own[it] && *cnt < 40) { (*cnt)++; slot[*cnt] = it; own[it] = *cnt; if (g_picked_n < 8) g_picked[g_picked_n++] = it; }
                { int snd = DAT_0067c052 == 0 ? 5 : (DAT_0067c090 == 0 ? 6 : 0); if (snd) FUN_00409070(3, 0, snd, 1, 100, 0, DAT_00691120, DAT_00691124, DAT_00691128, DAT_0080b480, DAT_0080b484, DAT_0080b488); }
            }
            DAT_00a6912e = 1;
        }
        FUN_004073f0();
        if (step > 0x11 || guard++ > 6000) { g_acq_anim = 2; break; }
    }
    if ((x & 0xff) != 3) { FUN_004139b0(x, y, z); guard = 0; while (DAT_005ffbe0 != 0 && guard++ < 60000) FUN_004073f0(); }      /* the second line */
    g_acq_on = 0; g_acq_anim = 0;
    return 0;
}
/* Recording version of the game's sound start call FUN_00409070(type, mode, channel, track, volume, loop, ...):
   type 0 = music track, 3 = sound effect. The front end plays what was requested after each event. */
static struct { int type, track, loop; } g_snd[12]; static int g_snd_n;
int FUN_00409070(type, mode, chan, track, vol, loop) int type; int mode; int chan; int track; int vol; int loop; {
    if ((type & 0xff) == 0 || (type & 0xff) == 3) { if (g_snd_n < 12) { g_snd[g_snd_n].type = type & 0xff; g_snd[g_snd_n].track = track & 0xffff; g_snd[g_snd_n].loop = loop & 0xff; g_snd_n++; } }
    return 0;
}
/* The game's frame pump (message loop + timing). Scripts call it once per frame while they wait; on the game thread
   it hands control back to the front end for one frame. If the user skipped the script, unwind with an exception. */
static volatile int g_in_job;
static int g_vid_idle;      /* a video segment ended: if the game keeps pumping without playing more, the picture is gone (text screens follow) */
static int g_say_k;       /* next line of the phrase being delivered (a phrase has 'flag byte' lines, one clip and one text record each) */
extern int shim_dlg_k, shim_dlg_n;
extern int fe_speech_busy(void), fe_speech_pending(void);
static int g_say_read, g_say_live, g_speaking;
static int g_speak_left;          /* frames left before the line started by FUN_00414110 counts as spoken */
static void trace_vid(void);
static int g_credit_dump; int shim_fopen_abs(const char* path, const char* mode); int shim_fwrite(const void* p, int n, int f); int shim_close(int f);
static int g_stage_pending;      /* speech has just ended: FUN_0043a140 (called by the loops that use it) counts it in DAT_00a83c76, nobody else does */
static void room_anim_tick(void); int FUN_00416d70(void); int FUN_00413650();
int FUN_004073f0() {
    trace_vid();
    if (g_speak_left > 0) g_speak_left--;
    if (g_speaking && g_speak_left == 0 && g_say_read >= g_say_n && !fe_speech_busy()) { if (getenv("TRACE_P")) printf("speech end: read %d n %d sqbusy %d"+0, g_say_read, g_say_n, fe_speech_busy()); g_speaking = 0; DAT_005ffbe0 = 0; DAT_005ffbeb = 0; g_stage_pending = 1; }      /* what FUN_0043a140 does when speech ends: the last clip has played */
    if (g_credit_dump && g_in_job) { static int n; if (++n % 150 == 0 && n < 1200) { char nm[64]; int fo, y, x; static unsigned char row[1024 * 3]; unsigned short* sb = (unsigned short*)(size_t)DAT_0092cfc8; sprintf(nm, "cd_%d.ppm", n); fo = shim_fopen_abs(nm, "wb"); if (fo) { shim_fwrite("P6 1024 600 255 ", 16, fo); for (y = 0; y < 600; y++) { for (x = 0; x < 1024; x++) { unsigned c = sb[y * 1024 + x]; row[x * 3] = (unsigned char)(((c >> 11) & 31) * 255 / 31); row[x * 3 + 1] = (unsigned char)(((c >> 5) & 63) * 255 / 63); row[x * 3 + 2] = (unsigned char)((c & 31) * 255 / 31); } shim_fwrite(row, 3072, fo); } shim_close(fo); } } }
    if (getenv("TRACE_LIPS") && g_speaking) { static int q; if (q++ < 60) printf("lips: f %d tick %d prog %d/%d start %d spk %d beat %d%c", DAT_005d4f91, *(unsigned char*)0x892720, DAT_00a0dbb6, DAT_00a83c14, DAT_005c32d0, DAT_005ffbe0, DAT_005ffbeb, 10); }
    if (g_in_job) { gt_pump(); if (gt_aborting()) *(volatile int*)0 = 0; }
    if (g_hero_line) {      /* the hero's mouth (FUN_00412000): every DAT_005c32d1 ticks, after three of them, the next shape of the recorded sequence */
        if (fe_speech_busy()) { if (DAT_009dce80 == 2) { DAT_009dce80 = 1; if (DAT_005c32cf >= 3) FUN_00416d70(); else DAT_005c32cf = (unsigned char)(DAT_005c32cf + 1); } }
        else { g_hero_line = 0; DAT_005c32d3 = 0; }
    }
    g_hero_talking = g_hero_line; g_hero_mouth = DAT_005c32d3;
    if (getenv("TRACE_HM") && g_hero_line) { static int nq; if (nq++ % 20 == 0) printf("hero mouth: line %d busy %d flag %d pre %d shape %d at %u"+0, g_hero_line, fe_speech_busy(), DAT_009dce80, DAT_005c32cf, DAT_005c32d3, fe_now_ms()), putchar(10); }
    room_anim_tick();
    if (g_speaking) { DAT_005ffbe0 = 1; DAT_005ffbeb = (char)fe_speech_pending(); }      /* 5ffbeb = lines still to come, as in the original (the chapter title appears when 2 remain) */                /* the speech flag is ours: the game's own counters must not end a phrase before its clips have played */
    return 0;
}
/* FUN_00408e70 builds a 3D sound position and returns a pointer to it; handlers dereference the result. */
int FUN_00408e70() { static int pos[4]; return (int)pos; }
/* Hero gestures (FUN_00435200 builds a frame sequence, FUN_00436170 plays it: forward, hold, backward). The frames are drawn by
   the front end from RESOURCE.001; here we only step through them, one game frame each. */
static volatile int g_pose_on, g_pose_pos, g_pose_frame; static int g_gseq[96], g_gn;
static void gadd(int f) { if (g_gn < 96) g_gseq[g_gn++] = f; }
static void gseq_build(int mode, int arg) {
    int i, r; g_gn = 0;
    switch (mode) {
    case 1: for (i = 0; i < 16; i++) gadd(i); for (r = 0; r < 2; r++) { for (i = 16; i < 20; i++) gadd(i); for (i = 18; i > 14; i--) gadd(i); } for (i = 14; i >= 0; i--) gadd(i); break;
    case 2: case 7: for (i = 0; i < 13; i++) gadd(i); break;
    case 3: { int hold = arg == 0xff ? 20 : arg; if (hold > 30) hold = 30; for (i = 0; i < 12; i++) gadd(i); for (i = 0; i < hold; i++) gadd(12); for (i = 11; i >= 0; i--) gadd(i); } break;
    case 4: for (i = 0; i <= 7 - arg; i++) gadd(i); break;
    case 5: case 6: for (i = 0; i <= 10 - arg; i++) gadd(i); break;
    case 8: for (i = 11; i >= 0; i--) gadd(i); break;
    case 9: for (i = 7 - arg; i >= 0; i--) gadd(i); break;
    case 10: case 11: for (i = 10 - arg; i >= 0; i--) gadd(i); break;
    default: gadd(0); break;
    }
    if (!g_gn) gadd(0);
    { static const int mp[12] = {0, 0, 1, 2, 3, 4, 5, 2, 2, 3, 4, 5}; g_pose_pos = mode >= 0 && mode < 12 ? mp[mode] : 0; }
}
int FUN_00435200(int mode, int arg) {          /* perform the gesture and keep its last pose until the next action */
    int i; gseq_build(mode, arg & 0xff); g_pose_on = 1;
    for (i = 0; i < g_gn; i++) { g_pose_frame = g_gseq[i]; { int k6; for (k6 = 0; k6 < 6; k6++) FUN_004073f0(); } }      /* one animation image per 60 ms (6 timer ticks) */
    if (g_pose_frame == 0) g_pose_on = 0;      /* a gesture that ends on its first image is over: the hero is standing again (and can talk with his own head) */
    return 0;
}
int FUN_00436170(int mode, int dur, void* cb) {   /* gesture: forward, hold for dur ticks, backward */
    int i, t; (void)cb;
    gseq_build(mode, 0); g_pose_on = 1;
    for (i = 0; i < g_gn; i++) { g_pose_frame = g_gseq[i]; { int k6; for (k6 = 0; k6 < 6; k6++) FUN_004073f0(); } }      /* one animation image per 60 ms (6 timer ticks) */
    if ((dur & 0xffff) == 0xffff) return 0;
    for (t = 0; t < (dur & 0xffff) * 6 + 2; t++) FUN_004073f0();
    for (i = g_gn - 1; i >= 0; i--) { g_pose_frame = g_gseq[i]; { int k6; for (k6 = 0; k6 < 6; k6++) FUN_004073f0(); } }      /* one animation image per 60 ms (6 timer ticks) */
    g_pose_on = 0;
    return 0;
}
/* Bink cutscene player stand-ins: the front end decodes and shows frame g_vid_frame of the named video; the game's own cutscene
   code (compiled) steps the frame numbers. */
static volatile int g_vid_on, g_vid_frame; static char g_vid_name[48], g_vid_names[8][48];      /* the game opens up to 8 videos at once (handles DAT_009515a0[n]); the one played is chosen by the handle value (slot + 1) */
static void vid_select(int h) { g_vid_idle = 0; if (h >= 1 && h <= 8 && g_vid_names[h - 1][0]) strcpy(g_vid_name, g_vid_names[h - 1]); }
extern int g_blank;
static int g_trace_n;
int g_vid_crop;      /* show only the left N pixels of the video (the credits phase of the title video) */
static void trace_vid(void) { if (g_vid_idle && ++g_vid_idle > 4) { g_vid_idle = 0; g_vid_on = 0; } if (getenv("TRACE_Q")) { static int nq; if ((nq++ % 50) == 0 && *(unsigned char*)0x5d4fa0) printf("title step %d/%d done %d t %d\n", DAT_005d4f82, DAT_005d4f88, DAT_005d4f94, *(unsigned char*)0x809c08); } if (getenv("TRACE_P")) { static int np; np++; if (g_trace_n > 0 && g_trace_n--) printf("pump %d s%d spk%d busy%d skip%d vid%d b%d a0 %d 20 %d\n", np, DAT_005ffbe0, g_speaking, fe_speech_busy(), DAT_009d47d5, g_vid_on, DAT_005ffbeb, *(unsigned char*)0x5d4fa0, *(unsigned char*)0x892720); } if (getenv("TRACE_V")) { static int n; if (g_vid_on && (n++ % 100) == 0) printf("vid %s frame %d speaking %d busy %d\n", g_vid_name, g_vid_frame, g_speaking, fe_speech_busy()); } }
static char g_local_names[8][48];
int FUN_0043a6a0(int* h, char* name) {            /* open: name = "DATAV\DATAVB01.001" */
    const char* p = name; const char* q = strrchr(name, 92); int i;
    if ((unsigned)(size_t)h < 0x9515a0u || (unsigned)(size_t)h > 0x9515c0u) { static int ln; int k = ln++ & 7; if (q) p = q + 1; for (i = 0; p[i] && p[i] != '.' && i < 20; i++) g_local_names[k][i] = p[i]; g_local_names[k][i] = '_'; if (p[i] == '.') { int j; for (j = 1; p[i + j] && j < 4; j++) g_local_names[k][i + j] = p[i + j]; g_local_names[k][i + j] = 0; } else g_local_names[k][i + 1] = 0; *h = 100 + k; return 1; }      /* a helper clip opened into a local handle (animation cut-outs): not the picture on screen */
    if (q) p = q + 1;
    { int slot = (int)(((unsigned)(size_t)h - 0x9515a0u) / 4); char* nm = g_vid_names[slot];
    for (i = 0; p[i] && p[i] != '.' && i < 20; i++) nm[i] = p[i];
    nm[i] = '_'; if (p[i] == '.') { int k; for (k = 1; p[i + k] && k < 4; k++) nm[i + k] = p[i + k]; nm[i + k] = 0; } else nm[i + 1] = 0;
    *h = slot + 1; strcpy(g_vid_name, nm); g_vid_frame = 0; printf("video open %s\n", nm); }
    return 1;
}
/* The original draws the credit panels straight onto the DirectDraw primary surface (lock, write, unlock, blit). Here the lock hands out our own
   1024x768 16-bit buffer (the game area sits 0x54 rows down); untouched pixels hold a colour key and the front end lays the rest over the video. */
unsigned short g_disp[1024 * 768]; int g_disp_on;
int FUN_00402610(int* s) { if (!g_disp_on) { int i; for (i = 0; i < 1024 * 768; i++) g_disp[i] = 0xF81F; g_disp_on = 1; } (void)s; DAT_009dccf4 = 2048; return (int)(size_t)g_disp; }
/* hero placement by the room scripts: the front end owns the hero sprite, so the script's FUN_00434c20 (put the hero at x,y facing dir) and FUN_004505f0 (walk x0,y0 -> x1,y1, facing dir) only tell it where the hero ends up */
int g_anim_room;      /* the room whose own animations run: set when its script places the hero (before that, other loops of the game wait for the timer flags the animations would eat) */
int fe_cam_lo(void) { return DAT_0083ccc0; }      /* the scene's camera limits (FUN_00434080 keeps the hero 0x1fc..0x204 from the left edge between them) */
int fe_cam_hi(void) { return DAT_0080b492; }
void fe_set_cam(int x, int y) { DAT_00691134 = (short)x; DAT_00809c34 = (short)y; }
void fe_armed(int v) { DAT_009d4499 = (char)v; }      /* DAT_009d4499: the window procedure arms it on a double click on an exit region; the exit actions then skip their opening gesture (FUN_00451e90 ...) */
int g_hero_place[9]; int g_cutscene; int g_hero_walking;      /* 1 while an intro, an entry cutscene or a chapter sequence runs: the original (DAT_00892714) draws no pointer and no top bar then */      /* valid, x, y, direction, has walk target, target x, target y */
int FUN_00434c20(x, y, dir, p4, p5) int x; int y; int dir; int p4; int p5; { (void)p4; (void)p5; g_anim_room = *(unsigned short*)0x6f62f8; g_hero_place[1] = (short)x; g_hero_place[2] = (short)y; g_hero_place[3] = dir & 7; g_hero_place[0] = 1; g_hero_place[4] = 0;
    if (DAT_0080b492 > 0) {      /* the game's own camera placement for the new hero position (FUN_00434c20: steps of 4 between the scene's limits, keeping the hero 0x1fc..0x204 right of the edge and 0x128..0x130 under the top) */
        int cx, cy, iv = (short)y - (int)(DAT_0092d9d9 >> 1);
        for (cx = DAT_0083ccc0; ((short)x - cx > 0x204) && cx < DAT_0080b492; cx += 4) {}
        for (; ((short)x - cx < 0x1fc) && DAT_0083ccc0 < cx; cx -= 4) {}
        for (cy = DAT_00a2b58c; (iv - cy > 0x130) && cy < DAT_00a2b226; cy += 4) {}
        for (; (iv - cy < 0x128) && DAT_00a2b58c < cy; cy -= 4) {}
        DAT_00691134 = (short)cx; DAT_00809c34 = (short)cy;
    }
    return 0; }
static int hero_walk(int x0, int y0, int x1, int y1, int dir, int p);
int FUN_004505f0(x0, y0, x1, y1, dir, p) int x0; int y0; int x1; int y1; int dir; int p; { return hero_walk(x0, y0, x1, y1, dir, p); }
int FUN_00454ef0(x0, y0, x1, y1, dir, p) int x0; int y0; int x1; int y1; int dir; int p; { return hero_walk(x0, y0, x1, y1, dir, p); }
int FUN_00468a40(x0, y0, x1, y1, dir, p) int x0; int y0; int x1; int y1; int dir; int p; { return hero_walk(x0, y0, x1, y1, dir, p); }
int FUN_00472650(x0, y0, x1, y1, dir, p) int x0; int y0; int x1; int y1; int dir; int p; { return hero_walk(x0, y0, x1, y1, dir, p); }
int FUN_0048b7c0(x0, y0, x1, y1, dir, p) int x0; int y0; int x1; int y1; int dir; int p; { return hero_walk(x0, y0, x1, y1, dir, p); }
extern int g_hero_walking;      /* front end: the hero is walking or a placement waits to be applied */
static int hero_walk(int x0, int y0, int x1, int y1, int dir, int p) {      /* the script's walk: it does not go on before the hero has arrived (FUN_004505f0 blocks until then) */
    int guard = 0; (void)p; if (getenv("TRACE_HW")) printf("hero_walk %d,%d -> %d,%d dir %d at %u"+0, x0, y0, x1, y1, dir, fe_now_ms()), putchar(10); if (getenv("TRACE_HW")) printf("  sheet %08x set %08x anim %d bg %08x disp %08x w %d"+0, (unsigned)DAT_00951588, (unsigned)DAT_00691198, DAT_00a85962, (unsigned)DAT_00902fa8, (unsigned)DAT_0092cfc8, DAT_007fe616), putchar(10); if (getenv("TRACE_HW")) { unsigned long long s = 0; int q; unsigned short* bg = (unsigned short*)(size_t)DAT_00902fa8; int* hd = (int*)(size_t)(DAT_00951588 + DAT_00691198); for (q = 0; q < 1520 * 300; q++) s += bg[q]; printf("  bg sum %llu, sheet head %08x %08x %08x %08x %08x %08x"+0, s, hd[0], hd[1], hd[2], hd[3], hd[4], hd[5]); putchar(10); } g_hero_place[1] = (short)x0; g_hero_place[2] = (short)y0; g_hero_place[3] = dir & 7; g_hero_place[7] = 1; g_hero_place[0] = 1;
    if (x1 != x0 || y1 != y0) { g_hero_place[4] = 1; g_hero_place[5] = (short)x1; g_hero_place[6] = (short)y1; }
    g_hero_walking = 1;
    while (g_hero_walking && guard++ < 30000) FUN_004073f0();
    return 0;
}
int FUN_00402660(int* s) { (void)s; return 0; }
int com_call() { return 0; }      /* a DirectDraw method call of the original */
static int fake_com_nop(void) { return 0; }
static void* fake_vtbl[64]; static void* fake_com_obj;
static void fake_com_init(void) { int i; for (i = 0; i < 64; i++) fake_vtbl[i] = (void*)fake_com_nop; fake_com_obj = fake_vtbl; DAT_007a3d44 = (unsigned)(size_t)&fake_com_obj; DAT_0074f498 = (unsigned)(size_t)&fake_com_obj; }
unsigned long long __allrem(unsigned al, unsigned ah, unsigned bl, unsigned bh) { long long a = (long long)(((unsigned long long)ah << 32) | al), b = (long long)(((unsigned long long)bh << 32) | bl); return (unsigned long long)(b ? a % b : 0); }      /* Ghidra: 64-bit remainder helper */
int g_vid_inset[5];
int FUN_0043a6e0(int* h, char* name) { (void)name; if ((unsigned)(size_t)h >= 0x9515a0u && (unsigned)(size_t)h <= 0x9515c0u) g_vid_names[((unsigned)(size_t)h - 0x9515a0u) / 4][0] = 0; *h = 0; g_vid_on = 0; g_vid_inset[0] = 0; g_disp_on = 0; g_vid_crop = 0; return 0; }
static int (*lab_fn(unsigned addr))(void);
static int vid_ticks_x100(void) {      /* the Bink header gives the frame rate (offsets 28 / 32: dividend / divider); every game video says 24: a frame lasts 100 * divider / dividend ticks of 10 ms (4.1667) */
    char p[400]; unsigned char hd[40]; int fh, n = 24, d = 1;
    sprintf(p, "C:/Games/Runaway - A Road Adventure/extracted/video/%s.bik", g_vid_name);
    fh = shim_fopen_abs(p, "rb");
    if (fh) { if (shim_fread(hd, 36, fh) == 36) { n = *(int*)(hd + 28); d = *(int*)(hd + 32); } shim_close(fh); }
    if (n <= 0 || d <= 0) { n = 24; d = 1; }
    return 10000 * d / n;
}
unsigned fe_now_ms(void);
static void mouth_clear_screen(void);
static int vid_play(int h, void* cb, int abortable, int start, int end, int credits) {     /* play frames start..end at the video's own rate (24 per second: 4 or 5 pumps of 10 ms) */
    int f; int per, acc = 0; vid_select(h); per = vid_ticks_x100(); g_blank = 0; if (!credits) mouth_clear_screen();
    g_vid_on = 1;
    { int (*cbf)(void) = lab_fn((unsigned)(size_t)cb); int aborted = 0;
      for (f = start < 0 ? 0 : start; f <= end && !aborted; f++) {
          g_vid_frame = f; DAT_008be210 = f; DAT_008be214 = 0; if (credits) { g_vid_crop = (f >= 0x1a4 && !*(unsigned char*)0x5c8a40) ? 520 : 0; if (!g_vid_crop && f >= 0x1a4) g_disp_on = 0; FUN_00440580(); FUN_00440850(); } { int k4, np; acc += per; np = acc / 100; acc %= 100; for (k4 = 0; k4 < np; k4++) FUN_004073f0(); }      /* a frame lasts 1/24 s = 4.1667 timer ticks (read from the file) */
          if (cbf && cbf() && abortable) aborted = 1;                  /* the scene's per-frame callback (sound cues, counters); non-zero stops this call, the caller's loop resumes from DAT_008be210 */
      }
      DAT_008be214 = 0;
      if (getenv("TRACE_VP")) printf("vid_play %s frames %d..%d aborted %d until %u\n", g_vid_name, start, end, aborted, fe_now_ms());
      if (!aborted) { DAT_008be210 = end; g_vid_idle = 1; } }      /* the segment is over: what the game draws next (text screens) must show, not the last video frame */
    return 0;
}
int FUN_0043a840(h, cb, abortable, start, flag, end, extra) int h; void* cb; int abortable; int start; int flag; int end; int extra; { (void)flag; (void)extra; if (getenv("TRACE_VP")) printf("FUN_0043a840 h=%d start=%d end=%d at %u\n", h, start, end, fe_now_ms()); return vid_play(h, cb, abortable, start, end, 0); }
int FUN_0043ac00(h, cb, abortable, start, flag, end, extra) int h; void* cb; int abortable; int start; int flag; int end; int extra; { (void)flag; (void)extra; return vid_play(h, cb, abortable, start, end, 1); }      /* the title video: the credits panels are drawn on top of every frame */
int FUN_0043aa20(int h, void* cb, int ab, int start, int flag, int end, int a7, int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15) {
    g_vid_inset[1] = a12; g_vid_inset[2] = a13; g_vid_inset[3] = a14 - a12; g_vid_inset[4] = a15 - a13; g_vid_inset[0] = 1;
    return FUN_0043a840(h, cb, ab, start, flag, end, 0);      /* the intro's variant draws into a window; we show the whole video */
}
/* intro pages (room 2010): FUN_0043db90 loads RESOURCE.A00; the game draws a frame of one of its sprite banks over the background */
static int g_w, g_h;
static volatile int g_ovl_on;
void* fopen(const char*, const char*); unsigned fwrite(const void*, unsigned, unsigned, void*); int fclose(void*); int sprintf(char*, const char*, ...);
int FUN_00433290(unsigned short a, unsigned short b) { return a <= b; }      /* sprite index check (the original shows a message box) */
int FUN_0043cef0() {
    /* the original, minus the dirty-rectangle blit to the display: restore the background under the sprite, then draw it */
    int off = ((int*)0x691140)[(unsigned char)DAT_005d4f98]; unsigned np = ((unsigned char*)0x5a66cc)[(unsigned char)DAT_005d4f98];
    if (DAT_005d4f84) FUN_004332f0(DAT_0067beec, off, np, DAT_005d4f91);
    FUN_004333c0(DAT_0067beec, off, np, DAT_005d4f91);
    DAT_005d4f84 = 0; g_ovl_on = 1;
    if (g_trace_n > 0) printf("cef0 s%d b%d\n", DAT_005ffbe0, DAT_005ffbeb);
    return 0;
}
static const unsigned short* overlay_cb(int* w, int* h, int* cx, int* cy) {
    /* while a script runs, show what the game itself draws when its screen is not the scene we loaded (title sequence, intro pages) */
    if ((g_vid_on && !g_vid_inset[0]) || !gt_running()) return 0;
    if (!g_ovl_on && (DAT_007fe616 == g_w && DAT_007fe60e == g_h)) return 0;
    *w = DAT_007fe616 ? DAT_007fe616 : 1024; *h = DAT_007fe60e ? DAT_007fe60e : 600; *cx = (short)DAT_00691134; *cy = (short)DAT_00809c34;
    return (const unsigned short*)DAT_0092cfc8;
}
int FUN_0043ae80(int h, int frame) { mouth_clear_screen(); vid_select(h); g_vid_on = 1; g_vid_frame = frame; FUN_004073f0(); return 0; }
int FUN_0043a140(int a) { (void)a; if (g_stage_pending) { g_stage_pending = 0; DAT_00a83c76 = (char)(DAT_00a83c76 + 1); } return 0; }      /* the speech tick of cutscene loops: our pump ends a line after g_speak_left frames */
int FUN_00414110(mode, group, variant, x) int mode; int group; int variant; int x; {      /* low-level "say phrase": same dialogue table as FUN_004139b0 */
    (void)x;
    if (mode == 2) return 0;                       /* 'next line of the phrase': the front end chains the lines itself */
    if (mode == 1 || mode == 0) { int n0 = g_say_n; g_in_414110 = 1; FUN_004139b0(1, group, variant); g_in_414110 = 0; if (g_say_n > n0) g_say[n0].color = x & 0xff; if (g_say_n > n0 && mode == 1) {                              /* mode 1: the record the intro pages use: room 1000's (narration) or room 2010's (the accident video) */
        long cand[4]; int k; char t[8]; int c; cand[0] = *(int*)0x80a610; cand[1] = shim_room_off(1000); cand[2] = shim_room_off(2010); cand[3] = shim_room_off(*(unsigned short*)0x6f62f8); g_say[n0].roff = cand[0];
        for (k = 0; k < 4; k++) if (cand[k] && !shim_dialog(cand[k], group, variant, t, sizeof t, &c)) { g_say[n0].roff = cand[k]; break; } } }      /* mode 1: the record of the room the game loaded (the intro pages use their own) */
    { static int tr; if (getenv("TRACE_S") && tr++ < 400) printf("speak mode %d group %d variant %d stage %d\n", mode, group, variant, DAT_00a83c76); }
    if (getenv("TRACE_S")) { char t[300]; int c, r1, r2; long ro = shim_room_off(*(unsigned short*)0x6f62f8); r1 = shim_dialog(ro, group, variant, t, 300, &c); printf("  room %d off %ld -> %d [%s]\n", *(unsigned short*)0x6f62f8, ro, r1, r1 ? "" : t); r2 = shim_dialog_global(group, variant, t, 300, &c); printf("  global -> %d [%s]\n", r2, r2 ? "" : t); printf("  game roff %d cell %04x\n", *(int*)0x80a610, *(unsigned short*)(0xa0e600 + (variant + group * 100) * 5)); }
    g_stage_pending = 0; DAT_005ffbe0 = 1; DAT_005ffbeb = 1; g_trace_n = 12; g_speak_left = 3; g_speaking = 1;      /* 5ffbeb != 0: the game's own speech counter believes more lines follow, so it never ends the phrase before our clips do */
    return 0;
}
const unsigned short* inv_screen_build(void);
/* the game's inventory screen, rebuilt when what the player carries changes; layout from the exe table at 0x5a6530 (cols, x0, y0 per item count) */
static const unsigned short* invscreen_cb(int* cols, int* x0, int* y0) {
    static unsigned key = 0xffffffffu; static const unsigned short* sf; unsigned k = 0; int n = *(unsigned char*)0x9dcd6a, i;
    for (i = 0; i <= n && i < 40; i++) k = k * 131 + ((unsigned char*)0x809c40)[i];
    k = k * 7 + (unsigned char)DAT_005c32cc; k = k * 3 + (g_acq_on ? 1000 + acq_frame() : 0);
    if (k != key || !sf) { sf = inv_screen_build(); key = k; }
    { unsigned char* t = (unsigned char*)0x5a6530 + n * 6; *cols = t[0]; *x0 = *(unsigned short*)(t + 2); *y0 = *(unsigned short*)(t + 4); }
    return sf;
}
static const unsigned short* cursor_sheet_cb(void) {      /* Resource.000 entries 112..117: the cursor and object-icon sheet of each chapter */
    static unsigned short* sheet[7]; int ch = (unsigned char)DAT_005c32cc;
    if (ch < 1 || ch > 6) ch = 1;
    if (!sheet[ch]) {
        int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb");
        if (f) {
            unsigned hd[5]; unsigned o[500], z[500]; shim_fread(hd, 0x14, f); shim_fread(o, 2000, f); shim_fread(z, 2000, f);
            sheet[ch] = (unsigned short*)alloc_buf(z[111 + ch]); shim_seek(f, o[111 + ch], 0); shim_fread(sheet[ch], z[111 + ch], f);
        }
    }
    return sheet[ch];
}
static int cursor_type_cb(int code) {
    if (getenv("TRACE_CUR")) { static int q; if (q++ < 6) { int i; printf("default verbs:"); for (i = 0; i < 12; i++) printf(" %d", ((unsigned char*)0x9d3d80)[i]); printf(" | items:"); for (i = 0; i < 12; i++) printf(" %d", ((unsigned char*)0x7a3da0)[i]); printf(" room %d code %d%c", *(unsigned short*)0x6f62f8, code, 10); } }
 int t = ((unsigned char*)0x9d3d80)[code & 255]; if (!t) t = ((unsigned char*)0x7a3da0)[code & 255]; return t; }
/* The game's own font (Resource.000 entries 125/126): glyph bitmaps with 17 grey levels, a 5-byte record per glyph {u16 offset, u8 y offset, u8 rows, u8 width},
   kerning by FUN_00412570, line width by FUN_00412c20; the same layout as FUN_00412840 (the subtitle drawer). */
static int g_font_ready;
static unsigned g_optbg[1024 * 600];
static const unsigned char g_fcols[][3] = { {255,255,255},{0,0,0},{255,223,206},{189,166,148},{140,125,107},{255,255,255},{148,174,206},{99,117,140},{66,65,66},{189,166,148},{255,223,206},{255,255,255},{0,0,0},{158,167,0},{255,124,165},{189,166,148},{255,223,206},{202,78,167},{107,189,200},{83,216,63},{57,186,240},{216,213,63},{168,128,210},{63,47,47},{242,36,103},{255,146,70},{147,188,242},{186,219,149},{193,242,36},{228,151,255},{43,237,247} };
static int font_init(void) {
    if (g_font_ready) return g_font_ready > 0;
    { int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb"); unsigned hd[5], o[500], z[500];
      if (!f) { g_font_ready = -1; return 0; }
      shim_fread(hd, 0x14, f); shim_fread(o, 2000, f); shim_fread(z, 2000, f);
      shim_seek(f, o[125], 0); shim_fread((void*)0x8be220, z[125], f); shim_seek(f, o[126], 0); shim_fread((void*)0x92da00, z[126], f); }
    g_font_ready = 1; return 1;
}
static unsigned char to_cp850(unsigned char c) {
    static const unsigned char l1[] = { 0xE9,0xE8,0xEA,0xEB,0xE0,0xE2,0xE4,0xE7,0xEE,0xEF,0xEC,0xF4,0xF6,0xF2,0xFB,0xF9,0xFC,0xC9,0xC7,0xC0,0xC8,0xCA,0xD4,0xF1,0xE5,0xE1,0xED,0xF3,0xFA,0xBF,0xA1,0 };
    static const unsigned char dos[] = { 0x82,0x8a,0x88,0x89,0x85,0x83,0x84,0x87,0x8c,0x8b,0x8d,0x93,0x94,0x95,0x96,0x97,0x81,0x90,0x80,0xb7,0xd4,0xd2,0xe0,0xa4,0x86,0xa0,0xa1,0xa2,0xa3,0xa8,0xad };
    int i; if (c == 39) return '%';      /* the game's text stores the apostrophe as '%' */
    for (i = 0; l1[i]; i++) if (l1[i] == c) return dos[i];
    return c;
}
static int font_width(const unsigned char* s) { return (int)FUN_00412c20((char*)s, 0); }
static void font_line(const unsigned char* s, int color, unsigned* rgba, int stride) {
    unsigned char pix[30 * 1024]; unsigned char* tbl = (unsigned char*)0x5a6210; int x = 0, i, w = font_width(s), x0 = 512 - w / 2, havep = 0; unsigned pd = 0; unsigned char pw = 0;
    memset(pix, 0, sizeof pix);
    for (i = 0; s[i]; i++) {
        if (s[i] == ' ') { x += 5; havep = 0; continue; }
        { unsigned char* rec = (unsigned char*)0x92da00 + tbl[s[i]] * 5; unsigned d = *(unsigned*)rec; int gw = rec[4], rows = d >> 24, yo = (d >> 16) & 0xff, r, c, nx;
          nx = havep ? (int)FUN_00412570(d, (unsigned char)gw, pd, pw, (unsigned short)x, 0) : x;
          for (r = 0; r < rows; r++) for (c = 0; c < gw; c++) {
              unsigned char v = ((unsigned char*)0x8be220)[(d & 0xffff) + r * gw + c]; int px = nx + c, py = yo + r;
              if (v < 0x11 && px >= 0 && px < 1024 && py < 30 && pix[py * 1024 + px] < v) pix[py * 1024 + px] = v;
          }
          x = nx + gw; pd = d; pw = (unsigned char)gw; havep = 1; }
    }
    { const unsigned char* cc = g_fcols[color < 31 ? color : 0]; int y, xx;
      for (y = 0; y < 30; y++) for (xx = 0; xx < 1024; xx++) { unsigned char v = pix[y * 1024 + xx], k; int sx = xx - x0 + 0; (void)sx; if (v == 0 || v >= 0x11) continue; k = v;
          { int px2 = xx + x0; if (px2 < 0 || px2 >= 1024) continue; rgba[y * stride + px2] = 0xFF000000u | ((cc[0] * k / 16) << 16) | ((cc[1] * k / 16) << 8) | (cc[2] * k / 16); } } }
}
static int text_cb(const char* latin1, int color, unsigned* rgba) {
    unsigned char buf[400], cur[400]; int n = 0, lines = 0, i, nw = 0; char* words[80]; if (!font_init()) return 0;
    for (i = 0; latin1[i] && i < 399; i++) buf[i] = to_cp850((unsigned char)latin1[i]); buf[i] = 0;
    memset(rgba, 0, 1024 * 30 * 3 * 4);
    { unsigned char* p = buf; cur[0] = 0;
      while (*p && lines < 3) {
          unsigned char* e = p; unsigned char trial[400]; int len = 0, lastsp = -1;
          for (;; ) { memcpy(trial, p, (size_t)len); trial[len] = 0; if (font_width(trial) > 900 || !p[len]) break; if (p[len] == ' ') lastsp = len; len++; }
          if (p[len] && lastsp > 0) len = lastsp;
          memcpy(cur, p, (size_t)len); cur[len] = 0; e = p + len; while (*e == ' ') e++;
          font_line(cur, color, rgba + lines * 30 * 1024, 1024); lines++; p = e; }
    }
    (void)n; (void)nw; (void)words; return lines;
}
/* ---- the options screen: Resource.000 entry 132 (background with the radio holes, knob and slider) plus labels in the second font (entries 148/149) ---- */
/* the compiler's float->int conversion helper (truncating), called by recompiled game code */
__declspec(naked) __int64 __ftol(void) {
    __asm {
        sub esp, 12
        fnstcw [esp + 8]
        mov ax, [esp + 8]
        or ax, 0C00h
        mov [esp + 10], ax
        fldcw [esp + 10]
        fistp qword ptr [esp]
        fldcw [esp + 8]
        mov eax, [esp]
        mov edx, [esp + 4]
        add esp, 12
        ret
    }
}
static double my_sin(double a) { double t = a, term = a, a2 = a * a; int k; for (k = 1; k < 9; k++) { term *= -a2 / ((2 * k) * (2 * k + 1)); t += term; } return t; }      /* |a| <= pi */
static double my_cos(double a) { return my_sin(a + 1.5707963267948966 > 3.14159265358979 ? a + 1.5707963267948966 - 6.283185307179586 : a + 1.5707963267948966); }
static int font2_ready; static unsigned g_optdot[21 * 21], g_opthandle[40 * 55];
static int font_draw(const char* latin1, int font, int color, unsigned* dst, int stride, int x, int y, int center, int first_color) {
    unsigned char s[200], * tbl = (unsigned char*)(font ? 0x5a6310 : 0x5a6210); int i, n = 0, cx, havep = 0, w; unsigned pd = 0; unsigned char pw = 0;
    for (i = 0; latin1[i] && i < 199; i++) s[n++] = font ? (unsigned char)latin1[i] : to_cp850((unsigned char)latin1[i]); s[n] = 0;      /* the UI strings are Windows-1252 (the caps font maps lower case and accents itself) */
    w = (int)FUN_00412c20((char*)s, font); cx = center ? x - w / 2 : x;
    { int xx = 0; for (i = 0; s[i]; i++) {
        const unsigned char* cc = g_fcols[(i == 0 && first_color >= 0) ? first_color : color];
        if (s[i] == ' ') { xx += ((unsigned char*)0x5a6414)[font]; havep = 0; continue; }
        { unsigned char* rec = (unsigned char*)0x92da00 + (tbl[s[i]] + font * 0xb5) * 5; unsigned d = *(unsigned*)rec; int gw = rec[4], rows = d >> 24, yo = (d >> 16) & 0xff, r, c, nx;
          unsigned char* gd = (unsigned char*)0x8be220 + font * 0xd41c;
          nx = havep ? (int)FUN_00412570(d, (unsigned char)gw, pd, pw, (unsigned short)xx, font) : xx;
          for (r = 0; r < rows; r++) for (c = 0; c < gw; c++) {
              unsigned char v = gd[(d & 0xffff) + r * gw + c]; int px = cx + nx + c, py = y + yo + r;
              if (v && v < 0x11 && px >= 0 && px < 1024 && py >= 0 && py < 600) dst[py * stride + px] = 0xFF000000u | ((cc[0] * v / 16) << 16) | ((cc[1] * v / 16) << 8) | (cc[2] * v / 16);
          }
          xx = nx + gw; pd = d; pw = (unsigned char)gw; havep = 1; } } }
    return w;
}
extern char g_save_desc[128];
#define TH_W 204
#define TH_H 120
static struct { int slot; char desc[128]; unsigned short th[TH_W * TH_H]; } g_thumbs[16]; static int g_thumb_next;
static void slot_path(char* p, int slot, const char* ext) { sprintf(p, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.%s", slot, ext); }
static void thumbs_flush(void) { int i; for (i = 0; i < 16; i++) g_thumbs[i].slot = 0; }
static int slot_info_cb(int slot, char* desc, int len) {
    char p[400]; int f; slot_path(p, slot, "sav"); f = shim_fopen_abs(p, "rb");
    if (!f) return 0; shim_close(f);
    if (desc) { char m[400]; unsigned char buf[132]; sprintf(desc, "PARTIE %d", slot); slot_path(m, slot, "meta"); f = shim_fopen_abs(m, "rb"); if (f) { if (shim_fread(buf, 128, f) == 128 && buf[0]) { int n; for (n = 0; n < 127 && n < len - 1 && buf[n]; n++) desc[n] = (char)buf[n]; desc[n] = 0; } shim_close(f); } }
    return 1;
}
static unsigned short* slot_thumb(int slot, char* desc) {
    int i; char m[400]; int f; static unsigned char hdr[128];
    for (i = 0; i < 16; i++) if (g_thumbs[i].slot == slot) { if (desc) strcpy(desc, g_thumbs[i].desc); return g_thumbs[i].th; }
    i = g_thumb_next++ & 15; g_thumbs[i].slot = 0; slot_info_cb(slot, g_thumbs[i].desc, 128);
    memset(g_thumbs[i].th, 0, sizeof g_thumbs[i].th);
    slot_path(m, slot, "meta"); f = shim_fopen_abs(m, "rb");
    if (f) { shim_fread(hdr, 128, f); shim_fread(g_thumbs[i].th, TH_W * TH_H * 2, f); shim_close(f); }
    g_thumbs[i].slot = slot; if (desc) strcpy(desc, g_thumbs[i].desc); return g_thumbs[i].th;
}
static int font_width_l1(const char* s, int font) { unsigned char t[200]; int i, n = 0; for (i = 0; s[i] && i < 199; i++) t[n++] = font ? (unsigned char)s[i] : to_cp850((unsigned char)s[i]); t[n] = 0; return (int)FUN_00412c20((char*)t, font); }
static void fill_rect(unsigned* dst, int x0, int y0, int x1, int y1, unsigned c) { int x, y; for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) dst[y * 1024 + x] = c; }
static unsigned* g_surf_ptr;
static void capture_thumb(unsigned short* th);
static void draw_slots(const int* st) {      /* the load / save / erase screens (FUN_0041f790 + FUN_0041f460): a black panel with a 4-pixel bevel taken from the background, thumbnails shown at half brightness, full brightness under the pointer, their number inside the bottom edge */
    unsigned* surf = g_surf_ptr; int k, x, y, count = 0, first = st[9] * 3, nslots = 0;
    for (y = 16; y < 584; y++) for (x = 370; x < 1008; x++) {
        unsigned p = g_optbg[y * 1024 + x]; int d = 0;
        if (x >= 374 && x < 1004 && y >= 20 && y < 580) { surf[y * 1024 + x] = 0xFF000000u; continue; }
        if (y < 20 || x < 374) d = -16; else d = 16;      /* top and left edges dark, bottom and right edges light */
        { int c, out = 0; for (c = 0; c < 3; c++) { int v = (int)((p >> (c * 8)) & 255) + d; if (v < 0) v = 0; if (v > 255) v = 255; out |= v << (c * 8); } surf[y * 1024 + x] = 0xFF000000u | (unsigned)out; }
    }
    for (k = 1; k <= 200; k++) if (slot_info_cb(k, 0, 0)) nslots++;
    count = nslots + (st[8] == 2 ? 1 : 0);
    for (k = 0; k < 12; k++) {
        int li = first + k, cx = 377 + 210 * (k % 3), cy = 23 + 139 * (k / 3), slot = 0, used = 0, hov = st[10] == li, i2, j2; char num[8]; unsigned short cur[TH_W * TH_H]; unsigned short* th = 0;
        if (li >= count) break;
        { int u = 0, s; for (s = 1; s <= 200; s++) if (slot_info_cb(s, 0, 0)) { if (u == li) { slot = s; used = 1; break; } u++; } if (!used) { for (s = 1; s <= 200; s++) if (!slot_info_cb(s, 0, 0)) { slot = s; break; } } }
        if (used) th = slot_thumb(slot, 0); else { capture_thumb(cur); th = cur; }      /* a new save shows the picture as it is now */
        for (j2 = 0; j2 < TH_H; j2++) for (i2 = 0; i2 < TH_W; i2++) {
            unsigned c = th[j2 * TH_W + i2]; unsigned r = ((c >> 11) & 31) * 255 / 31, g2 = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
            if (!hov) { r >>= 1; g2 >>= 1; b >>= 1; }
            surf[(cy + j2) * 1024 + cx + i2] = 0xFF000000u | r << 16 | g2 << 8 | b;
        }
        sprintf(num, "%d", slot); font_draw(num, 1, hov ? 2 : 3, surf, 1024, cx + 102, cy + 104, 1, -1);
    }
    if (st[9] > 0) for (y = 0; y < 14; y++) fill_rect(surf, 990 - y, 30 + y, 991 + y, 31 + y, 0xFFC3B49A);
    if (first + 12 < count) for (y = 0; y < 14; y++) fill_rect(surf, 990 - y, 566 - y, 991 + y, 567 - y, 0xFFC3B49A);
}
static const unsigned* options_cb(const int* st) {
    static unsigned* surf; static int bg_ok;
    static const char* lab[5] = { "MUSIQUE", "ANTIALIASING DES SPRITES", "Mode de d\351" "filement", "R\351" "solution Vid\351" "o", "SOUS-TITRES" };
    static const char* a1[5] = { "OUI", "OUI", "RAPIDE", "HAUTE", "OUI" }; static const char* a2[5] = { "NON", "NON", "FLUIDE", "BASSE", "NON" };
    static const char* menu[5] = { "CHARGER", "SAUVEGARDER", "EFFACER", "JOUER", "QUITTER" };
    int r, i;
    if (!font_init()) return 0;
    if (!font2_ready) {
        int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb"); unsigned hd[5], o[500], z[500];
        if (!f) return 0; shim_fread(hd, 0x14, f); shim_fread(o, 2000, f); shim_fread(z, 2000, f);
        shim_seek(f, o[148], 0); shim_fread((void*)0x8cb63c, z[148], f); shim_seek(f, o[149], 0); shim_fread((void*)0x92dd89, z[149], f);
        surf = (unsigned*)alloc_buf(1024 * 600 * 4);
        { unsigned short* bg = (unsigned short*)alloc_buf(1228800); shim_seek(f, o[132], 0); shim_fread(bg, 1228800, f);
          for (i = 0; i < 1024 * 600; i++) { unsigned c = bg[i]; g_optbg[i] = 0xFF000000u | (((c >> 11) & 31) * 255 / 31) << 16 | (((c >> 5) & 63) * 255 / 63) << 8 | ((c & 31) * 255 / 31); } }
        { int x, y;      /* lift the knob's dot and the slider's handle out of the background so they can move */
          for (y = 0; y < 21; y++) for (x = 0; x < 21; x++) g_optdot[y * 21 + x] = g_optbg[(387 + y) * 1024 + 514 + x];
          for (y = 0; y < 55; y++) for (x = 0; x < 40; x++) g_opthandle[y * 40 + x] = g_optbg[(435 + y) * 1024 + 790 + x];
          for (y = 0; y < 25; y++) for (x = 0; x < 25; x++) {      /* fill the hole from the pixels around it (bilinear between the border columns and rows) */
              unsigned l = g_optbg[(385 + y) * 1024 + 511], r = g_optbg[(385 + y) * 1024 + 537], t = g_optbg[(384) * 1024 + 512 + x], b = g_optbg[(410) * 1024 + 512 + x], v = 0; int ch;
              for (ch = 0; ch < 3; ch++) { int sh = ch * 8, hv = (int)(((l >> sh) & 255) * (24 - x) + ((r >> sh) & 255) * x) / 24, vv = (int)(((t >> sh) & 255) * (24 - y) + ((b >> sh) & 255) * y) / 24; v |= (unsigned)((hv + vv) / 2) << sh; }
              g_optbg[(385 + y) * 1024 + 512 + x] = 0xFF000000u | v; }
          for (y = 0; y < 55; y++) for (x = 0; x < 40; x++) g_optbg[(435 + y) * 1024 + 790 + x] = g_optbg[(435 + y) * 1024 + 730 + x]; }
        font2_ready = 1;
    }
    memcpy(surf, g_optbg, sizeof g_optbg); g_surf_ptr = surf;
    if (st[8] == 0) { int x, y, hx = 699 + st[6] * 18252 / 10000 - 11; double ang = (225.0 - st[5] * 270.0 / 100.0) * 3.14159265358979 / 180.0 - (st[5] < 17 ? 6.283185307179586 : 0.0); int dcx = 526 + (int)(35.7 * my_cos(ang) + (my_cos(ang) < 0 ? -0.5 : 0.5)), dcy = 434 - (int)(35.7 * my_sin(ang) + (my_sin(ang) < 0 ? -0.5 : 0.5));
      for (y = 0; y < 55; y++) for (x = 0; x < 40; x++) surf[(435 + y) * 1024 + hx + x] = g_opthandle[y * 40 + x];
      for (y = 0; y < 21; y++) for (x = 0; x < 21; x++) if ((x - 10) * (x - 10) + (y - 10) * (y - 10) <= 90) surf[(dcy - 10 + y) * 1024 + dcx - 10 + x] = g_optdot[y * 21 + x]; }
    if (st[8] != 0) draw_slots(st);
    for (r = 0; r < 5 && st[8] == 0; r++) {
        int y = 90 + r * 42 - 12;
        font_draw(lab[r], 1, 3, surf, 1024, 417, y, 0, -1);
        font_draw(a1[r], 1, st[r] ? 4 : 3, surf, 1024, 757, y, 0, -1); font_draw(a2[r], 1, st[r] ? 3 : 4, surf, 1024, 896, y, 0, -1);      /* the chosen answer is bright (3), the other one dim (4) */
        font_draw("\267", 1, st[r] ? 1 : 3, surf, 1024, 727, y, 0, -1); font_draw("\267", 1, st[r] ? 3 : 1, surf, 1024, 866, y, 0, -1);      /* the radio dot is a font glyph: lit = colour 3, dark = colour 1 */
    }
    { int dis = st[8] >= 4 ? 0x17 : 0; for (i = 0; i < 5; i++) font_draw(menu[i], 1, dis ? dis : (st[7] == i ? 2 : 3), surf, 1024, 187, 263 + i * 42 - 12, 1, dis ? -1 : 0); }
    if (st[8] == 0) {
    font_draw("G\351" "n\351" "rique", 1, st[7] == 5 ? 2 : 3, surf, 1024, 525, 321 - 12, 1, -1);
    font_draw("SAUVEGARDER CONFIGURATION", 1, st[7] == 6 ? 2 : 3, surf, 1024, 802, 333 - 12, 1, -1);
    font_draw("Configuration par d\351" "faut", 1, st[7] == 7 ? 2 : 3, surf, 1024, 802, 375 - 12, 1, -1);
    font_draw("VOLUME", 1, st[7] == 8 ? 2 : 3, surf, 1024, 525, 511 - 12, 1, -1);
    font_draw("Luminosit\351", 1, st[7] == 9 ? 2 : 3, surf, 1024, 801, 511 - 12, 1, -1);
    }
    return surf;
}
static const unsigned short* topicon_cb(int which) {      /* Resource.000 entries 127 (bag) and 130 (options): a 700x74 strip, frame 0 blank ... 5 faded in, 6 lit */
    static unsigned short* st[2]; int e = which ? 130 : 127;
    if (!st[which & 1]) {
        int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb");
        if (f) { unsigned hd[5], o[500], z[500]; shim_fread(hd, 0x14, f); shim_fread(o, 2000, f); shim_fread(z, 2000, f); st[which & 1] = (unsigned short*)alloc_buf(z[e]); shim_seek(f, o[e], 0); shim_fread(st[which & 1], z[e], f); }
    }
    return st[which & 1];
}
static int video_cb(char* name, int* frame) { if (!g_vid_on) return 0; strcpy(name, g_vid_name); *frame = g_vid_frame; return 1; }
static int inv_item_cb(int row) { return row >= 1 && row <= *(unsigned char*)0x9dcd6a ? ((unsigned char*)0x809c40)[row] : 0; }
static int pose_cb(int* pos, int* frame) { if (!g_pose_on) return 0; *pos = g_pose_pos; *frame = g_pose_frame; return 1; }
/* Frame compositor stand-in: the original redraws the scene and then consumes the 'dirty' flag the blocking loops wait on. */
int FUN_00454d80() { *(volatile unsigned char*)0x5d47c1 = 0; return 0; }
/* a few Win32 calls survive in decompiled state code; scene state changes need no waiting here */
void Sleep(unsigned long ms) { (void)ms; }
/* Ghidra intrinsics for inlined string copies */
void builtin_strncpy(char* d, const char* s, unsigned n) { unsigned i; for (i = 0; i < n; i++) d[i] = s[i]; }
void builtin_memcpy(void* d, const void* s, unsigned n) { unsigned i; for (i = 0; i < n; i++) ((char*)d)[i] = ((const char*)s)[i]; }
int rand(void);
int _rand(void) { return rand(); }   /* the game calls the CRT through the underscore name */
#include "scenes_gen.inc"
#include "handlers_gen.inc"

#define NSCENES ((int)(sizeof g_scenes / sizeof g_scenes[0]))
static int g_cur = 0;
static char g_names_path[64], g_title[64], g_archive[300];
static const char* g_start_tag = 0;

/* Run one recompiled scene loader. Returns 0 on success. */
/* Scene sizes other than 1024x600, as set by the game's own scene setup code (DAT_007fe616 = width,
   DAT_007fe60e = height). The background block holds w*h*2 bytes, which we check. */
static const struct { const char* tag; int w, h; } g_dims[] = {
    {"B01",1592,600},{"I01",2048,900},{"D09",1124,600},{"H29",1740,600},{"B02",1520,600},{"D03",1200,670},{"D05",1552,600},{"D06",1760,1200},{"D10",1536,600},{"E03",1376,600},
    {"E06",1380,600},{"E07",1372,600},{"E08",1432,600},{"E10",1880,700},{"F08",1412,600},{"F19",1460,600},
    {"F20",1380,600},{"F24",1728,600},{"F29",1740,600},{"F30",1620,600},{"F37",1444,800},{"G01",1400,760},
    {"G02",1640,800},{"G03",1520,900},{"H19",1460,600},{"H20",1380,600},{"H24",1728,600},{"H30",1620,600},
    {"H37",1444,800},{"H40",2592,600}
};
static int g_w = 1024, g_h = 600;

static int scene_dims(const char* tag, int* w, int* h) {
    int sz0 = shim_block_size(tag, 0), k;
    *w = 1024; *h = 600;
    if (sz0 == 1228800) return 0;
    for (k = 0; k < (int)(sizeof g_dims / sizeof g_dims[0]); k++)
        if (!strcmp(g_dims[k].tag, tag)) { *w = g_dims[k].w; *h = g_dims[k].h; return (*w * *h * 2 == sz0) ? 0 : 1; }
    return 1;
}

/* Story state: g_states lists, per scene, the flag bytes the scene's state function reads. */
#define NSTATES_TOTAL ((int)(sizeof g_states / sizeof g_states[0]) - 1)
static int g_val[24], g_val_scene = -1;
static int scene_state_list(int scene, int* idx, int max) {
    int k, n = 0;
    for (k = 0; k < NSTATES_TOTAL && n < max; k++) if (!strcmp(g_states[k].tag, g_scenes[scene].tag)) idx[n++] = k;
    return n;
}
static int g_force_flags;          /* browsing (PgUp/PgDn) or the T panel set story states by hand; in real play the game's own flags are authoritative */
static void apply_flags(int scene) {
    int k, idx[24], n;
    if (!g_force_flags) { if (scene != g_val_scene) { for (k = 0; k < 24; k++) g_val[k] = 0; g_val_scene = scene; } return; }
    g_force_flags = 0;
    for (k = 0; k < NSTATES_TOTAL; k++) *(unsigned char*)g_states[k].addr = 0;
    if (scene != g_val_scene) { for (k = 0; k < 24; k++) g_val[k] = 0; g_val_scene = scene; }
    n = scene_state_list(scene, idx, 24);
    for (k = 0; k < n; k++) *(unsigned char*)g_states[idx[k]].addr = (unsigned char)g_states[idx[k]].vals[g_val[k]];
}

static int room_of_tag(const char* tag) { int k, best = 0x80c; for (k = 0; g_roomtag[k].room; k++) if (!strcmp(g_roomtag[k].tag, tag) && (best == 0x80c || g_roomtag[k].room < best)) best = g_roomtag[k].room; return best; }
static int g_tables_ch; static int g_next_room, g_enter_wanted;
static const char* tag_of_room(int room);
static int g_bufs[5];          /* the game's big buffers (map, backgrounds, banks): handlers sometimes scribble over the pointers, so they are re-asserted on every scene load */
static void bufs_save(void) { g_bufs[0] = DAT_00a85968; g_bufs[1] = DAT_00902fa8; g_bufs[2] = DAT_0092cfc8; g_bufs[3] = DAT_00951588; g_bufs[4] = DAT_0067beec; }
static void bufs_restore(void) { if (!g_bufs[0]) return; DAT_00a85968 = g_bufs[0]; DAT_00902fa8 = g_bufs[1]; DAT_0092cfc8 = g_bufs[2]; DAT_00951588 = g_bufs[3]; DAT_0067beec = g_bufs[4]; }
/* what the scene's per-frame renderer (FUN_0044fef0 for the hospital rooms) draws over the background: Gina asleep and the bed's foreground */
static void scene_decorate(const char* tag) {
    if (!strcmp(tag, "B02")) { __try { FUN_004333c0(DAT_00951588, DAT_00691198, 0x13, DAT_00a85962); FUN_00432fe0(DAT_0069116c); FUN_004333c0(DAT_00951588, DAT_00691184, 1, 0); } __except (1) {} }
}
/* The inventory screen is built by the game's own code on a 1024x600 16-bit surface (DAT_0074fd04, pitch 0x800 bytes) with a backup copy (DAT_00a34c80). */
const unsigned short* inv_screen_build(void);
static int g_inv_ready;
typedef struct { unsigned code, flags; void* rec; void* addr; unsigned n; unsigned long info[15]; } XREC; typedef struct { XREC* r; void* c; } XPTRS;
__declspec(dllimport) void* __stdcall AddVectoredExceptionHandler(unsigned long, long (__stdcall *)(XPTRS*));
static long __stdcall vex(XPTRS* p) { printf("VEH code %08x at %p info %lx\n", p->r->code, p->r->addr, p->r->info[1]); return 0; }
__declspec(dllimport) int __stdcall IsBadWritePtr(void*, unsigned);
int shim_fopen_abs(const char*, const char*); int shim_fread(void*, int, int); int shim_seek(int, int, int);
static int acq_frame(void) { if (g_acq_anim == 1) return g_acq_frame; if (g_hero_talking) return g_hero_mouth & 0x3f; return g_acq_anim == 2 ? 0x51 : 0x40; }      /* the portrait frame: the animation, else the mouth shape of the line (FUN_00412000: frame = mouth shape), else the resting frame */
const unsigned short* inv_screen_build(void) {
    if (!g_inv_ready) {
        int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb"); unsigned char hd[0x14];
        if (!f) return 0;
        shim_fread(hd, 0x14, f); shim_fread((void*)0x809ca0, 2000, f); shim_fread((void*)0x92eb40, 2000, f);
        { unsigned a[] = { 0xa6a4e0, 0x92f340, 0x6bcc80, 0x6dce40, 0x7fec40, 0x8be220 }; int i; for (i = 0; i < 6; i++) printf("invb: %x +0x194b0 writable %d\n", a[i], !IsBadWritePtr((void*)(a[i] + 0x194af), 1)); }
        AddVectoredExceptionHandler(1, vex);
        if (getenv("INV_T412")) { printf("t412 start\n"); FUN_00412540(1); printf("t412 ok\n"); }
        {   /* what FUN_0040d300(1) loads, without its edge shading: the surface, the brown panel, the chapter text bank, the backup copy */
            unsigned* o = (unsigned*)0x809ca0; unsigned* z = (unsigned*)0x92eb40; int r;
            shim_seek(f, o[131], 0); shim_fread((void*)DAT_0074fd04, z[131], f);
            shim_seek(f, o[133], 0); for (r = 0; r < 576; r++) shim_fread((char*)DAT_0074fd04 + 0x6018 + r * 0x800, 0x600, f);
            shim_seek(f, o[159], 0); shim_fread((void*)0x7fec40, z[159], f);
            shim_seek(f, o[132], 0); shim_fread((void*)DAT_00a34c80, z[132], f);
        }
        g_inv_ready = 1;
    }
    __try {
        static char* portrait; static int pcnt;
        FUN_0040d300(0); FUN_0040ffe0();
        if (!portrait) {      /* Brian's portrait in the oval: a strip bank (entry 139 for the first outfit), frame 0 = resting pose */
            int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb"); unsigned* o = (unsigned*)0x809ca0; unsigned* z = (unsigned*)0x92eb40;
            portrait = (char*)alloc_buf(z[139]); shim_seek(f, o[139], 0); shim_fread(portrait, z[139], f); pcnt = 32;
        }
        if (g_acq_on && DAT_005ffbc8) FUN_00410360(DAT_005ffbc8, 0, 0x68, acq_frame()); else FUN_00410360((int)(size_t)portrait, 0, pcnt, 0);
    } __except (1) { return 0; }
    return (const unsigned short*)DAT_0074fd04;
}
static int load_scene(int i) {
    int w, h;
    bufs_restore();
    { /* the previous scene's per-object tables must not leak into this one (the scene init only writes the entries it uses) */
      memset((void*)0xa2b2a0, 0, 0x400); memset((void*)0x900860, 0, 0x2700); memset((void*)0x9d3d80, 0, 0x100); memset((void*)0x7a3da0, 0, 0x100); memset((void*)0xa69100, 0, 0x100); }
    { long ro; int ch; room_info(g_scenes[i].tag, &ro, &ch);
      if (ch != g_tables_ch && ch >= 1 && ch <= 6 && g_chapter_init[ch]) { __try { g_chapter_init[ch](); } __except (1) {} g_tables_ch = ch; } }
    if (scene_dims(g_scenes[i].tag, &w, &h)) return 1;     /* unknown size */
    apply_flags(i);
    { int k, n = w * h; unsigned char* m=(unsigned char*)DAT_00a85968; for(k=0;k<n;k++) m[k]=0; }
    DAT_007fe60e = h; DAT_007fe616 = w; { const char* tg = tag_of_room(g_next_room); DAT_006f62f8 = (unsigned short)((g_next_room && tg && !strcmp(tg, g_scenes[i].tag)) ? g_next_room : room_of_tag(g_scenes[i].tag)); } DAT_0080b490 = 0; DAT_009514a0 = 1;
    g_w = w; g_h = h;
    __try { g_scenes[i].fn(); } __except (1) { return 2; }
    /* what the scene's per-frame renderer (FUN_0044fef0 for the hospital rooms) draws over the background: Gina asleep and the bed's foreground */
    scene_decorate(g_scenes[i].tag);
    return 0;
}

static void set_music(fe_scene* out, const char* tag);
static int room_info(const char* tag, long* off, int* chapter);
static unsigned char* g_pending_vars; static unsigned g_pending_n;
static void write_vars(const unsigned char* d);
static char g_prev_tag[8];
static int entry_code_for(const char* tag);
static void sync_vals(int scene) {       /* story-state slots shown in the T panel follow the game's own flags */
    int idx[24], n = scene_state_list(scene, idx, 24), sl, v;
    for (sl = 0; sl < n; sl++) { int cur = *(unsigned char*)g_states[idx[sl]].addr; for (v = 0; v < g_states[idx[sl]].nvals; v++) if (g_states[idx[sl]].vals[v] == cur) g_val[sl] = v; }
}
static int scene_cb(int step, fe_scene* out) {
    int n, i = g_cur, k;
    if (step != 0) g_force_flags = 1;
    for (n = 0; n < NSCENES; n++) {
        if (step != 0 || n > 0) i = (i + (step < 0 ? -1 : 1) + NSCENES) % NSCENES;
        if (load_scene(i) == 0) {
            g_cur = i; g_pose_on = 0; if (g_val_scene == i) sync_vals(i);
            if (g_pending_vars) { write_vars(g_pending_vars); free(g_pending_vars); g_pending_vars = 0; }
            sprintf(g_names_path, "names/%s.tsv", g_scenes[i].tag);
            sprintf(g_title, "%s  (%d/%d)", g_scenes[i].tag, i + 1, NSCENES);
            out->frame = (unsigned short*)DAT_0092cfc8; out->map = (unsigned char*)DAT_00a85968; out->codetbl = (unsigned char*)&DAT_00ac5e20;
            sprintf(g_archive, "C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.%s", g_scenes[i].tag);
            out->w = g_w; out->h = g_h; out->names_tsv = g_names_path; out->archive = g_archive;
            for (k = 0; g_title[k] && k < 63; k++) out->title[k] = g_title[k];
            out->title[k] = 0;
            set_music(out, g_scenes[i].tag);
            out->cam_min_x = (short*)0x83ccc0; out->cam_max_x = (short*)0x80b492; out->cam_x = (short*)0x691134; out->cam_y = (short*)0x809c34;
            { long roff; int ch; unsigned short* sv = (unsigned short*)0x8fe940; unsigned short* sy = (unsigned short*)0xa67a60;
              room_info(g_scenes[i].tag, &roff, &ch);
              out->walk = (unsigned char*)0xac5d20; out->zroute = (unsigned char*)0x679e20; out->portals = (unsigned short*)0xa2c260; out->depth_idx = (unsigned char*)0xac5f20; out->depth_thr = (unsigned short*)0x9dce40; out->depth_on = (unsigned char*)0x8584a0; out->zone = (unsigned char*)0xac6020; out->light = (unsigned char*)0xa34c40; out->stand = (short*)0x5ffc00; out->hero_path = "C:/Games/Runaway - A Road Adventure/Resource/Resource.000"; out->gesture_path = "C:/Games/Runaway - A Road Adventure/Resource/Resource.001";
              out->entry_code = 0;
              out->entry_code = entry_code_for(g_scenes[i].tag);
            out->enter_pending = g_enter_wanted; g_enter_wanted = 0; g_next_room = 0;
              g_prev_tag[0] = 0;
              out->hero_group = ch <= 2 ? 0 : (ch == 3 ? 2 : 4);
              out->sc_v[0] = sv[0]; out->sc_v[1] = sv[1]; out->sc_y[0] = sy[0]; out->sc_y[1] = sy[1]; }
            return 0;
        }
    }
    return 1;
}

static int states_cb(fe_state* out, int max) {
    int idx[24], n = scene_state_list(g_cur, idx, 24), k;
    if (n > max) n = max;
    for (k = 0; k < n; k++) {
        sprintf(out[k].label, "slot %d [flag %x]", g_states[idx[k]].slot, g_states[idx[k]].addr);
        out[k].value = g_val[k]; out[k].nvals = g_states[idx[k]].nvals;
    }
    return n;
}
static int state_set(int k) {
    int idx[24], n = scene_state_list(g_cur, idx, 24);
    if (k < 0 || k >= n) return 1;
    g_val[k] = (g_val[k] + 1) % g_states[idx[k]].nvals; g_force_flags = 1;
    return load_scene(g_cur);
}

static int (*lab_fn(unsigned addr))(void) { int q; for (q = 0; g_labfn[q].addr; q++) if (g_labfn[q].addr == addr) return g_labfn[q].fn; return 0; }
#include "events_gen.inc"
#include "scale_gen.inc"
static int scene_index(const char* tag);
#include "savevars_gen.inc"
/* Save games: the scene, our story-state slots and every game variable the compiled logic writes (g_savevars). */
static void write_vars(const unsigned char* d) {
    unsigned i, o = 0, n = sizeof g_savevars / sizeof g_savevars[0];
    for (i = 0; i < n; i++) { unsigned k; for (k = 0; k < g_savevars[i].size; k++) ((unsigned char*)g_savevars[i].addr)[k] = d[o + k]; o += g_savevars[i].size; }
}
int shim_fopen_abs(const char* path, const char* mode); int shim_fwrite(const void* p, int n, int f); int shim_fread(void* p, int n, int f); int shim_close(int f);
static void capture_thumb(unsigned short* th) {      /* 204x120 picture of what is shown now (the game's own preview samples every 5th pixel) */
    int tx, ty, camx = (short)DAT_00691134, vw_ = g_w < 1024 ? g_w : 1024, vh_ = g_h < 600 ? g_h : 600; unsigned short* fr = (unsigned short*)(size_t)DAT_0092cfc8;
    if (camx < 0) camx = 0; if (camx > g_w - vw_) camx = g_w - vw_;
    for (ty = 0; ty < 120; ty++) for (tx = 0; tx < 204; tx++) { int sx = camx + tx * vw_ / 204, sy = ty * vh_ / 120; th[ty * 204 + tx] = fr ? fr[sy * g_w + sx] : 0; }
}
static int save_cb(int slot) {
    char p[400]; int f; unsigned i, n = sizeof g_savevars / sizeof g_savevars[0], tl = (unsigned)strlen(g_scenes[g_cur].tag);
    sprintf(p, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.sav", slot);
    f = shim_fopen_abs(p, "wb"); if (!f) return 1;
    shim_fwrite("RWSV1", 6, f); shim_fwrite(&tl, 4, f); shim_fwrite(g_scenes[g_cur].tag, (int)tl, f); shim_fwrite(g_val, sizeof g_val, f); shim_fwrite(&n, 4, f);
    for (i = 0; i < n; i++) shim_fwrite((void*)g_savevars[i].addr, g_savevars[i].size, f);
    shim_close(f);
    {   /* description and a 204x120 thumbnail of the picture shown now */
        char m[400]; int mf; static unsigned char hdr[128]; static unsigned short th[204 * 120]; int tx, ty, camx = (short)DAT_00691134, vw_ = g_w < 1024 ? g_w : 1024, vh_ = g_h < 600 ? g_h : 600; unsigned short* fr = (unsigned short*)(size_t)DAT_0092cfc8;
        memset(hdr, 0, sizeof hdr); strncpy((char*)hdr, g_save_desc[0] ? g_save_desc : "SAUVEGARDE RAPIDE", 127);
        if (camx < 0) camx = 0; if (camx > g_w - vw_) camx = g_w - vw_;
        capture_thumb(th); (void)camx; (void)vw_; (void)vh_; (void)fr; (void)tx; (void)ty;
        sprintf(m, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.meta", slot); mf = shim_fopen_abs(m, "wb");
        if (mf) { shim_fwrite(hdr, 128, mf); shim_fwrite(th, 204 * 120 * 2, mf); shim_close(mf); }
        { int i; for (i = 0; i < 16; i++) g_thumbs[i].slot = 0; }
    }
    return 0;
}
static int walkmode_cb(int code, int verb, int held, int* d) {      /* tables read by FUN_004328d0 when the player clicks: mode, stand point, stand heading, object anchor */
    int mode, v = verb;
    if (code < 1 || code > 200) return 1000;
    if (held) mode = *(short*)(0x900862 + (held * 0x1f + code) * 4);
    else {
        static const int order[5] = { 1, 2, 3, 4, 5 }; int i;
        if (!*(short*)(0xa2b2a0 + (v + code * 6) * 4)) for (i = 0; i < 5; i++) if (*(short*)(0xa2b2a0 + (order[i] + code * 6) * 4)) { v = order[i]; break; }
        mode = *(short*)(0xa2b2a2 + (v + code * 6) * 4);
    }
    if (getenv("HERO_TRACE")) { int q; printf("tables code %d:", code); for (q = 0; q < 6; q++) printf(" v%d a%d m%d", q, *(short*)(0xa2b2a0 + (q + code * 6) * 4), *(short*)(0xa2b2a2 + (q + code * 6) * 4)); printf("%c", 10); }
    d[0] = *(short*)(0x5ffc00 + code * 4); d[1] = *(short*)(0x5ffc02 + code * 4); d[2] = *(unsigned char*)(0xa26cc0 + code);
    d[3] = *(short*)(0x9dcdc0 + code * 4); d[4] = *(short*)(0x9dcdc2 + code * 4);
    d[5] = *(unsigned char*)(0x9dcea0 + code);      /* the exit regions that a double click leaves at once (the window procedure arms DAT_009d4499 for them) */
    return mode;
}
static int cycle_cb(int code, int is_item) { return is_item ? ((unsigned char*)0x7a3da0)[code & 255] : ((unsigned char*)0xa69100)[code & 255]; }
static int room_flags_cb(int* room, char* hex) { int i; static const char* H = "0123456789abcdef"; *room = *(unsigned short*)0x6f62f8; for (i = 0; i < 256; i++) { unsigned char b = ((unsigned char*)0x9d4400)[i]; hex[2 * i] = H[b >> 4]; hex[2 * i + 1] = H[b & 15]; } hex[512] = 0; return 0; }
void* _popen(const char*, const char*); int _pclose(void*); size_t fread(void*, size_t, size_t, void*);
/* The mouths of the people who talk in a video: the game cuts, from a companion video (DATAVxx_000), one small rectangle per mouth shape and speaker (FUN_0043b060), then draws the
   shape of the moment onto the display surface at the speaker's rectangle (FUN_0043b440); the front end lays that surface over the video. */
static struct { int n, x, y, w, h; unsigned short* px; } g_mth[16];
extern int g_disp_on; extern unsigned short g_disp[]; int FUN_00402610(int* s);
static int g_mth_drawn;
static void mouth_clear_screen(void) { if (g_mth_drawn && g_disp_on) { int i; for (i = 0; i < 1024 * 768; i++) g_disp[i] = 0xF81F; } g_mth_drawn = 0; }      /* the next video frame is drawn over the mouth patches */
static void mouth_free(void) { int i; for (i = 0; i < 16; i++) { free(g_mth[i].px); memset(&g_mth[i], 0, sizeof g_mth[i]); } }
int FUN_0043b360(base) int base; { (void)base; mouth_free(); return 1; }
int FUN_0043b060(h, n, rects, starts, ends, base) int h; int n; int rects; int starts; int ends; int base; {
    int i; (void)base; mouth_free();
    printf("mouth set: handle %d, %d speakers\n", h, n);
    for (i = 0; i < n && i < 16; i++) {
        const int* r = (const int*)(size_t)rects + i * 4; int f0 = ((const int*)(size_t)starts)[i], f1 = ((const int*)(size_t)ends)[i];
        int w = r[2] - r[0] + 1, ht = r[3] - r[1] + 1, nf = f1 - f0 + 1, k = h - 100; f0 -= 1; /* Bink frame numbers start at 1 */ char cmd[700]; void* fp; size_t fs, got = 0, ok = 0;
        printf("  speaker %d: rect %d,%d,%d,%d frames %d..%d name '%s'\n", i, r[0], r[1], r[2], r[3], f0, f1, (k >= 0 && k < 8) ? g_local_names[k] : "?");
        if (k < 0 || k > 7 || w <= 0 || ht <= 0 || nf <= 0) continue;
        fs = (size_t)w * ht * 2; g_mth[i].px = (unsigned short*)malloc(fs * nf); if (!g_mth[i].px) continue;
        sprintf(cmd, "ffmpeg -v quiet -i \"C:/Games/Runaway - A Road Adventure/extracted/video/%s.bik\" -vf crop=%d:%d:%d:%d -f rawvideo -pix_fmt rgb565le -", g_local_names[k], w, ht, r[0], r[1]);
        fp = _popen(cmd, "rb"); if (!fp) { free(g_mth[i].px); g_mth[i].px = 0; continue; }
        { int f; unsigned char* tmp = (unsigned char*)malloc(fs); for (f = 0; f < f0 + nf; f++) { got = fread(tmp, 1, fs, fp); if (got != fs) break; if (f >= f0) { memcpy((char*)g_mth[i].px + (size_t)(f - f0) * fs, tmp, fs); ok++; } } free(tmp); }
        _pclose(fp);
        g_mth[i].n = (int)ok; g_mth[i].x = r[0]; g_mth[i].y = r[1]; g_mth[i].w = w; g_mth[i].h = ht;
        printf("mouths %d: %s frames %d..%d rect %d,%d %dx%d -> %d decoded\n", i, g_local_names[k], f0, f1, r[0], r[1], w, ht, (int)ok);
    }
    return 1;
}
int FUN_0043b440(base, spk, shape) int base; int spk; int shape; {
    int j; (void)base; spk &= 0xffff; shape &= 0xffff;
    if (spk >= 16 || !g_mth[spk].px || shape >= g_mth[spk].n) return 0;
    if (!g_disp_on) FUN_00402610(0);
    g_mth_drawn = 1;
    for (j = 0; j < g_mth[spk].h; j++) { int yy = g_mth[spk].y + 84 + j; if (yy < 0 || yy >= 768) continue; memcpy(&g_disp[yy * 1024 + g_mth[spk].x], g_mth[spk].px + (size_t)(shape * g_mth[spk].h + j) * g_mth[spk].w, (size_t)g_mth[spk].w * 2); }
    return 0;
}
int FUN_00439da0(p) int p; {      /* the speech tick of the video loops: one mouth shape per mouth tick (50 ms) while the line is spoken (the line itself ends in our sequencer) */
    static int open_; (void)p;
    if (DAT_00892720 == 2) {
        if (DAT_005ffbe0) {
            if (DAT_005c32d0 > 2) { DAT_005c32d4 = FUN_00416e00(); FUN_0043b440(0, DAT_00a6912d, DAT_005c32d4); DAT_00a0dbb6 = (unsigned short)(DAT_00a0dbb6 + 1); open_ = 1; }
            else DAT_005c32d0 = (unsigned char)(DAT_005c32d0 + 1);
        } else if (open_) { open_ = 0; DAT_005c32d4 = 0; FUN_0043b440(0, DAT_00a6912d, 0); }
        DAT_00892720 = 1;
    }
    return 0;
}
int FUN_00404e90(p) int p; { (void)p; if (DAT_00892724 && DAT_0092cfc8) memset((void*)(size_t)DAT_0092cfc8, 0, 1024 * 600 * 2); return 0; }      /* blank the display surface: what the game drew there is gone until it draws again */
/* The room animations the game draws itself (so far the sleeping girl of room 2020 breathes: FUN_00450440 picks a random frame, FUN_004332f0 restores the background under it, FUN_004333c0 draws the
   frame's patches). The game draws into its own buffer (DAT_0092cfc8); here that pointer is swapped for a patch layer the front end lays over the scene, under the hero. */
unsigned short g_patch[2048 * 600]; int g_patch_on, g_patch_w;
int FUN_00450440(void); int FUN_004503c0(void); int FUN_004332f0(); int FUN_004333c0();
static void room_anim_tick(void) {
    unsigned short room = *(unsigned short*)0x6f62f8;
    if (g_anim_room && g_anim_room != room) g_anim_room = 0;      /* the room changed: its own animations stop */
    if (g_anim_room != room || (room != 0x7e4 && room != 0x7e5) || !DAT_00951588 || !DAT_00902fa8 || DAT_007fe616 > 2048) { g_patch_on = 0; return; }
    FUN_00450440(); FUN_004503c0();
    if (DAT_0074f4a0) {
        int save = DAT_0092cfc8; int i;
        if (!g_patch_on) { for (i = 0; i < 2048 * 600; i++) g_patch[i] = 0xF81F; g_patch_on = 1; }
        g_patch_w = DAT_007fe616; DAT_0092cfc8 = (int)(size_t)g_patch;
        FUN_004332f0(DAT_00951588, DAT_00691198, 0x13, DAT_00a85962); FUN_004333c0(DAT_00951588, DAT_00691198, 0x13, DAT_00a85962);
        DAT_0092cfc8 = save; DAT_0074f4a0 = 0;
    }
}
int g_blank;      /* the screen is black: between a fade-out and the next fade-in the original has blanked its display surface (FUN_00404e90) */
static void fade_wait(int p) {      /* FUN_00401d70 / FUN_00401ed0 without a palette (DAT_00a0db68 == 0): wait param+1 steps of the step flag DAT_00809c08, which the timer sets on every 10 ms tick */
    unsigned short u = 0;
    do {
        if (DAT_00809c08 == 2) { u++; DAT_00809c08 = 1; }
        if (DAT_00679e04) ((void (*)(void))(size_t)DAT_00679e04)();
        FUN_004073f0();
    } while (u <= (unsigned short)p);
}
int FUN_00401d70(p) int p; { g_blank = 1; fade_wait(p); return 0; }
int FUN_00401ed0(p) int p; { fade_wait(p); g_blank = 0; return 0; }
int FUN_0044ec90() {      /* the suburb scroll's frame (the decompiler marks it __fastcall): restore the background under the three layers, draw the picture's sprite, draw the layers at the new camera (parallax 1, 1 and 4) */
    if (DAT_005d4c4c == 0) { if (DAT_00a8597e == DAT_00691134 && DAT_00a854f8 == DAT_00809c34 && DAT_008587a8 == 0) return 0; }
    else FUN_004332f0(DAT_00951588, DAT_00691144, 0xd5, (unsigned short)DAT_005d4c50);
    FUN_00526a70(DAT_0069114c, (short)(100 - DAT_00a8597e), 200);
    FUN_00526a70(DAT_00691150, (short)(0x44c - DAT_00a8597e), 0);
    FUN_00526a70(DAT_00691148, (short)((0x26c - DAT_00a8597e) << 2), 0);
    FUN_004333c0(DAT_00951588, DAT_00691144, 0xd5, DAT_005d4c50);
    FUN_0044eb30(DAT_0069114c, (short)(100 - DAT_00691134), 200);
    FUN_0044eb30(DAT_00691150, (short)(0x44c - DAT_00691134), 0);
    FUN_0044eb30(DAT_00691148, (short)((0x26c - DAT_00691134) << 2), 0);
    if (DAT_00a8597e == DAT_00691134 && DAT_00a854f8 == DAT_00809c34) DAT_00a85988 = 0;
    else { DAT_00a85988 = 1; FUN_004324b0(); DAT_00a8597e = DAT_00691134; DAT_00a854f8 = DAT_00809c34; }
    if (DAT_005d4c4c != 0) { if (DAT_00a85988 == 0) FUN_004334b0(DAT_00951588, DAT_00691144, 0xd5, DAT_005d4c50); DAT_005d4c4c = 0; }
    FUN_004054d0();
    return 0;
}
int FUN_00416e00(void) {      /* the next mouth image of the narrator: the shape of the next letter, now and then in its wide-open variant (the decompiler lost the return value: DAT_005c32d4) */
    char c1 = ((char*)0xac5b70)[(unsigned short)DAT_0095203e];
    if (DAT_005e2278 != 0) { DAT_0095203e = DAT_0095203e + 1; DAT_005e2278 = DAT_005e2278 - 1; DAT_005c32d4 = (char)(DAT_005e226e + c1); return DAT_005c32d4; }
    if (DAT_005e226e == 0 && rand() % 5 == 0) { DAT_0095203e = DAT_0095203e + 1; DAT_005e226e = 6; DAT_005e2278 = 3; DAT_005c32d4 = (char)(c1 + 6); return DAT_005c32d4; }
    DAT_0095203e = DAT_0095203e + 1; DAT_005e226e = 0; DAT_005e2278 = 3; DAT_005c32d4 = c1; return DAT_005c32d4;
}
static void room_anim_tick(void);
static void mouth_cb(void) {      /* one game tick while no script runs: the room's own animations (80 ms flag) and the hero's mouth (every 5th tick, like the 50 ms flag of the timer) */
    static int c, an;
    if (g_anim_room && ++an >= 8) { an = 0; DAT_005ffbd8 = 2; room_anim_tick(); }
    if (!g_hero_line) { g_hero_talking = 0; return; }
    if (++c < 5) return;
    c = 0;
    if (fe_speech_busy()) { if (DAT_005c32cf >= 3) FUN_00416d70(); else DAT_005c32cf = (unsigned char)(DAT_005c32cf + 1); }
    else { g_hero_line = 0; DAT_005c32d3 = 0; }
    g_hero_talking = g_hero_line; g_hero_mouth = DAT_005c32d3;
}
static void lips_cb(const char* t, int clipx) {
    int clip = clipx & 0xffff, hero = (clipx >> 16) & 1; if (getenv("TRACE_HM")) printf("lips_cb clip %d hero %d at %u"+0, clip, hero, fe_now_ms()), putchar(10);      /* the mouth shapes recorded for the voice clip (RESOURCE.004: an index of 6000 {offset, size} then one shape per tick), read by the game's own FUN_00413650 */
    static int lf;
    (void)t;
    if (!lf) {
        lf = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.004", "rb");
        if (lf) { shim_fread((void*)0x948800, 36000, lf); DAT_009d3d78 = lf; DAT_006db2c0 = 1; }
    }
    if (!lf || clip < 0 || clip >= 6000) return;
    if (hero) {      /* the hero speaks: his own mouth slot (0), ticked in the pump like FUN_00412000 does */
        DAT_00a35fa3 = 2; DAT_005c32cf = 0; DAT_005e226c = 0; DAT_005e226d = 0; DAT_008be208 = 0; DAT_005c32d3 = 0; FUN_00413650(0, 0, clip); g_hero_line = 1; return;
    }
    g_hero_line = 0;
    DAT_00a35fa3 = 2; DAT_005c32d0 = 0; DAT_005e2278 = 0; DAT_005e226e = 0;
    FUN_00413650(1, 0, clip);
    if (getenv("TRACE_LIPS")) { int q; printf("visemes of clip %d:", clip); for (q = 0; q < 40; q++) printf(" %d", ((unsigned char*)0xac5b70)[q]); printf("%c", 10); }
}
static int erase_cb(int slot) { char p[400]; int r; sprintf(p, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.sav", slot); r = remove(p) ? 1 : 0; sprintf(p, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.meta", slot); remove(p); thumbs_flush(); return r; }
static int load_cb(int slot) {
    char p[400], tag[16], magic[6]; int f; unsigned n, tl, total = 0, i; int ti;
    sprintf(p, "C:/Games/Runaway - A Road Adventure/SAVEGAME/port_slot%d.sav", slot);
    f = shim_fopen_abs(p, "rb"); if (!f) return 1;
    if (shim_fread(magic, 6, f) != 6 || memcmp(magic, "RWSV1", 6) || shim_fread(&tl, 4, f) != 4 || tl > 8) { shim_close(f); return 1; }
    memset(tag, 0, sizeof tag); shim_fread(tag, (int)tl, f); ti = scene_index(tag);
    if (ti < 0 || shim_fread(g_val, sizeof g_val, f) != (int)sizeof g_val || shim_fread(&n, 4, f) != 4 || n != sizeof g_savevars / sizeof g_savevars[0]) { shim_close(f); return 1; }
    for (i = 0; i < n; i++) total += g_savevars[i].size;
    free(g_pending_vars); g_pending_vars = (unsigned char*)malloc(total);
    if (!g_pending_vars || shim_fread(g_pending_vars, (int)total, f) != (int)total) { shim_close(f); return 1; }
    shim_close(f);
    g_cur = ti; g_val_scene = ti; write_vars(g_pending_vars); g_pending_n = total;
    return 0;
}
static int scale_cb(int x, int y) {
    int i; const char* tag = g_scenes[g_cur].tag;
    for (i = 0; g_scale[i].tag; i++) if (!strcmp(g_scale[i].tag, tag)) {
        int ys = g_scale[i].rows, cols = g_scale[i].cols, row, col, v0, v1, f;
        if (y < 0) y = 0; if (y > 690) y = 690; row = y / ys; f = y % ys; col = cols == 1 ? 0 : x / g_scale[i].step; if (col >= cols) col = cols - 1; if (col < 0) col = 0;
        v0 = g_scale[i].v[row * cols + col]; v1 = g_scale[i].v[(row + 1) * cols + col];
        return v0 + (v1 - v0) * f / ys;
    }
    return 0;
}
static int entry_code_for(const char* tag) {
    int e;
    if (!g_prev_tag[0]) return 0;
    for (e = 0; g_events[e].tag; e++) if (!strcmp(g_events[e].tag, tag) && g_events[e].nt > 0 && !strcmp(g_events[e].targets[0], g_prev_tag)) return g_events[e].code;
    return 0;
}
int shim_music_track(const char* file, int track, long* off, long* len);
/* Music: the scene's own track if the game's code starts one for this scene, otherwise whatever already plays
   (the chapter's first track at the start). Chapter n plays from its own archive RESOURCE.M0n. */
static void set_music(fe_scene* out, const char* tag) {
    static const char* files[6] = { "RESOURCE.M01", "RESOURCE.M02", "Resource.m03", "Resource.m04", "Resource.m05", "Resource.m06" };
    static char path[400]; static int track = 11; static long off = 0, len = 0; static int have = 0;
    long roff; int chapter, k, t = track;
    room_info(tag, &roff, &chapter);
    for (k = 0; g_music[k].tag; k++) if (!strcmp(g_music[k].tag, tag)) t = g_music[k].track;
    if (!have || t != track || strcmp(path + strlen(path) - 12 > path ? path + strlen(path) - 12 : path, files[chapter - 1]) ) {
        if (!shim_music_track(files[chapter - 1], t, &off, &len)) { sprintf(path, "C:/Games/Runaway - A Road Adventure/Resource/%s", files[chapter - 1]); track = t; have = 1; }
    }
    if (have) { out->music_path = path; out->music_off = off; out->music_len = len; }
}
int shim_sfx_track(const char* file, int idx, long* off, long* len);
static int sound_cb(fe_sound* out, int max) {
    static const char* mfiles[6] = { "RESOURCE.M01", "RESOURCE.M02", "Resource.m03", "Resource.m04", "Resource.m05", "Resource.m06" };
    static const char* sfiles[6] = { "RESOURCE.S01", "RESOURCE.S02", "Resource.s03", "Resource.s04", "Resource.s05", "Resource.s06" };
    static char paths[8][400]; int i, n = 0, chapter; long roff, off, len;
    room_info(g_scenes[g_cur].tag, &roff, &chapter);
    for (i = 0; i < g_snd_n && n < max && n < 8; i++) {
        const char* f = g_snd[i].type == 3 ? sfiles[chapter - 1] : mfiles[chapter - 1];
        int r = g_snd[i].type == 3 ? shim_sfx_track(f, g_snd[i].track, &off, &len) : shim_music_track(f, g_snd[i].track, &off, &len);
        if (r) continue;
        sprintf(paths[n], "C:/Games/Runaway - A Road Adventure/Resource/%s", f);
        out[n].kind = g_snd[i].type; out[n].path = paths[n]; out[n].off = off; out[n].len = len; out[n].loop = g_snd[i].loop; n++;
    }
    g_snd_n = 0;
    return n;
}
static int scene_index(const char* tag) { int i; for (i = 0; i < NSCENES; i++) if (!strcmp(g_scenes[i].tag, tag)) return i; return -1; }

static int room_info(const char* tag, long* off, int* chapter) {
    int i; *off = 0; *chapter = 1;
    for (i = 0; g_rooms[i].tag; i++) if (!strcmp(g_rooms[i].tag, tag)) { *off = g_rooms[i].room_off; *chapter = g_rooms[i].chapter; return 1; }
    return 0;
}
static const char* tag_of_room(int room) { int i; for (i = 0; g_roomtag[i].tag; i++) if (g_roomtag[i].room == room) return g_roomtag[i].tag; return 0; }

/* Names of the carried items, in pickup order. */
static int inv_cb(char names[][48], int max) {
    int n = *(unsigned char*)0x9dcd6a, i, out = 0; long off; int ch;
    room_info(g_scenes[g_cur].tag, &off, &ch);
    for (i = 1; i <= n && out < max; i++) {
        int item = ((unsigned char*)0x809c40)[i]; const char* nm = (item >= 1 && item <= 64 && g_items[ch - 1][item - 1]) ? g_items[ch - 1][item - 1] : "?";
        sprintf(names[out++], "%s", nm);
    }
    return out;
}

/* What activating object `code` does. The scene's own handler runs for real (recompiled), except blocking ones
   (exits with transitions) which fall back to the extracted table below. Speech is recorded and shown as
   subtitle + voice. msg = "status|subtitle". */
int shim_dialog(long room_off, int g, int v, char* text, int tl, int* clip);
long shim_room_off(int room); int shim_dialog_global(int g, int v, char* text, int tl, int* clip);
static long g_job_roff;
extern int shim_dlg_k, shim_dlg_n;
extern int fe_speech_busy(void);
static int say_cb(char* text, int tl, int* clip) {      /* next hero line queued by the running script (delivered live) */
    if (g_say_read > g_say_n) { g_say_read = 0; g_say_k = 0; }
    while (g_say_read < g_say_n) {
        int i = g_say_read, r;
        if (g_say[i].speaker > 1) { g_say_read++; g_say_k = 0; continue; }
        shim_dlg_k = g_say_k;
        if (g_say[i].speaker == 0) r = shim_dialog_global(g_say[i].group, g_say[i].variant, text, tl, clip);
        else { long ro = g_say[i].roff ? g_say[i].roff : shim_room_off(g_say[i].room); if (!ro) ro = g_job_roff; r = shim_dialog(ro, g_say[i].group, g_say[i].variant, text, tl, clip); }
        shim_dlg_k = 0;
        if (r == 0) { g_say_k++; g_say_live++; g_say_color = g_say[i].color; g_say_hero = g_say[i].hero; return 1; }
        g_say_read++; g_say_k = 0;                   /* no more lines (or none at all) for this phrase */
    }
    return 0;
}
static void show_say(long roff, char* msg, int* clip) {
    char text[400]; int i;
    if (g_say_live) return;
    for (i = 0; i < g_say_n; i++) {
        if (g_say[i].speaker > 1) continue;
        if (g_say[i].speaker == 0 ? !shim_dialog_global(g_say[i].group, g_say[i].variant, text, sizeof text, clip) : !shim_dialog(roff, g_say[i].group, g_say[i].variant, text, sizeof text, clip)) { strcat(msg, "|"); strcat(msg, text); return; }
    }
}
static const char* item_name(int chapter, int item) { return (item >= 1 && item <= 64 && g_items[chapter - 1][item - 1]) ? g_items[chapter - 1][item - 1] : "?"; }
/* Is "use item on object code" a special combination in this scene? The scene's own item x object table
   (DAT_00900860) lists a reaction number per pair; 1 and 5 mean the generic refusal (the game then picks a random
   hero reaction), so only the other numbers are treated as real combinations that run the object's handler. */
static int use_allowed(const char* tag, int item, int code) {
    int k; for (k = 0; g_use[k].tag; k++) if (g_use[k].item == item && g_use[k].code == code && !strcmp(g_use[k].tag, tag)) return 1;
    return 0;
}
/* Action number of (object code, verb) or (held item, object code): the game stores it in DAT_007fec20 and calls
   (&DAT_009d3de0)[action](). Entries from 301 up are the scene's handler table, so handler index = action - 301.
   Numbers below 301 are generic hero reactions (refusals), which we do not play. Returns 0 when there is none. */
int printf(const char*,...); static int getenv_dbg(void) { return 1; }
static int action_of(const char* tag, int code, int verb, int held) {
    /* the scene's own tables, live in memory (filled by its init function): item use [(item*0x1f+code)*4], verbs [(verb+code*6)*4] */
    int a, i; (void)tag;
    if (code < 0 || code > 30) return 0;
    if (held) return *(short*)(0x900860 + (held * 0x1f + code) * 4);
    a = *(short*)(0xa2b2a0 + (verb + code * 6) * 4);
    if (!a && verb == 2) {                                  /* "act" falls back to the object's default cursor verb, then exit (4), then talk (3) */
        int order[3]; order[0] = ((unsigned char*)0x9d3d80)[code]; order[1] = 4; order[2] = 3;
        for (i = 0; i < 3 && !a; i++) if (order[i] >= 1 && order[i] <= 5) a = *(short*)(0xa2b2a0 + (order[i] + code * 6) * 4);
    }
    return a;
}
/* ---- scripts run on the game thread ---- */
static int (*g_job_h)(void); static int g_job_chapter, g_job_crashed; static unsigned short g_job_room0;
static void run_job(void) {
    g_in_job = 1;
    __try { g_job_h(); } __except (1) { if (!gt_aborting()) g_job_crashed = 1; }
    g_in_job = 0;
}
unsigned fe_now_ms(void); static int g_phase;
static void frame_tick(void) { FUN_0040ca90(); }       /* one 10 ms tick of the game's timer per pump */
/* Everything a finished script changed, turned into front-end results. Returns 0 nothing, 1 state changed, 2 scene changed. */
static int finish_job(char* msg, int* clip) {
    g_vid_on = 0; g_ovl_on = 0;
    int k, s, v, changed = 0, idx[24], n; unsigned short room1 = *(unsigned short*)0x6f62f8;
    msg[0] = 0; *clip = -1;
    if (g_job_crashed) { sprintf(msg, "script crashed"); return 0; }
    if (room1 != g_job_room0) {                                         /* the script asked for another room */
        const char* t = tag_of_room(room1); int ti = t ? scene_index(t) : -1;
        if (ti >= 0) { sprintf(msg, "EXIT to %s", t); g_cur = ti; g_next_room = room1; g_enter_wanted = 1; return 2; }
    }
    n = scene_state_list(g_cur, idx, 24);
    for (s = 0; s < n; s++) {                                           /* flags the script wrote -> our state slots */
        int cur = *(unsigned char*)g_states[idx[s]].addr;
        for (v = 0; v < g_states[idx[s]].nvals; v++) if (g_states[idx[s]].vals[v] == cur && g_val[s] != v) { g_val[s] = v; changed = 1; }
    }
    { int i, nw = g_w * g_h / 2; unsigned* a = (unsigned*)DAT_00902fa8; unsigned* b = (unsigned*)DAT_0092cfc8; for (i = 0; i < nw; i++) b[i] = a[i]; }
    scene_decorate(g_scenes[g_cur].tag);
    for (k = 0; k < g_picked_n; k++) {
        const char* nm = (g_picked[k] >= 1 && g_picked[k] <= 64 && g_items[g_job_chapter - 1][g_picked[k] - 1]) ? g_items[g_job_chapter - 1][g_picked[k] - 1] : "?";
        if (!msg[0]) sprintf(msg, "picked up %s", nm); else { strcat(msg, ", "); strcat(msg, nm); }
    }
    if (changed && !msg[0]) sprintf(msg, "story state updated");
    if (!msg[0]) sprintf(msg, "says");
    show_say(g_job_roff, msg, clip);
    return (changed || g_picked_n) ? 1 : 0;
}
static int g_chain;
/* chapter start rooms (inline in the original main loop): intro sequence, chapter loading, the chapter's starting inventory, first room */
static const struct { int room; int (*intro)(void); int chapter; int next; } g_chapter_rooms[] = {
    {4000, FUN_0043e6e0, 2, 0xfaa}, {5000, FUN_0043e880, 3, 0x13a6}, {6000, FUN_0043ebd0, 4, 0x18ce}, {7000, FUN_0043ee80, 5, 0x1b62}, {8000, FUN_0043f130, 6, 0x1fa4}, {0, 0, 0, 0}
};
static int chapter_room_job(void) {
    unsigned short r = *(unsigned short*)0x6f62f8; int k;
    for (k = 0; g_chapter_rooms[k].room; k++) if (g_chapter_rooms[k].room == r) {
        g_chapter_rooms[k].intro();
        if (*(unsigned short*)0x6f62f8 != r || *(unsigned short*)0x6f62f8 == 0xff) return 0;
        { int ch = g_chapter_rooms[k].chapter; if (g_chapter_init[ch]) g_chapter_init[ch](); if (g_chapter_start[ch]) g_chapter_start[ch](); g_tables_ch = ch; DAT_005c32cc = (char)ch; }
        DAT_006f62f8 = (unsigned short)g_chapter_rooms[k].next;
        return 0;
    }
    return 0;
}
static int newgame_job(void) {             /* what the original main loop does for a new game: room 2010 (intro), then room 2000 (chapter 1 text), then B02 */
    fake_com_init(); DAT_00a2b188 = 0xf800; DAT_00a26cec = 0x7e0; DAT_009dcd64 = 0xb;      /* RGB565 pixel masks the original reads from DirectDraw */
    DAT_006f62f8 = 2010; DAT_0080a610 = (unsigned)shim_room_off(1000); FUN_0043e160();   /* the narration pages: text and timings are in the record of room 1000 */
    { int ch0 = g_tables_ch; g_chapter_start[1](); g_tables_ch = 1; (void)ch0; }          /* new game: chapter 1 tables, flags reset, starting items */
    DAT_005c32cc = 1; FUN_0044fa50();                                                        /* title and credits over the night view of the suburb */
    DAT_006f62f8 = 2000; { int sv = DAT_00951588; DAT_00951588 = DAT_0067beec; FUN_0043e5b0(); DAT_00951588 = sv; }      /* the chapter page reads its title bitmap through the scene bank pointer, which the original aliases to the cutscene bank here */
    DAT_006f62f8 = 2020;
    return 0;
}
static int enter_cb(char* msg, int msglen, int* clip) {
    int k; int (*fn)(void) = 0; long roff; int chapter; unsigned short room = *(unsigned short*)0x6f62f8; (void)msglen;
    msg[0] = 0; *clip = -1;
    for (k = 0; g_enter[k].room; k++) if (g_enter[k].room == room) { fn = g_enter[k].fn; break; }
    if (getenv("TRACE_G")) printf("enter %s room %x: flags 9d4480=%d 9d4487=%d 9d4488=%d fn=%p\n", g_scenes[g_cur].tag, room, *(unsigned char*)0x9d4480, *(unsigned char*)0x9d4487, *(unsigned char*)0x9d4488, (void*)fn);
    if (!fn || gt_running()) return 0;
    room_info(g_scenes[g_cur].tag, &roff, &chapter);
    g_job_h = fn; g_job_roff = roff; g_job_chapter = chapter; g_job_room0 = room; g_job_crashed = 0;
    g_say_n = 0; g_say_read = 0; g_say_k = 0; g_say_live = 0; g_picked_n = 0; g_snd_n = 0; g_chain = 0;
    g_cutscene = 1; gt_set_max(6000); gt_start(run_job);
    return -2;
}
static int start_cb(char* msg, int msglen, int* clip) {
    long roff; int chapter; (void)msglen; msg[0] = 0; *clip = -1;
    room_info("B02", &roff, &chapter);
    g_job_h = newgame_job; g_job_roff = roff; g_job_chapter = chapter; g_job_room0 = 2010; g_job_crashed = 0;
    g_say_n = 0; g_say_read = 0; g_say_k = 0; g_say_live = 0; g_picked_n = 0; g_snd_n = 0; g_chain = 0;
    g_cutscene = 1; gt_set_max(9000); gt_start(run_job);
    return -2;
}
int FUN_00436300(void) {      /* fade table of the credits: 30 brightness levels x 65536 RGB565 colours (level L = L/29 of the colour); the decompiled float arguments were lost */
    unsigned short* t = (unsigned short*)(size_t)DAT_00a34c90; int L, c;
    for (L = 0; L < 30; L++) for (c = 0; c < 65536; c++) { int r = ((c >> 11) & 31) * L / 29, gg = ((c >> 5) & 63) * L / 29, b = (c & 31) * L / 29; t[L * 65536 + c] = (unsigned short)((r << 11) | (gg << 5) | b); }
    return 0;
}
static int generique_job(void) { g_credit_dump = getenv("CRED_DUMP") != 0; DAT_009d47d5 = 0; g_ovl_on = 1; FUN_004365d0(); g_ovl_on = 0; return 0; }
static int credits_cb(char* msg, int msglen, int* clip) {      /* GENERIQUE: the scrolling credits of the original (FUN_004365d0) */
    long roff; int chapter; (void)msglen; msg[0] = 0; *clip = -1;
    if (gt_running()) return 0;
    { int f = shim_fopen_abs("C:/Games/Runaway - A Road Adventure/Resource/Resource.000", "rb");      /* the credits images: entries 152 (+153) and 154 of the master index */
      if (f) { unsigned hd[5], o[500]; shim_fread(hd, 0x14, f); shim_fread(o, 2000, f); shim_close(f); *(unsigned*)0x809f04 = o[152]; *(unsigned*)0x809f00 = o[152]; } }
    room_info(g_scenes[g_cur].tag, &roff, &chapter);
    g_job_h = generique_job; g_job_roff = roff; g_job_chapter = chapter; g_job_room0 = *(unsigned short*)0x6f62f8; g_job_crashed = 0;
    g_say_n = 0; g_say_read = 0; g_say_k = 0; g_say_live = 0; g_picked_n = 0; g_snd_n = 0; g_chain = 0;
    g_cutscene = 1; gt_set_max(30000); gt_start(run_job);
    return -2;
}
static int step_cb(char* msg, int msglen, int* clip, int* result) {
    (void)msglen;
    if (gt_step()) return 1;
    {   /* the script moved the game to a room that is not an interactive scene of ours: run that room's own function (chapter intro, cutscene) */
        unsigned short r1 = *(unsigned short*)0x6f62f8; int k; int (*fn)(void) = 0;
        if (!gt_aborting() && !g_job_crashed && r1 != g_job_room0 && !tag_of_room(r1) && g_chain < 8)
            { int c2; for (c2 = 0; g_chapter_rooms[c2].room; c2++) if (g_chapter_rooms[c2].room == r1) fn = chapter_room_job; }
            if (!fn) for (k = 0; g_roomfn[k].room; k++) if (g_roomfn[k].room == r1) { fn = g_roomfn[k].fn; break; }
        if (fn) {
            g_chain++; printf("room %d: running its room function\n", r1);
            g_job_h = fn; g_job_room0 = r1; g_job_crashed = 0; g_say_n = 0; g_say_read = 0; g_say_k = 0; g_say_live = 0; g_snd_n = 0;
            g_cutscene = 1; gt_set_max(6000); gt_start(run_job);
            return 1;
        }
        g_chain = 0; g_cutscene = 0; gt_set_max(15000);
    }
    if (g_cur >= 0 && g_cur < NSCENES && !gt_aborting()) scene_decorate(g_scenes[g_cur].tag);
    { unsigned char* hr = (unsigned char*)0x8fe920; printf("hero record: heading %d frame %d x %d y %d scale %d cam %d,%d\n", hr[1], hr[2], *(short*)(hr + 3), *(short*)(hr + 5), *(unsigned short*)(hr + 0x1d), *(short*)0x691134, *(short*)0x809c34); }
    printf("script finished after %d frames%s, room %x -> %x\n", gt_frames(), gt_aborting() ? " (skipped or timed out)" : "", g_job_room0, *(unsigned short*)0x6f62f8);
    *result = finish_job(msg, clip);
    return 0;
}
static void abort_cb(void) { gt_abort(); }

static void* g_last_h;
static int event_cb(int code, int verb, char* msg, int msglen, int* clip, int held_slot) {
    g_pose_on = 0; g_vid_on = 0;
    int held = 0, action, hid;
    int k, changed = 0, result = 0, chapter; long roff; int (*h)(void) = 0; char text[400];
    (void)msglen; msg[0] = 0; *clip = -1;
    room_info(g_scenes[g_cur].tag, &roff, &chapter);
    if (held_slot > 0 && held_slot <= *(unsigned char*)0x9dcd6a) held = ((unsigned char*)0x809c40)[held_slot];
    if (code >= 200) {                                                   /* an inventory item is the target: item x item table, or the item's own verbs */
        int tgt = code - 200;
        action = held ? ((unsigned short*)0x7a3e00)[held * 0x51 + tgt] : ((unsigned short*)0x8fe540)[verb + tgt * 6];
        if (held && !action) { sprintf(msg, "USE %s on %s: it does not work", item_name(chapter, held), item_name(chapter, tgt)); return 0; }
    } else {
        action = action_of(g_scenes[g_cur].tag, code, verb, held);
        if (held && !action) { sprintf(msg, "USE %s: it does not work", item_name(chapter, held)); return 0; }
    }
    if (!action) return 0;
    if (action < 301) {                                                  /* the game's global reactions (refusals, item combinations) */
        if (action == 1 || action == 5) action = FUN_0040fc20();
        if (action > 0 && action < 301) { unsigned p = ((unsigned*)0x9d3de0)[action]; int q; for (q = 0; g_labfn[q].addr; q++) if (g_labfn[q].addr == p) { h = g_labfn[q].fn; g_last_h = (void*)h; break; } if (!h && getenv("TRACE_G")) printf("no global handler for action %d (table value %08x)\n", action, p); }
    } else {
        hid = action - 301;
        for (k = 0; g_handlers[k].tag; k++) if (!strcmp(g_handlers[k].tag, g_scenes[g_cur].tag) && g_handlers[k].code == hid) { h = g_handlers[k].fn; g_last_h = (void*)h; break; }
    }
    if (h) {
        if (gt_running()) return 0;
        g_job_h = h; g_job_roff = roff; g_job_chapter = chapter; g_job_room0 = *(unsigned short*)0x6f62f8; g_job_crashed = 0;
        g_say_n = 0; g_say_read = 0; g_say_k = 0; g_say_live = 0; g_picked_n = 0; g_snd_n = 0;
        gt_start(run_job);
        return -2;                                                      /* runs on the game thread; the front end steps it */
    }
    for (k = 0; g_events[k].tag; k++) {
        if (strcmp(g_events[k].tag, g_scenes[g_cur].tag) || g_events[k].code != hid) continue;
        if (g_events[k].nt > 0) {
            int t = scene_index(g_events[k].targets[0]);
            if (t >= 0) { sprintf(msg, "EXIT to %s", g_events[k].targets[0]); strcpy(g_prev_tag, g_scenes[g_cur].tag); g_cur = t; return 2; }
        }
        if (g_events[k].g >= 0 && g_events[k].room_off && !shim_dialog(g_events[k].room_off, g_events[k].g, g_events[k].v, text, sizeof text, clip)) {
            sprintf(msg, "says"); strcat(msg, "|"); strcat(msg, text);
        }
        return result;
    }
    return 0;
}

static int g_fresh;
void install_crash_handler(void);
int main(int argc, char** argv) {
    install_crash_handler();
    fe_options opt; int a; const char* selftest = 0;
    opt.credits_cb = credits_cb; opt.start_cb = 0; opt.highlight = 0; opt.hover_mode = 0; opt.script = 0; opt.scene_cb = scene_cb; opt.states_cb = states_cb; opt.state_set = state_set; opt.event_cb = event_cb; opt.step_cb = step_cb; opt.pose_cb = pose_cb; opt.enter_cb = enter_cb; opt.inv_item_cb = inv_item_cb; opt.overlay_cb = overlay_cb; opt.topicon_cb = topicon_cb; opt.options_cb = options_cb; opt.text_cb = text_cb; opt.cursor_sheet_cb = cursor_sheet_cb; opt.cursor_type_cb = cursor_type_cb; opt.invscreen_cb = invscreen_cb; opt.say_cb = say_cb; opt.save_cb = save_cb; opt.load_cb = load_cb; opt.erase_cb = erase_cb; opt.lips_cb = lips_cb; opt.mouth_cb = mouth_cb; opt.cycle_cb = cycle_cb; opt.room_flags_cb = room_flags_cb; opt.walkmode_cb = walkmode_cb; opt.slot_info_cb = slot_info_cb; opt.video_cb = video_cb; opt.video_dir = "C:/Games/Runaway - A Road Adventure/extracted/video"; opt.scale_cb = scale_cb; opt.abort_cb = abort_cb; opt.sound_cb = sound_cb; opt.inv_cb = inv_cb; opt.audio_dir = "C:/Games/Runaway - A Road Adventure/extracted/audio";
    for (a = 1; a < argc; a++) {
        if (!strcmp(argv[a], "--highlight")) opt.highlight = 1;
        else if (!strcmp(argv[a], "--hover")) opt.hover_mode = 1;
        else if (!strcmp(argv[a], "--newgame")) opt.start_cb = start_cb;
        else if (!strcmp(argv[a], "--timeline") && a + 1 < argc) opt.timeline = argv[++a];
        else if (!strcmp(argv[a], "--statelog") && a + 1 < argc) opt.statelog = argv[++a];
        else if (!strcmp(argv[a], "--capture") && a + 1 < argc) opt.capture = argv[++a];
        else if (!strcmp(argv[a], "--framelog") && a + 1 < argc) opt.framelog = argv[++a];
        else if (!strcmp(argv[a], "--until") && a + 1 < argc) opt.until_ms = (unsigned)atoi(argv[++a]);
        else if (!strcmp(argv[a], "--iso")) opt.iso = 1;
        else if (!strcmp(argv[a], "--ffwd") && a + 1 < argc) opt.ffwd = (unsigned)atoi(argv[++a]);      /* run on the virtual clock up to this game time (ms), then in real time with pictures */
        else if (!strcmp(argv[a], "--fast")) opt.fast = 1;      /* virtual clock: 10 ms of game time per loop pass, no drawing: a 2 minute narration runs in seconds */
        else if (!strcmp(argv[a], "--phase") && a + 1 < argc) g_phase = atoi(argv[++a]);      /* ticks the game's timer has already counted when the new game starts (its free-running counters have this phase) */
        else if (!strcmp(argv[a], "--fresh")) g_fresh = 1;
        else if (!strcmp(argv[a], "--script") && a + 1 < argc) opt.script = argv[++a];
        else if (!strcmp(argv[a], "--scene") && a + 1 < argc) g_start_tag = argv[++a];
        else if (!strcmp(argv[a], "--selftest") && a + 1 < argc) selftest = argv[++a];
    }
    if (setup_memory("C:/Games/Runaway - A Road Adventure/Runaway.exe")) return 1;
    load_raw("C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.003", 0, 0x141, 0x8587c0);
    load_raw("C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.003", 0x141, 0xff4, 0x80a480);
    /* Scene loaders index this table with room ids from different ranges. We do not use the navigation
       data yet, so point every entry at a small known-good record (room 0x80c: 0 names, 36 path records). */
    { int k; for (k = 0; k < 1021; k++) ((unsigned*)0x80a480)[k] = 609286; }
    *(unsigned char*)0x892724 = 1;                       /* the game is "active": its timer callback runs */
    gt_init(frame_tick, 15000);
    if (g_fresh) { __try { g_chapter_init[1](); g_chapter_start[1](); } __except (1) {} g_tables_ch = 1; }
    DAT_00902fa8 = (int)alloc_buf(0x407400); DAT_0092cfc8 = (int)alloc_buf(0x407400);
    DAT_00951588 = (int)alloc_buf(0x1000000); DAT_0067beec = (int)alloc_buf(0x2200000); DAT_00a85968 = (int)alloc_buf(0x25df50); DAT_0074fd04 = (int)alloc_buf(0x400000); DAT_00a34c80 = (int)alloc_buf(0x400000); bufs_save();
    if (g_start_tag) { for (a = 0; a < NSCENES; a++) if (!strcmp(g_scenes[a].tag, g_start_tag)) g_cur = a; }
    if (argc > 1 && !strcmp(argv[1], "--statediff")) {
        /* for every scene state slot and value: how many pixels and hotspot codes differ from the default state */
        unsigned short* base = (unsigned short*)alloc_buf(0x407400); unsigned char basecodes[256]; int s, k, v;
        for (s = 0; s < NSCENES; s++) {
            int idx[24], n = scene_state_list(s, idx, 24);
            if (!n) continue;
            for (k = 0; k < 24; k++) g_val[k] = 0;
            g_val_scene = -1;
            if (load_scene(s)) continue;
            { int i, px = g_w * g_h; unsigned short* f = (unsigned short*)DAT_0092cfc8; for (i = 0; i < px; i++) base[i] = f[i]; for (i = 0; i < 256; i++) basecodes[i] = ((unsigned char*)&DAT_00ac5e20)[i]; }
            for (k = 0; k < n; k++) {
                for (v = 1; v < g_states[idx[k]].nvals; v++) {
                    int i, px = g_w * g_h, dpx = 0, dc = 0; unsigned short* f;
                    for (i = 0; i < 24; i++) g_val[i] = 0;
                    g_val[k] = v;
                    if (load_scene(s)) { printf("%s slot %d val %d: load failed\n", g_scenes[s].tag, g_states[idx[k]].slot, v); continue; }
                    f = (unsigned short*)DAT_0092cfc8;
                    for (i = 0; i < px; i++) if (f[i] != base[i]) dpx++;
                    for (i = 0; i < 256; i++) if (((unsigned char*)&DAT_00ac5e20)[i] != basecodes[i]) dc++;
                    printf("%s slot %d val %d: %d pixels, %d codes changed\n", g_scenes[s].tag, g_states[idx[k]].slot, v, dpx, dc);
                }
            }
        }
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "--invscreen")) {         /* dump the inventory screen the game's own code builds: --invscreen out.raw [chapter] */
        int ch = argc > 3 ? atoi(argv[3]) : 1; g_cur = 0; printf("inv: loading scene\n"); if (load_scene(0)) return 1;
        printf("inv: chapter init\n"); if (g_chapter_init[ch]) g_chapter_init[ch]();
        if (g_chapter_start[ch]) g_chapter_start[ch](); DAT_005c32cc = (char)ch;
        printf("inv: build\n");
        { const unsigned short* sf = inv_screen_build(); printf("inv screen %s, items %d\n", sf ? "built" : "FAILED", *(unsigned char*)0x9dcd6a); if (sf) dump_mem(argv[2], (unsigned)(size_t)sf, 1024 * 600 * 2); }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--cursors")) {
        int sc, c;
        for (sc = 0; sc < NSCENES; sc++) { if (argc > 2 && strcmp(argv[2], g_scenes[sc].tag)) continue; g_cur = sc; if (load_scene(sc)) continue; { int cc, vv; for (cc = 1; cc < 30; cc++) { int any = 0; for (vv = 1; vv < 6; vv++) if (*(short*)(0xa2b2a0 + (vv + cc * 6) * 4)) any = 1; if (any) { printf("%s code %d verbs:", g_scenes[sc].tag, cc); for (vv = 1; vv < 6; vv++) printf(" %d", *(short*)(0xa2b2a0 + (vv + cc * 6) * 4)); printf("\n"); } } } printf("%s cursors:", g_scenes[sc].tag); for (c = 1; c < 30; c++) printf(" %d=%d/%d", c, ((unsigned char*)0x9d3d80)[c], ((unsigned char*)0x7a3da0)[c]); printf("\n"); }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--itemtable")) {
        int it, v;
        __try { g_chapter_init[1](); } __except (1) {}
        for (it = 1; it <= 29; it++) { printf("item %d verbs:", it); for (v = 0; v < 6; v++) printf(" %d", ((unsigned short*)0x8fe540)[v + it * 6]); printf("  | with:"); for (v = 1; v <= 29; v++) { int a = ((unsigned short*)0x7a3e00)[it * 0x51 + v]; if (a) printf(" %d->%d", v, a); } printf("\n"); }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--handlertest")) {
        /* run every (scene, object, verb) handler to the end on the game thread and report the slow or stuck ones */
        int s, code, verb, total = 0, stuck = 0, slow = 0;
        for (s = 0; s < NSCENES; s++) {
            if (argc > 2 && strcmp(argv[2], g_scenes[s].tag)) continue;
            for (code = 1; code < 100; code++) for (verb = 1; verb <= (getenv("USE") ? 82 : 2); verb++) {
                char msg[640]; int clip, r, res, f; int held = verb > 2 ? verb - 2 : 0, vb = verb > 2 ? 2 : verb;
                g_cur = s; if (getenv("ROOM")) g_next_room = (int)strtol(getenv("ROOM"), 0, 0); if (load_scene(s)) goto nextscene;
                *(unsigned char*)0x9dcd6a = held ? 1 : 0; ((unsigned char*)0x809c40)[1] = (unsigned char)held; { int q; for (q = 0; q < 96; q++) ((unsigned char*)0x7a7180)[q] = 0; if (held) ((unsigned char*)0x7a7180)[held] = 1; }
                if (!action_of(g_scenes[s].tag, code, vb, held)) continue;
                if (getenv("TRACE_H")) printf("run %s %d %d\n", g_scenes[s].tag, code, verb);
                r = event_cb(code, vb, msg, sizeof msg, &clip, held ? 1 : 0);
                if (r != -2) continue;
                total++;
                while (step_cb(msg, sizeof msg, &clip, &res)) {}
                { static int map0; if (!map0) map0 = DAT_00a85968; if (DAT_00a85968 != map0) { printf("MAPPTR CORRUPT after %s %d %d (item %d): %08x" "\n", g_scenes[s].tag, code, vb, held, DAT_00a85968); DAT_00a85968 = map0; } }
                if (getenv("TRACE_M")) printf("RES %s %d %d item %d -> %d %s\n", g_scenes[s].tag, code, vb, held, res, msg);
                f = gt_frames();
                if (gt_aborting()) { stuck++; printf("STUCK %s code %d verb %d (%d frames) handler %p\n", g_scenes[s].tag, code, verb, f, g_last_h); }
                else if (f > 300) { slow++; printf("SLOW  %s code %d verb %d (%d frames)\n", g_scenes[s].tag, code, verb, f); }
            }
            nextscene:;
        }
        printf("handlertest: %d blocking handlers run, %d stuck, %d slow\n", total, stuck, slow);
        return 0;
    }
    if (selftest) {
        int ok = 0, skipped = 0, crashed = 0; char p[300];
        for (a = 0; a < NSCENES; a++) {
            int r;
            printf("loading %s ...\n", g_scenes[a].tag);
            r = load_scene(a);
            if (r == 0) {
                printf("DEPTH %s on %d thr0 %d thr1 %d\n", g_scenes[a].tag, *(unsigned char*)0x8584a0, ((unsigned short*)0x9dce40)[0], ((unsigned short*)0x9dce40)[1]);
                { unsigned short*u=(unsigned short*)0x8fe940,*y=(unsigned short*)0xa67a60,*x=(unsigned short*)0x9dcd80,*z=(unsigned short*)0xa2c240; float*f=(float*)0xa0db40,*g=(float*)0x892760;
                  printf("PERSP %s sc %d %d y %d %d x %d %d z %d %d f %g %g g %g %g hero %d,%d %d,%d stand %d,%d %d,%d\n", g_scenes[a].tag, u[0],u[1],y[0],y[1],x[0],x[1],z[0],z[1],f[0],f[1],g[0],g[1], *(short*)0x92d9c3,*(short*)0x92d9c5,*(short*)0x8fe923,*(short*)0x8fe925,((short*)0x5ffc00)[4],((short*)0x5ffc00)[5],((short*)0x5ffc00)[8],((short*)0x5ffc00)[9]); }
                ok++; sprintf(p, "%s/%s_map.bin", selftest, g_scenes[a].tag); dump_mem(p, DAT_00a85968, g_w * g_h);
                sprintf(p, "%s/%s_bg.bin", selftest, g_scenes[a].tag); dump_mem(p, DAT_00902fa8, g_w * g_h * 2);
            } else if (r == 1) skipped++; else { crashed++; printf("%s: CRASH in loader\n", g_scenes[a].tag); }
        }
        printf("selftest: %d loaded, %d skipped (size), %d crashed, of %d\n", ok, skipped, crashed, NSCENES);
        return 0;
    }
    if (g_phase > 0) { int i; DAT_00892724 = 1; for (i = 0; i < g_phase; i++) FUN_0040ca90(); }
    return fe_run(&opt);
}
