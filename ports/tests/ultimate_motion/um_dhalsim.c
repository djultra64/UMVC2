/* Dhalsim: the dive in Yoga Float needs the stick pressed down within three steps of the attack. */
#include "um_common.h"
#include "s_pl25.c"

#define D KEY_DOWN

static PLAYER_WORK me, other;

/* down held for held_for steps (the last being the attack step) after quiet steps, then the button */
static int dive(int ultimate, int fly, int cpu, int team, int held_for, int kick, int nml)
{
    int i;

    um_ultimate = ultimate;
    um_fighter(&me, &other);
    um_fighter(&other, &me);
    me.cpu_flag = cpu;
    me.team_no = team;
    me.fly_flag = fly;
    me.pl_stance = STANCE_AIR;
    me.jump_atk_cnt = 0xff;
    for (i = 0; i < 6; ++i) {
        um_pad(&me, i >= 7 - held_for ? D : 0);
        ultimate_dive_input(&me);
    }
    um_pad(&me, held_for ? D : 0);      /* the attack step */
    ultimate_dive_input(&me);
    me.atck_lever = me.pl_sw_new & KEY_LEVER;
    me.atck_pk = kick;
    me.nml_no = nml;
    jump_atck_ck(&me);
    return me.nml_no;
}

int um_dhalsim(void)
{
    int before = um_failures;

    /* Original: down held at the attack always dives */
    CHECK(dive(0, 1, 0, 0, 1, 1, 0) == 0x61);
    CHECK(dive(0, 1, 0, 0, 6, 1, 0) == 0x61);
    CHECK(dive(0, 1, 0, 0, 6, 1, 1) == 0x62);
    CHECK(dive(0, 1, 0, 0, 6, 1, 2) == 0x63);
    CHECK(dive(0, 1, 0, 0, 6, 0, 2) == 0x60);
    CHECK(dive(0, 1, 0, 0, 0, 1, 0) == 0);
    /* Ultimate in float: the press must be new within the attack step and the two before */
    CHECK(dive(1, 1, 0, 0, 1, 1, 0) == 0x61);      /* pressed on the attack step */
    CHECK(dive(1, 1, 0, 0, 2, 1, 0) == 0x61);      /* one step before */
    CHECK(dive(1, 1, 0, 0, 3, 1, 0) == 0x61);      /* two steps before */
    CHECK(dive(1, 1, 0, 0, 4, 1, 0) == 0);         /* three steps before: a flying attack */
    CHECK(dive(1, 1, 0, 0, 6, 1, 1) == 1);
    CHECK(dive(1, 1, 0, 0, 6, 1, 2) == 2);
    CHECK(dive(1, 1, 0, 0, 6, 0, 2) == 2);
    CHECK(dive(1, 1, 0, 0, 2, 1, 1) == 0x62);
    CHECK(dive(1, 1, 0, 0, 2, 1, 2) == 0x63);
    CHECK(dive(1, 1, 0, 0, 3, 0, 2) == 0x60);
    CHECK(dive(1, 1, 0, 0, 0, 1, 0) == 0);         /* no down: nothing to start */
    /* outside the float, for the computer's request and for a reserve: as in Original */
    CHECK(dive(1, 0, 0, 0, 6, 1, 0) == 0x61);
    CHECK(dive(1, 0, 0, 0, 6, 0, 2) == 0x60);
    CHECK(dive(1, 1, 1, 0, 6, 1, 0) == 0x61);
    CHECK(dive(1, 1, 0, 1, 6, 1, 0) == 0x61);
    um_ultimate = 1;
    me.fly_flag = 1;
    me.team_no = 0;
    me.cpu_flag = 0;
    me.hit_stop = 8;
    um_pad(&me, 0);
    ultimate_dive_input(&me);
    for (int i = 0; i < 12; ++i) {
        me.hit_stop = i < 8 ? 8 - i : 0;
        um_pad(&me, D);
        ultimate_dive_input(&me);
        CHECK(!!ultimate_dive_ready(&me) == (i < 11));
    }
    return um_failures - before;
}
