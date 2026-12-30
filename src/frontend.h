/* Portable front end (SDL2): display, pointer/touch input, zone highlight, scene switching.
   No Windows headers here, so the same file builds on Linux (Steam Deck). */
#ifndef FRONTEND_H
#define FRONTEND_H

typedef struct {
    const unsigned short *frame;   /* w*h RGB565, the game's present buffer */
    const unsigned char  *map;     /* w*h hotspot ids */
    const unsigned char  *codetbl; /* 256 entries: id -> object code */
    int w, h;
    const char *archive;           /* RESOURCE.<tag> path, used to decode the scene sprites */
    const char *names_tsv;         /* code<TAB>verb0<TAB>...<TAB>verb4 per line */
    const char *music_path;        /* raw 16-bit stereo 16 kHz track inside a chapter music archive; NULL = keep playing */
    long music_off, music_len;
    short *cam_min_x, *cam_max_x;  /* the scene's own horizontal scroll limits (DAT_0083ccc0 / DAT_0080b492); may be NULL */
    short *cam_x, *cam_y;          /* the game's own scroll variables (read while a script runs, written when it starts); may be NULL */
    const unsigned char *walk;     /* 256 entries, indexed by hotspot map id: nonzero = the hero can walk there */
    const unsigned char *zroute;   /* the game's zone route table (0x679e20): [(from * 21 + to) * 19 + k] = k-th next zone; NULL when not available */
    const unsigned short *portals; /* zone-to-zone doorway candidates (0xa2c260): [((from * 21 + to) * 20 + i) * 2] = x, y, ended by 0xffff */
    const short *stand;            /* per object code: x,y of the point the hero walks to before acting (0,0 = none) */
    const unsigned char *zone;     /* 256 entries by map id: light zone (0 = none); zone z lights the hero with light[z*3..z*3+2] percent RGB */
    const unsigned char *light;
    int enter_pending;             /* we arrived through an exit: the scene's own entry script should run (see enter_cb) */
    int entry_code;                /* object code of the exit we came through (the hero starts at its standing point), 0 = none */
    const unsigned char *depth_idx;  /* 256 entries by map id: index into depth_thr */
    const unsigned short *depth_thr; /* the hero is hidden where thr[idx[id]] >= its row (objects in front of it) */
    const unsigned char *depth_on;   /* nonzero = the scene uses the depth test */
    const char *gesture_path;      /* RESOURCE.001 */
    const char *hero_path;         /* RESOURCE.000 */
    int hero_group;                /* which hero sprite set (0, 2 or 4) */
    int sc_v[2], sc_y[2];          /* perspective: hero scale (455 = full size) at scene row sc_y; sc_v[1] == 0 = constant */
    char title[64];                /* shown top right */
} fe_scene;

typedef struct { int kind; const char *path; long off, len; int loop; } fe_sound;   /* kind 0 = music track, 3 = sound effect (raw PCM inside an archive) */
typedef struct { char label[40]; int value, nvals; } fe_state;   /* one cycling story-state slot of a scene */

typedef struct {
    int highlight;        /* start with the zone overlay on */
    int hover_mode;       /* 0 = touch simulated by the mouse (default), 1 = desktop hover/click */
    const char *script;   /* headless: "tap 421 479; next; shot a.bmp" */
    /* step 0 = (re)load current scene, +1 next, -1 previous. Returns 0 on success. */
    int (*scene_cb)(int step, fe_scene *out);
    /* story states of the current scene: list them, and advance slot k to its next value
       (the scene is reloaded; buffers keep their addresses). Both may be NULL. */
    int (*states_cb)(fe_state *out, int max);
    int (*state_set)(int k);
    /* an object was acted on: verb 2 = act (double tap), 1 = look (long press). Fills msg with what happened. Returns 0 nothing,
       1 story state changed (scene already reloaded), 2 current scene changed (call scene_cb(0)). May be NULL. */
    int (*event_cb)(int code, int verb, char *msg, int msglen, int *clip, int held_slot);   /* held_slot = selected inventory row (1-based), 0 = none */   /* msg = "status|subtitle"; clip = voice clip id or -1 */
    int (*inv_cb)(char names[][48], int max);
    /* item id of inventory row 1..n (event_cb takes 200 + id as the code when an inventory item is the target) */
    const unsigned short *(*invscreen_cb)(int *cols, int *x0, int *y0);   /* the inventory screen the game builds (1024x600 RGB565) and its item grid; may be NULL */
    const unsigned short *(*cursor_sheet_cb)(void);   /* the game's 904x540 cursor/item sheet of the current chapter (RGB565, colour key 0x6841) */
    int (*cursor_type_cb)(int code);                  /* the game's cursor type (0 none, 1 look, 2 act, 3 talk, 4 exit) for a hotspot */
    int (*text_cb)(const char *latin1, int color, unsigned *rgba);   /* the game's font: renders a (wrapped) subtitle into 1024 x 30 x lines ARGB, returns the number of lines (0: not available) */
    const unsigned *(*options_cb)(const int *state);   /* the options screen (1024x600 ARGB: background, labels in the game's font, radio buttons); state[0..4] = chosen column of each row */
    const unsigned short *(*topicon_cb)(int which);   /* top-bar icon strips, 7 frames of 100x74 RGB565 (0 = bag, 1 = options) */
    int (*inv_item_cb)(int row);   /* names of the items the player carries, in order; may be NULL */
    /* sounds the game logic asked for since the last call (music changes, sound effects); may be NULL */
    int (*sound_cb)(fe_sound *out, int max);
    /* Scripts that wait for frames (transitions, long dialogues) run on the game thread: event_cb returns -2 when it
       started one. step_cb advances it by one frame (returns 1 while running; 0 when finished, with the same
       msg/clip/result meaning as event_cb). abort_cb skips the running script. All may be NULL. */
    int (*step_cb)(char *msg, int msglen, int *clip, int *result);
    void (*abort_cb)(void);
    /* the hero is performing a scripted gesture: returns 1 and its animation position (0..5) and frame */
    int (*pose_cb)(int *pos, int *frame);
    /* a cutscene video is showing: returns 1 and its name (e.g. DATAVB01_001) and the frame to display */
    int (*video_cb)(char *name, int *frame);
    /* a full-screen picture composed by the game (intro text pages...): returns its RGB565 pixels and size, or NULL */
    const unsigned short *(*overlay_cb)(int *w, int *h, int *cx, int *cy);     /* picture size, and the scroll position of its viewport */
    const char *video_dir;          /* folder with the rebuilt .bik files (tools/extract_videos.py) */
    /* hero scale (455 = full size) at a scene position, from the game's own per-scene function; 0 = unknown. May be NULL. */
    int (*scale_cb)(int x, int y);
    /* save / load the game to a slot (1-based). load_cb makes the game ready for scene_cb(0). 0 = success; may be NULL */
    /* start a new game: returns -2 when it started a script (the intro) on the game thread, like event_cb; may be NULL */
    int (*start_cb)(char *msg, int msglen, int *clip);
    int (*credits_cb)(char *msg, int msglen, int *clip);      /* the scrolling credits (GENERIQUE of the options screen); -2 = runs on the game thread */
    /* run the entry script of the scene we just entered; returns -2 when it started a script on the game thread */
    int (*enter_cb)(char *msg, int msglen, int *clip);
    /* spoken lines of the running script, delivered while it runs: returns 1 with the next subtitle and voice clip (or -1), else 0 */
    int (*say_cb)(char *text, int textlen, int *clip);
    int (*save_cb)(int slot);
    int (*load_cb)(int slot);
    int (*slot_info_cb)(int slot, char *desc, int len);      /* 1 if saved game number `slot` exists (copies its description when desc != NULL) */
    int (*walkmode_cb)(int code, int verb, int held, int *d);      /* the game's own walking rule for a click on an object (FUN_004328d0): returns the mode (-1 turn toward it without a facing, 0 turn toward it, 1 walk to its stand point and face its heading, 2/3 walk there), d = stand x, y, stand heading, anchor x, y; 1000 = not available */
    int (*cycle_cb)(int code, int is_item);      /* the right-click cycle kind of an object (0xa69100) or of an inventory item (0x7a3da0) */
    int (*room_flags_cb)(int *room, char *flags_hex);      /* state log: current room and the 256 story-flag bytes as 512 hex digits */
    const char *timeline, *statelog, *capture, *framelog; unsigned until_ms; int iso; int fast; unsigned ffwd;      /* the comparison run: replay a recorded mouse timeline in real time, log the state, record the screen */
    void (*mouth_cb)(void);      /* one game tick (10 ms) while the game itself is not running (the script ended but a line is still being spoken): the hero's mouth keeps moving */
    void (*lips_cb)(const char *latin1, int clip);      /* a spoken line starts: the game loads the mouth shapes recorded for that voice clip (RESOURCE.004, FUN_00413650) */
    int (*erase_cb)(int slot);      /* delete a saved game; 0 = success; may be NULL */
    const char *audio_dir;  /* folder holding ACA0..ACA6/<clip>.wav (exported Dataa clips); may be NULL */
} fe_options;

/* Returns 0 on success. Interactive window when script is NULL. */
int fe_run(const fe_options *opt);

#endif
