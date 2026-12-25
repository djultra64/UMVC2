/* Isolated command-reader tests do not load Tron or Shuma's move definitions. */
#include "ultimate_landing.h"

Uint16 ultimate_landing_buttons(const PLAYER_WORK *p)
{
    (void)p;
    return 0;
}

int ultimate_landing_input(PLAYER_WORK *p, const Uint16 *com, Uint16 sw)
{
    (void)p;
    (void)com;
    (void)sw;
    return 0;
}
