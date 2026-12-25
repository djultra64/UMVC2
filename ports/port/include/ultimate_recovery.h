/* Venom and Mega Man finish only their recovery, after release or item spawn.
   Count the current step and stop looking as soon as the animation is too long.
   The offsets match the CHAR_DATA record copied at cg_prm by pl_char_move. */
#ifndef ULTIMATE_RECOVERY_H
#define ULTIMATE_RECOVERY_H

#include <stddef.h>
#include "ultimate_combat.h"

static inline int ultimate_recovery_ends(const PLAYER_WORK *p, int trim)
{
    const Sint8 *frame = p->cg_adrs;
    int remaining = p->cg_ctr;
    int end = p->cg_end_flag;
    if (!ultimate_active() || !frame || remaining < 1) return 0;
    while (remaining <= trim + 1) {
        if (end & CG_END) return 1;
        frame += sizeof(CHAR_DATA);
        remaining += frame[offsetof(PLAYER_WORK, cg_ctr) - offsetof(PLAYER_WORK, cg_prm)];
        end = frame[offsetof(PLAYER_WORK, cg_end_flag) - offsetof(PLAYER_WORK, cg_prm)];
    }
    return 0;
}

#endif
