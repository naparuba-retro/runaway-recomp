#include <stdio.h>
int shim_dialog(long room_off, int g, int v, char* text, int tl, int* clip);
int main(void){ int g,v; for(g=1;g<=7;g+=2) for(v=0;v<3;v++){ char t[400]; int clip; int r=shim_dialog(609286L,g,v,t,sizeof t,&clip); printf("(%d,%d) -> r=%d clip=%d text=%s\n",g,v,r,clip,r?"":t);} return 0; }
