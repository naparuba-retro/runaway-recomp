/* The hint notebook (docs/design-astuces.md), the same code in the three games.  The definitions are read from astuces/rN (astuces/FORMAT.md);
   each game only says where its state is and how to take and show its picture.  Self-contained: no game header, no windows.h needed by callers. */
#ifndef CARNET_H
#define CARNET_H

typedef struct {
    int game;                                  /* 1, 2 or 3 */
    int w, h, top;                             /* the game's picture, and the rows at the top that are not on screen (the Deck cuts the black band) */
    void* hwnd;                                /* the game window */
    int (*chapter)(void);                      /* 1..6, 0 = unknown */
    int (*items)(int* ids, int max);           /* games 1 and 2: the numbers of the items carried */
    int (*has_name)(const char* name);         /* game 3: is an item of that name carried (name as the game has it, code page 1252) */
    int (*room)(void);                         /* may be 0 */
    int (*grab)(void* dc);                     /* the game's current picture into dc (w x h); 0 = could not */
    void (*show)(void* dc);                    /* dc (w x h) onto the screen */
    void (*map)(int* x, int* y);               /* a mouse position of the window into picture coordinates; may be 0 */
    int finger;                                /* 1 = touch: no pointer is drawn */
} Carnet;

int carnet_ready(const Carnet* c);             /* the chapter being played has hints (cheap: may be asked every frame) */
void carnet_open(const Carnet* c);             /* shows the notebook; returns when it is closed (the game waits) */
int carnet_is_open(void);                      /* the window procedure swallows the mouse while this is set */
void carnet_icon(void* dc, int cx, int cy, int r, int lit);      /* the button, for the games' touch bars */
void carnet_report(const Carnet* c);           /* tests: prints the chapter and the open steps */
#endif
