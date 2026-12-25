/* The native team array uses current order. Only work_no identifies
   the physical slot, and only the fighter and type identify a permission. */
#ifndef TEAM_PLAYER_H
#define TEAM_PLAYER_H

#include "player.h"
#include "team_match.h"

static inline int team_present(const PLAYER_WORK *p) {
    return p && team_has_slot(p->pl_no, p->work_no / 2);
}

static inline int team_living(const PLAYER_WORK *p) {
    return team_present(p) && p->vital_new > 0 && !p->ko_flag;
}

static inline int team_may_assist(const PLAYER_WORK *p) {
    return team_living(p) && team_call_allowed(p->pl_no, p->pl_type, p->pl_personal);
}

/* Physical slots survive reordering. A KO may retain positive health for
   a pose, and the six works outlive individual matches. */
static inline int team_health(int side) {
    int total = 0, slot, count = team_size(side);
    for (slot = 0; slot < count; ++slot) {
        const PLAYER_WORK *p = &pl_work[side + 2 * slot];
        if (!p->ko_flag && p->vital_new > 0) total += p->vital_new;
    }
    return total;
}

static inline int team_perfect(int side) {
    return team_health(side) == 144 * team_size(side);
}

/* A forced replacement may use the other living partner. Ordinary calls
   always address one specific reserve and must never use this fallback. */
static inline int team_replacement(PLAYER_WORK **reserve, int requested) {
    if (requested != 1 && requested != 2) return 0;
    if (team_living(reserve[requested])) return requested;
    return team_living(reserve[requested ^ 3]) ? requested ^ 3 : 0;
}

#endif
