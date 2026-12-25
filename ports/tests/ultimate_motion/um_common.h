/* Shared by the Ultimate timing, input and movement tests: the stubs' state, the pad and animation helpers. */
#ifndef UM_COMMON_H
#define UM_COMMON_H

#include <stdio.h>

#include "player.h"

extern int um_ultimate;      /* what ultimate_active() answers */
extern int um_failures;
extern int um_stand_ret;     /* pl_stand_ret calls */
extern int um_char_set_group, um_char_set_no, um_char_sets;
extern int um_catch_ck;      /* what pl_catch_ck answers: 1 hands back um_victim */
extern int um_catch_calls;
extern PLAYER_WORK um_victim;
extern int um_work_calls;    /* work_get calls */
extern PLAYER_WORK um_pool[4]; /* what work_get hands out, in turn */
extern Sint16 work_rest_cnt;

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #expr); \
        ++um_failures; \
    } \
} while (0)

/* a fighter on the ground with a target; Original rules */
void um_fighter(PLAYER_WORK *w, PLAYER_WORK *target);
/* one step of the pad: what pl_sw_set does, facing right (back and forward not turned) */
void um_pad(PLAYER_WORK *w, Uint16 held);
/* an animation: the number of steps of each frame, the last frame ending it */
void um_anim(PLAYER_WORK *w, const int *steps, int n);

int um_input(void);
int um_dhalsim(void);
int um_zangief(void);
int um_venom(void);
int um_megaman(void);
int um_misc(void);

#endif
