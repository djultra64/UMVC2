/* Ultimate Mode's corrections for Jill's rockets, War Machine's Proton Cannon, Cammy's Killer Bee
   Assault, Colossus's Super Dive and Captain Commando's sword (docs/ULTIMATE_REBALANCE.md). Host
   only: the disc's player and effect layouts are immutable, so the record of each activation lives
   here by physical slot, and a shell carries only a stamp in its spare work3 field.

   Every call returns what Original does (no change, the same value) unless ultimate_active().
   A correction is bound to the fighter's activation, to the opposing point fighter who earned it and
   to that fighter's sequence: it stops when the activation ends, when the target leaves or when it
   regains control (ultimate_sequence changes). Shells already in flight are never touched. */
#ifndef ULTIMATE_PROJECTILES_H
#define ULTIMATE_PROJECTILES_H

#include "player.h"
#include "naomi_state.h"

/* Called by the host's combat layer. */
void ultimate_projectiles_reset(void);
void ultimate_projectiles_state(STATE_ADD add);
/* After an actual clean hit on an opposing point fighter. attacker is the striking work, a shell or
   its owner; when it is the owner, the shell is read from victim->dm_hit_w. A hit that is not from one
   of the five activations below, or from an earlier activation, is ignored. */
void ultimate_projectiles_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker);

/* Called from the fighters' modules, once as each activation begins. */
void ultimate_projectiles_begin_rocket(PLAYER_WORK *jill);        /* s_pl11.c rocket_init */
void ultimate_projectiles_begin_proton(PLAYER_WORK *machine);     /* shl2e_06.c, the cannon's head */
void ultimate_projectiles_begin_bee(PLAYER_WORK *cammy);          /* s_pl24.c killerbee_init */
void ultimate_projectiles_begin_dive(PLAYER_WORK *colossus);      /* s_pl32.c dive_init, before it lands him */
/* Stamp every link at allocation, so a later activation cannot reuse an older hit. */
unsigned ultimate_projectiles_begin_sword(PLAYER_WORK *captain);

/* Jill: a rocket of the hyper (shl11_02 type 1) just created, its height set. Stamps it and, after
   the first clean hit of this activation, moves its height up to 6 units toward the centre of the
   victim's body. Nothing else about the rocket changes. */
void ultimate_projectiles_rocket(PLAYER_WORK *rocket);

/* War Machine: a Proton Cannon shot (shl2e_06 type 1) being created, with the height the random
   draw chose from its table (units before DOT_Y). Stamps it. After the first clean hit of this
   volley, returns -12 + 3 * (y + 12) / 4: the spread [-48, +24] becomes [-39, +15]. The caller
   always draws once, as in Original. */
int ultimate_projectiles_proton(PLAYER_WORK *shot, int y);

/* Cammy: the bounce variation, -1, 0, +1 or +2, for a bounce that just drew it. 0 after the first
   clean hit of this Killer Bee Assault on the point fighter she is bouncing off; the caller draws
   the random number either way. */
int ultimate_projectiles_bee(const PLAYER_WORK *cammy, int variation);

/* Colossus: how high above the ground a Super Dive must have risen before down plus a fresh attack
   press starts the drop: DOT_Y(192), or DOT_Y(144) for a dive begun on the ground after a clean hit
   on the way up. */
Float ultimate_projectiles_dive_height(const PLAYER_WORK *colossus);

/* Captain Commando: the vertical push of a sword segment has just moved the victim down by push
   (floor already respected). The overlaps are those of the push's own boxes with the next segment
   of the chain, in the same units: negative is out of reach. */
typedef struct {
    float push;     /* how far the usual push moved the victim down, 0 or more */
    float x_reach;  /* overlap across with the next segment, at the victim's x */
    float y_before; /* overlap up and down with it before the push */
    float y_after;  /* and after it */
} UltimateSwordGap;

/* How far to give back of that push (moves the victim up, never beyond where it started): only if the
   push would separate the victim from the next segment, and only up to 4 units per confirmed hit. 0
   in every other case, and when 4 units would not be enough: the route then drops as in Original. */
Float ultimate_projectiles_sword_relief(const PLAYER_WORK *victim, const PLAYER_WORK *segment,
                                        const UltimateSwordGap *gap);

#endif
