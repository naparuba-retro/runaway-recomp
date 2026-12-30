/* The hint notebook in Runaway 1 (carnet/carnet.h): where the game's state is, and its picture.  Included by native_touch.c. */
#include "../carnet/carnet.h"
#define T_NOTE_X (t_crop_on ? 740 : 908)
void* __stdcall GetModuleHandleA(const char*);
static int n_chapter(void) { return *(unsigned char*)0x5c32cc; }
static int n_items(int* ids, int max) {
    int i, n = *(unsigned char*)0x9dcd6a; if (n > max) n = max;
    for (i = 0; i < n; i++) ids[i] = ((unsigned char*)0x809c41)[i];
    return n;
}
static int n_room(void) { return *(unsigned short*)0x6f62f8; }
static int n_blit(void* to, int* surf, int out) {      /* out: surface -> to; else: to (a dc) -> surface */
    void* dc = 0; static int (__stdcall *bb)(void*, int, int, int, int, void*, int, int, unsigned);
    if (!bb) *(void**)&bb = (void*)GetProcAddress(LoadLibraryA("gdi32.dll"), "BitBlt");
    if ((**(code**)(*surf + 0x44))(surf, &dc)) return 0;
    if (out) bb(to, 0, 0, 1024, 768, dc, 0, 0, 0xcc0020); else bb(dc, 0, 0, 1024, 768, to, 0, 0, 0xcc0020);
    (**(code**)(*surf + 0x68))(surf, dc);
    return 1;
}
static int n_grab(void* dc) { return n_blit(dc, (int*)DAT_007a3d44, 1); }
static unsigned n_keep;      /* while the notebook is up the scene is still "being played": the picture keeps its place on the screen */
static void n_show(void* dc) {
    unsigned now = GetTickCount();
    if (n_keep & 1) t_scene_at = now;
    if (n_keep & 2) t_puzzle_at = now;
    if (n_blit(dc, (int*)DAT_0074f498, 0)) touch_flip();
}
static void n_map(int* x, int* y) {
    int v[8];
    if (t_scale != 1) return;
    t_view(t_crop_on, v);
    *x = v[0] + (*x - v[4]) * v[2] / v[6]; *y = v[1] + (*y - v[5]) * v[3] / v[7];
}
static Carnet* n_host(void) {
    static Carnet c;
    c.game = 1; c.w = 1024; c.h = 768; c.top = t_scale == 1 && t_crop_on ? T_CUT : 0; c.hwnd = n_hwnd; c.finger = t_mode == 1;
    c.chapter = n_chapter; c.items = n_items; c.room = n_room; c.grab = n_grab; c.show = n_show; c.map = n_map;
    return &c;
}
/* only while the player has the hand: a scene or a puzzle, no video, no menu, no conversation */
static int n_may_open(void) {
    unsigned now = GetTickCount();
    if (now - t_video_at < 300 || now - t_menu_at < 400 || t_in_bag() || t_dlg_on()) return 0;
    if (!(now - t_scene_at < 400 || now - t_puzzle_at < 500)) return 0;
    return *(char*)0xa85980 != 0 || now - t_puzzle_at < 500;
}
static int n_shown(void) { return n_may_open() && carnet_ready(n_host()); }
static void n_open(void) {
    unsigned now = GetTickCount();
    if (!n_shown()) return;
    n_keep = (now - t_scene_at < 400 ? 1 : 0) | (now - t_puzzle_at < 500 ? 2 : 0);
    carnet_open(n_host()); t_redraw = 1;
}
