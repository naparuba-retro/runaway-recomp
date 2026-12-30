/* The hint notebook in Runaway 2 (carnet/carnet.h): where the game's state is, and its picture.  Included by r2_touch.c. */
static int n_chapter(void) { return RT_U8(0x60945c); }
static int n_items(int* ids, int max) {
    int i, n = RT_U8(0x154af72); if (n > max) n = max;
    for (i = 0; i < n; i++) ids[i] = RT_U8(0x12b3141 + i);
    return n;
}
static int n_room(void) { return RT_U16(0xfdb7b6); }
static int n_blit(void* to, int* surf, int out) {      /* out: surface -> to; else: to (a dc) -> surface */
    void* dc = 0; static int (__stdcall *bb)(void*, int, int, int, int, void*, int, int, unsigned);
    if (!bb) *(void**)&bb = (void*)GetProcAddress(LoadLibraryA("gdi32.dll"), "BitBlt");
    if (!surf || (**(code**)(*surf + 0x44))(surf, &dc)) return 0;
    if (out) bb(to, 0, 0, 1024, 768, dc, 0, 0, 0xcc0020); else bb(dc, 0, 0, 1024, 768, to, 0, 0, 0xcc0020);
    (**(code**)(*surf + 0x68))(surf, dc);
    return 1;
}
static int n_grab(void* dc) { return n_blit(dc, RT_FRONT, 1); }
static void n_show(void* dc) {
    if (rt_scale && rt_real) { if (n_blit(dc, RT_FRONT, 0)) rt_present(); }
    else if (n_blit(dc, RT_BACK, 0)) (**(code**)(*RT_FRONT + 0x2c))(RT_FRONT, 0, 1);
}
static void n_map(int* x, int* y) { rt_to_game(x, y); }
static Carnet* n_host(void) {
    static Carnet c;
    c.game = 2; c.w = 1024; c.h = 768; c.top = rt_scale && rt_crop ? RT_CUT : 0; c.hwnd = RT_HWND; c.finger = rt_mode == 1;
    c.chapter = n_chapter; c.items = n_items; c.room = n_room; c.grab = n_grab; c.show = n_show; c.map = n_map;
    return &c;
}
/* only while the player has the hand: a scene, no video, no menu, no conversation, no question */
static int n_shown(void) { return rt_scene_on() && !rt_video_on() && !rt_dlg_on() && !rt_confirm_on && carnet_ready(n_host()); }
static void n_open(void) { if (n_shown()) { carnet_open(n_host()); rt_redraw = 1; } }
int rt_carnet_key(unsigned msg, unsigned wp, unsigned lp) {      /* from the message loop: H */
    if (msg != 0x100 || wp != 'H' || (lp & 0x40000000) || carnet_is_open()) return 0;
    if (rt_mode < 0) rt_init();
    if (!n_shown()) return 0;
    n_open(); return 1;
}
