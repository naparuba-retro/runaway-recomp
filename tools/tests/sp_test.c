#include <stdio.h>
#include "sprites.h"
int main(int argc,char**argv){ int a,tot=0; for(a=1;a<argc;a++){ sp_list l; char p[300]; int n; sprintf(p,"C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.%s",argv[a]); n=sp_load(p,&l); tot+=n; printf("%s: %d frames",argv[a],n); if(n) printf(" (first: block %d frame %d at %d,%d %dx%d)",l.f[0].block,l.f[0].frame,l.f[0].x,l.f[0].y,l.f[0].w,l.f[0].h); printf("\n"); sp_free(&l);} printf("total %d\n",tot); return 0; }
