/* The hero (Brian) sprites: 8 compass headings x 19 frames (frame 0 = standing, 1..18 = walk cycle), 8-bit palette spans
   stored in RESOURCE.000. Portable C, no Windows headers. */
#ifndef HERO_H
#define HERO_H

#define HERO_DIRS 8
#define HERO_FRAMES 19

/* group = 0 (chapters 1-4), 2 (chapter 5), 4 (chapters 6-9); +1 = the second outfit of the same group. Returns 0 on success. */
int hero_load(const char *resource000_path, int group);
void hero_free(void);
/* Light the hero like the scene: per-channel percentages (100 = unchanged). */
void hero_tint(int r, int g, int b);
/* Per-pixel depth test like the game's: a hero pixel at (x,y) is hidden when thr[idx[map[y*w+x]]] >= the hero's row. on = the scene's flag. */
void hero_set_depth(const unsigned char *map, int w, const unsigned char *idx, const unsigned short *thr, int on);
/* Draw the hero into an RGB565 scene buffer (w*h). (fx,fy) = the feet on the floor, in scene coordinates; scale in 1/455 units
   (455 = full size, the game's own unit). dir 0 = north (walking away from the viewer), then clockwise: NE E SE S SW W NW. */
void hero_draw(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int frame);
/* Gesture animations (RESOURCE.001): picking things up, pointing, waving... pos = animation position 0..5 inside the gesture
   set that belongs to the heading; outfit = hero_group / 2. Frame counts vary (up to 20). Returns the number of frames of that
   animation, or 0 when it does not exist. */
int hero_gesture_open(const char *resource001_path);
int hero_gesture_frames(int dir, int outfit, int pos);
void hero_draw_gesture(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int outfit, int pos, int frame);
/* The hero while he speaks: the body frame, then the head of the mouth shape (0..39, the game's DAT_005c32d3) over it (FUN_00431d20). */
void hero_draw_talk(unsigned short *dst, int w, int h, int fx, int fy, int scale, int dir, int frame, int shape);
/* Drawn height in pixels of the standing hero at that scale (for hit tests). */
int hero_height(int scale);

#endif
