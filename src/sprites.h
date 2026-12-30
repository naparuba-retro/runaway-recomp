/* Portable sprite bank decoder for RESOURCE.<scene> archives (no OS headers).
   Two layouts exist in the game data:
   A: u16 N, then N spans { u16 x, u16 y, u16 count, count * RGB565 }  (one sprite per block)
   B: nframes * 14-byte headers { u32 offset, u16 x, u16 w, u16 y, u16 h, u16 nspans }, then per frame
      nspans spans { u16 x, u16 y, u8 count, count * RGB565 }          (multi-frame bank)
   Span coordinates are absolute scene coordinates. */
#ifndef SPRITES_H
#define SPRITES_H

typedef struct {
    int block, frame;          /* archive block index, frame index inside the block */
    int x, y, w, h;            /* bounding box in scene coordinates */
    unsigned int *argb;        /* w*h pixels, alpha 0 where there is no span */
} sp_frame;

typedef struct { sp_frame *f; int n; } sp_list;

/* Decodes all sprite blocks (index >= 4) of an archive. Returns the number of frames (0 if none). */
int sp_load(const char *archive_path, sp_list *out);
void sp_free(sp_list *l);

#endif
