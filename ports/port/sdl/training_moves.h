/* The Training move list: every playable fighter's special moves and hyper combos.

   input is written for a fighter facing right and always in capitals:
     1 to 9   the stick as on a number pad, one digit a direction, 5 for neutral. Digits stand together
              ("236") and nothing else in the text is a digit, except in LV2 and LV3
     P K      either punch or kick, light or heavy; PP KK both together; LP HP LK HK one button; HP+LK the two
     TAUNT    the taunt action, KEY_START in the game (Dan and Servbot)
     /        in "LP/PP/HP", the button for a level 1, 2 or 3
     CHARGE   hold the first direction, then the second ("CHARGE 46 + P")
     AIR      first: only in the air. "(AIR OK)" at the end: on the ground and in the air. Neither: on the ground
     LV3      first: needs three gauge levels
     DIRECTION, FULL CIRCLE, MASH, HOLD, and a condition in brackets
   hyper is the gauge levels the move needs, 0 for a special move, so it also works as a yes or no.
   One fighter's list has its special moves first. */
#ifndef TRAINING_MOVES_H
#define TRAINING_MOVES_H

typedef struct {
    const char *name, *input;
    int hyper;
} TrainingMove;

typedef struct {
    const char *name;
    const TrainingMove *moves[2];   /* Original, Ultimate */
    unsigned char count[2];
} TrainingFighter;

#include "training_moves.inc"

static inline const TrainingFighter *training_fighter(int load_type)
{
    int count = (int)(sizeof training_fighters / sizeof training_fighters[0]);
    if (load_type < 0 || load_type >= count || !training_fighters[load_type].name) return 0;
    return &training_fighters[load_type];
}

/* The fighter's lines and how many. NULL and 0 for Abyss, who is not playable, and for an unknown number. */
static inline const TrainingMove *training_moves(int load_type, int ultimate, int *count)
{
    const TrainingFighter *fighter = training_fighter(load_type);
    if (count) *count = fighter ? fighter->count[ultimate != 0] : 0;
    return fighter ? fighter->moves[ultimate != 0] : 0;
}

/* The name in capitals, or NULL for an unknown number. */
static inline const char *training_fighter_name(int load_type)
{
    const TrainingFighter *fighter = training_fighter(load_type);
    return fighter ? fighter->name : 0;
}

#endif
