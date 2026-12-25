/* Build with -DTARGET_DC -DHOST_PORT -ffunction-sections -Wl,--gc-sections,
 * linking src/combo.c and ports/port/game/training_damage.c. */
#include <stdio.h>
#include <stdlib.h>
#include "player.h"
#include "training_damage.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

PLAYER_WORK pl_work[6];
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
SYSTEM_WORK system_work;
SYSTEM_WORK *Sys = &system_work;

int main(void)
{
    PLAYER_WORK *p1 = &pl_work[0];
    PLAYER_WORK *p2 = &pl_work[1];
    PLAYER_WORK *assist = &pl_work[2];
    HIT_DATA hit = {0};
    const TrainingDamage *one = host_training_damage(0);
    const TrainingDamage *two = host_training_damage(1);

    Sys->play_side = 3;
    Sys->vs_flag = 1;
    Sys->home_mode = HOME_TRAINING;
    vs_sys_work.vs_st = VS_FIGHT;
    p2->pl_no = 1;
    p2->work_no = 1;
    assist->work_no = 2;
    for (int side = 0; side < 2; ++side)
        for (int slot = 0; slot < 3; ++slot)
            vs_sys_work.team_w[side][slot] = &pl_work[side + slot * 2];

    host_training_damage_reset();
    CHECK(one->stun == 80 && one->hits == 0);
    p2->stun_cnt = 74;
    host_training_damage_tick();
    CHECK(one->stun == 74);

    combo_hit2(p2, p1, &hit);
    host_training_damage_contact(0, 4, 3, 1);
    hit.hit_cnt = 2;
    combo_hit2(p2, assist, &hit);
    host_training_damage_contact(0, 6, 3, 1);
    CHECK(one->hits == 3 && one->damage == 10 && one->last_hit == 6);
    CHECK(one->max_hit == 6 && one->stun_damage == 6);
    combo_reset(p2);
    CHECK(one->hits == 3 && one->damage == 10);

    combo_hit(p1, p2);
    host_training_damage_contact(1, 7, 2, 1);
    CHECK(two->hits == 1 && two->damage == 7 && one->damage == 10);

    p2->vital_new = 1;
    combo_hit(p2, p1);
    host_training_damage_contact(0, 3, 0, 1);
    CHECK(one->hits == 1 && one->damage == 3 && one->stun_damage == 0);
    CHECK(one->max_hits == 3 && one->max_damage == 10 && one->max_hit == 6);
    for (int i = 0; i < 1000; ++i) {
        combo_hit(p2, p1);
        host_training_damage_contact(0, 1, 0, 1);
    }
    CHECK(vs_sys_work.combo_hit_total[0] == 999);
    CHECK(one->hits == 1001 && one->damage == 1003 && one->last_hit == 1);
    CHECK(one->max_hits == 1001 && one->max_damage == 1003);
    CHECK(p2->vital_new == 1);

    host_training_damage_reset();
    CHECK(one->hits == 0 && two->max_damage == 0);
    Sys->home_mode = HOME_ARCADE;
    host_training_damage_contact(0, 5, 1, 0);
    CHECK(one->damage == 0 && one->stun == 80);
    return 0;
}
