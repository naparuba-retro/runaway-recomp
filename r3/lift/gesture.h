/* The game-independent half of the touch layer: where the 16:9 picture sits on the screen, and how one finger becomes the mouse the game expects.
   Pure logic (no Windows), tested by gesture_test.c.
     tap            the pointer goes there, then a left click once the game had time to see it
     hold (0.5 s)   right click
     drag           left button held, moved, released (inventory)
   The game looks at the pointer at a low rate: a press and its release are kept apart by STEP milliseconds. */
#define GAME_W 1280
#define GAME_H 720
#define STEP 150
#define HOLD 500
#define SLOP 16

typedef struct { int x, y, w, h; } Box;
static Box letterbox(int sw, int sh) {
    Box b;
    if ((long long)sw * GAME_H > (long long)sh * GAME_W) { b.h = sh; b.w = sh * GAME_W / GAME_H; } else { b.w = sw; b.h = sw * GAME_H / GAME_W; }
    b.x = (sw - b.w) / 2; b.y = (sh - b.h) / 2;
    return b;
}
static int clampi(int v, int hi) { return v < 0 ? 0 : v > hi ? hi : v; }
static void to_game(Box b, int sx, int sy, int* gx, int* gy) {
    *gx = clampi((int)((long long)(sx - b.x) * GAME_W / b.w), GAME_W - 1);
    *gy = clampi((int)((long long)(sy - b.y) * GAME_H / b.h), GAME_H - 1);
}

enum { G_MOVE = 1, G_LDOWN, G_LUP, G_RDOWN, G_RUP };
typedef struct { int what, x, y; unsigned at; } Out;
typedef struct {
    int down, dragging, held, x0, y0, x, y; unsigned t0;
    Out q[8]; int n;      /* events still to send, in order, each no earlier than .at */
} Gesture;

static void put(Gesture* g, int what, int x, int y, unsigned at) {
    if (g->n && at < g->q[g->n - 1].at) at = g->q[g->n - 1].at;
    if (g->n < 8) { g->q[g->n].what = what; g->q[g->n].x = x; g->q[g->n].y = y; g->q[g->n].at = at; g->n++; }
}
static void click(Gesture* g, int right, int x, int y, unsigned now) {
    put(g, right ? G_RDOWN : G_LDOWN, x, y, now);
    put(g, right ? G_RUP : G_LUP, x, y, (g->n ? g->q[g->n - 1].at : now) + STEP);
}
static void finger_down(Gesture* g, int x, int y, unsigned now) {
    g->down = 1; g->dragging = g->held = 0; g->x0 = g->x = x; g->y0 = g->y = y; g->t0 = now;
    put(g, G_MOVE, x, y, now);
}
static void finger_move(Gesture* g, int x, int y, unsigned now) {
    if (!g->down || g->held) return;
    g->x = x; g->y = y;
    if (!g->dragging && (abs(x - g->x0) > SLOP || abs(y - g->y0) > SLOP)) { g->dragging = 1; put(g, G_LDOWN, g->x0, g->y0, g->t0 + STEP); }
    if (g->dragging) put(g, G_MOVE, x, y, now);
}
static void finger_up(Gesture* g, int x, int y, unsigned now) {
    if (!g->down) return;
    g->down = 0;
    if (g->held) return;
    if (g->dragging) { put(g, G_MOVE, x, y, now); put(g, G_LUP, x, y, now + STEP); return; }
    click(g, 0, g->x0, g->y0, g->t0 + STEP > now ? g->t0 + STEP : now);
}
/* call often: detects the hold, and returns the next event that is due (0 = none) */
static int gesture_next(Gesture* g, unsigned now, Out* out) {
    int i;
    if (g->down && !g->dragging && !g->held && now - g->t0 >= HOLD) { g->held = 1; click(g, 1, g->x0, g->y0, now); }
    if (!g->n || (int)(now - g->q[0].at) < 0) return 0;
    *out = g->q[0];
    for (i = 1; i < g->n; i++) g->q[i - 1] = g->q[i];
    g->n--;
    return 1;
}
