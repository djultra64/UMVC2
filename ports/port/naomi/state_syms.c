/*
 * state_syms.c  The executable's programs' names (port/tools/state_syms.py), for the state checksum that every host
 * makes the same; only netplay needs them, and a build without it (3DS, PSP) leaves them out for the memory
 */

#include "naomi_state.h"

#if defined(MVC2_DC) && defined(MVC2_NETPLAY)
extern const STATE_SYM dc_state_syms[];
extern const unsigned dc_state_nsyms;
#endif

const STATE_SYM* state_syms(const HOST_PROGRAM* p, unsigned* n) {
    (void)p;
#if defined(MVC2_DC) && defined(MVC2_NETPLAY)
    if (p == &dc_program) {
        *n = dc_state_nsyms;
        return dc_state_syms;
    }
#endif
    *n = 0;
    return NULL;
}
