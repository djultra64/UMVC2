/* Ultimate Mode landing buffers (Tron Bonne, Shuma-Gorath) and the notes a confirmed air cancel
   leaves for the next steps of Omega Red's and SonSon's supers. Host only: the disc's player
   and effect layouts are immutable, so everything here lives beside them, by physical slot. */
#ifndef ULTIMATE_LANDING_H
#define ULTIMATE_LANDING_H

#include "player.h"
#include "naomi_state.h"

/* Called by the host's combat layer. */
void ultimate_landing_reset(void);
void ultimate_landing_state(STATE_ADD add);
/* Advance the buffer before the native command checks. Frozen frames accept input
   but do not age it. Claim a completed command only during a confirmed descent. */
int ultimate_landing_input(PLAYER_WORK *p, const Uint16 *com, Uint16 sw);
Uint16 ultimate_landing_buttons(const PLAYER_WORK *p);
int ultimate_hsmash_paid(const PLAYER_WORK *p);
void ultimate_landing_step(PLAYER_WORK *p);
void ultimate_landing_action(PLAYER_WORK *p, Uint8 action);
/* After an actual clean hit on an opposing point fighter. */
void ultimate_landing_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker);

/* Called from the fighters' modules. */
/* A hyper began from a command check that just succeeded: remembers whether the attacker came
   from a confirmed air normal (ultimate_air_confirm), for this hyper only. Call it after the
   hyper's pl_sp_type and act are set. */
void ultimate_landing_cancel(PLAYER_WORK *p);
/* The hyper under way began from a confirmed air normal. False in Original, after another
   activation, and once the fighter leaves the hyper. */
int ultimate_landing_confirmed(const PLAYER_WORK *p);

/* One fighter's grounded move that the landing buffer can start (s_pl10.c, s_pl2d.c). */
typedef struct {
    /* Identity of the native command, including its original attributes. */
    Uint16 *com;
    /* Whether the clean hit the attacker's work holds opens the buffer. */
    int (*arms)(const PLAYER_WORK *attacker);
    /* The first legal grounded step: spends nothing in the air. Non-zero once the move has
       started. Zero discards the buffer, for a meter or fighter state that no longer allows it.
       sw is the buttons that finished the command. */
    int (*start)(PLAYER_WORK *p, Uint16 sw);
} UltimateLandingMove;

extern const UltimateLandingMove pl10_landing_move;
extern const UltimateLandingMove pl2d_landing_move;

#endif
