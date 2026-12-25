/* Isolate the native DHC reader from the animation stub in the command tests. */
#define act_st_set test_native_act_st_set
#include "pl_act.c"
