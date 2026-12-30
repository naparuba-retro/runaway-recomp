/* The touch layer (native/r2_touch.c) as its own unit of the translated build. */
#define RT_LIFTED
typedef int (__stdcall code)();
int native_no_pause;
#include "r2_touch.c"
#include "lift.h"
#include "funcs.h"
void f_00428600(Cpu* c) {      /* "QUITTER / EFFACER ... CONFIRMER ? [ OUI / NON ]": the game only listens to the O and N keys */
    rt_confirm_set(1); f_00428600_game(c); rt_confirm_set(0);
}
