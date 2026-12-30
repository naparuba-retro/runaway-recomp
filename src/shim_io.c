/* Portable CRT shims used by the recompiled game code (fopen/fread/fseek/fclose). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static const char* g_root="C:/Games/Runaway - A Road Adventure/";
void shim_set_root(const char* r){g_root=r;}
int shim_open(const char* name,const char* mode){
  char p[512]; FILE* f;
  if(!strncmp(name,"RESOURCE",8)) snprintf(p,sizeof p,"%sResource/%s",g_root,name);
  else if(!strncmp(name,"DATAV",5)) snprintf(p,sizeof p,"%sDatav/%s",g_root,name);
  else if(!strncmp(name,"DATAA",5)) snprintf(p,sizeof p,"%sDataa/%s",g_root,name);
  else snprintf(p,sizeof p,"%s%s",g_root,name);
  f=fopen(p,mode); if(!f) printf("shim_open: cannot open %s\n",p); return (int)(size_t)f;
}
int shim_read(void*p,int size,int count,int f){return (int)fread(p,size,count,(FILE*)(size_t)f);}
int shim_seek(int f,int off,int wh){return fseek((FILE*)(size_t)f,off,wh);}
int shim_close(int f){return fclose((FILE*)(size_t)f);}

/* size of block `idx` in RESOURCE.<tag>, or -1 */
int shim_block_size(const char* tag,int idx){
  char p[512]; FILE* f; unsigned T,cnt,sz; long pos;
  snprintf(p,sizeof p,"%sResource/RESOURCE.%s",g_root,tag);
  f=fopen(p,"rb"); if(!f) return -1;
  if(fread(&T,4,1,f)!=1){fclose(f);return -1;}
  cnt=T/8; pos=(long)(cnt+idx)*4; fseek(f,pos,SEEK_SET);
  if(fread(&sz,4,1,f)!=1){fclose(f);return -1;}
  fclose(f); return (int)sz;
}

/* Dialogue line of a scene: RESOURCE.003 room record at room_off holds a 100x100 grid of 5-byte cells
   {u16 clip, u8 flag, u16 duration}, then u8 n41, u16 m321, n41 item records, m321 text records (stored
   as text + reference mask, the mask being the first 321 bytes of the file). The record of a voiced cell is
   (clip - first clip of the room). Returns 0 and fills text (ASCII, accents folded) and clip. */
int shim_dlg_k, shim_dlg_n;      /* in: which line of the phrase (0..), out: how many lines the phrase has (cell flag byte) */
static int dialog_impl(int global, long room_off, int g, int v, char* text, int tl, int* clip) {
  char p[512]; FILE* f; unsigned char ref[321], cell[5], rec[321], cnt[3]; unsigned c, voice, first = 65535u; int i, m; long grid;
  snprintf(p, sizeof p, "%sResource/RESOURCE.003", g_root);
  f = fopen(p, "rb"); if (!f) return 1;
  *clip = -1; text[0] = 0; grid = global ? 0x1135L : room_off;
  if (fread(ref, 1, 321, f) != 321) { fclose(f); return 1; }
  fseek(f, grid + (global ? 20000L : 100000L), SEEK_SET); if (fread(cnt, 1, 3, f) != 3) { fclose(f); return 1; }
  m = cnt[1] | (cnt[2] << 8);
  fseek(f, grid + ((long)g * (global ? 10 : 100) + v) * 5, SEEK_SET); if (fread(cell, 1, 5, f) != 5) { fclose(f); return 1; }
  c = cell[0] | (cell[1] << 8);
  shim_dlg_n = cell[2] ? cell[2] : 1; voice = cell[3] | (cell[4] << 8);
  if (c != 65535u && c != 0) { if (shim_dlg_k >= shim_dlg_n) { fclose(f); return 4; } c += (unsigned)shim_dlg_k; }
  if (c == 65535u || c == 0) { fclose(f); return 2; }              /* silent / generic line (global phrase table) */
  for (i = 0; i < (global ? 4000 : 10000); i++) {                  /* first voiced clip of the room */
    unsigned char b[2]; unsigned cl;
    fseek(f, grid + (long)i * 5, SEEK_SET); if (fread(b, 1, 2, f) != 2) break;
    cl = b[0] | (b[1] << 8); if (cl && cl != 65535u && cl < first) first = cl;
  }
  if (!global) first = 500;                                        /* the game stores a room's text records from clip 500 on (text of clip c at 0x5ffca0 + c * 321) */
  if (c < first || (int)(c - first) >= m) { fclose(f); return 3; }
  if (global) {                                                    /* global record: texts live at the first entry of the room table */
    unsigned char t0[4]; long base;
    fseek(f, 0x141, SEEK_SET); if (fread(t0, 1, 4, f) != 4) { fclose(f); return 1; }
    base = (long)(t0[0] | (t0[1] << 8) | (t0[2] << 16) | ((unsigned)t0[3] << 24));
    fseek(f, base + cnt[0] * 41L + (long)(c - first) * 321, SEEK_SET);
  } else fseek(f, grid + 100003L + cnt[0] * 41L + (long)(c - first) * 321, SEEK_SET);
  if (fread(rec, 1, 321, f) != 321) { fclose(f); return 1; }
  fclose(f);
  for (i = 0; i < 320 && i < tl - 1; i++) {
    unsigned char ch = (unsigned char)(rec[i] - ref[i]);
    if (!ch) break;
    switch (ch) {                                                   /* CP850 -> Latin-1 (the front end font covers 32..255) */
      case 0x82: ch = 0xE9; break; case 0x8a: ch = 0xE8; break; case 0x88: ch = 0xEA; break; case 0x89: ch = 0xEB; break;
      case 0x85: ch = 0xE0; break; case 0x83: ch = 0xE2; break; case 0x84: ch = 0xE4; break; case 0x87: ch = 0xE7; break;
      case 0x8c: ch = 0xEE; break; case 0x8b: ch = 0xEF; break; case 0x8d: ch = 0xEC; break; case 0x93: ch = 0xF4; break;
      case 0x94: ch = 0xF6; break; case 0x95: ch = 0xF2; break; case 0x96: ch = 0xFB; break; case 0x97: ch = 0xF9; break;
      case 0x81: ch = 0xFC; break; case 0x90: ch = 0xC9; break; case 0x80: ch = 0xC7; break; case 0xb7: ch = 0xC0; break;
      case 0xd4: ch = 0xC8; break; case 0xd2: ch = 0xCA; break; case 0xe0: ch = 0xD4; break; case 0xa4: ch = 0xF1; break;
      case 0x86: ch = 0xE5; break; case 0xa0: ch = 0xE1; break; case 0xa1: ch = 0xED; break; case 0xa2: ch = 0xF3; break; case 0xa3: ch = 0xFA; break;
      case 0xa8: ch = 0xBF; break; case 0xad: ch = 0xA1; break;
      case '%': ch = 39; break;
      default: if (ch < 32 || ch > 126) ch = '?';
    }
    text[i] = (char)ch;
  }
  text[i] = 0; *clip = voice ? (int)(voice + (unsigned)shim_dlg_k) : -1;      /* the voice clip id is the cell's last field (+ line number), not the text record id */
  return 0;
}

/* Music archives: first 400 bytes = 100 u32 offsets; track n spans [t[n], t[n+1]) of raw 16-bit stereo 16 kHz PCM. */
int shim_music_track(const char* file, int track, long* off, long* len) {
  char p[512]; FILE* f; unsigned t[100];
  snprintf(p, sizeof p, "%sResource/%s", g_root, file);
  f = fopen(p, "rb"); if (!f) return 1;
  if (fread(t, 4, 100, f) != 100) { fclose(f); return 1; }
  fclose(f);
  if (track < 1 || track > 98 || t[track + 1] <= t[track]) return 2;
  *off = (long)t[track]; *len = (long)(t[track + 1] - t[track]);
  return 0;
}

/* Sound-effect archives (RESOURCE.S0n): first 4000 bytes = 1000 u32 offsets; effect n spans from t[n] to the next
   larger offset; raw 16-bit mono 16 kHz PCM. */
int shim_sfx_track(const char* file, int idx, long* off, long* len) {
  char p[512]; FILE* f; unsigned t[1000], best = 0xffffffffu; int i;
  snprintf(p, sizeof p, "%sResource/%s", g_root, file);
  f = fopen(p, "rb"); if (!f) return 1;
  if (fread(t, 4, 1000, f) != 1000) { fclose(f); return 1; }
  fclose(f);
  if (idx < 1 || idx >= 1000 || !t[idx]) return 2;
  for (i = 0; i < 1000; i++) if (t[i] > t[idx] && t[i] < best) best = t[i];
  if (best == 0xffffffffu) return 2;
  *off = (long)t[idx]; *len = (long)(best - t[idx]);
  return 0;
}

/* plain file access by absolute path, for save games */
int shim_fopen_abs(const char* path,const char* mode){FILE* f=fopen(path,mode);return f?(int)(size_t)f:0;}
int shim_fwrite(const void* p,int n,int f){return (int)fwrite(p,1,(size_t)n,(FILE*)(size_t)f);}
int shim_fread(void* p,int n,int f){return (int)fread(p,1,(size_t)n,(FILE*)(size_t)f);}

/* offset of a room's dialogue record inside RESOURCE.003: u32 table at 0x141, indexed by room / 10 (0 = none) */
long shim_room_off(int room){
  char p[512]; FILE* f; unsigned char b[4]; long off = 0;
  snprintf(p,sizeof p,"%sResource/RESOURCE.003",g_root);
  f=fopen(p,"rb"); if(!f) return 0;
  if(room>=0 && room/10<1021 && !fseek(f,0x141+(long)(room/10)*4,SEEK_SET) && fread(b,1,4,f)==4) off=(long)(b[0]|(b[1]<<8)|(b[2]<<16)|((unsigned)b[3]<<24));
  fclose(f); return off;
}

int shim_dialog(long room_off, int g, int v, char* text, int tl, int* clip) { return dialog_impl(0, room_off, g, v, text, tl, clip); }
int shim_dialog_global(int g, int v, char* text, int tl, int* clip) { return dialog_impl(1, 0, g, v, text, tl, clip); }
