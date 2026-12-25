/* Exercise the native random branches and projectile spawns without a renderer.
   Count the draws at the caller, so a deterministic correction cannot silently
   change the random sequence seen by later moves. */
#include <stdio.h>
#include <stdlib.h>
#include "timing.h"
#include "s_pl24.c"
#include "shl2e_06.c"
#include "shl11_02.c"

static unsigned seed, draws;
Uint32 Rnd(void) { ++draws; return seed; }
int scr_in_x_ck(PLAYER_WORK *p) { (void)p; return 1; }
PLAYER_WORK *hit_work_w[2][HIT_W_MAX];
Sint8 hit_work_cnt[2];
void burst_set(PLAYER_WORK *p, VEC3 *pos, Uint8 n, Uint16 flags)
{
    (void)p; (void)pos; (void)n; (void)flags;
}
void pl_se_req(PLAYER_WORK *p, Uint8 n) { (void)p; (void)n; }
Sint32 nlArcTan2(Float y, Float x) { (void)y; (void)x; return 0; }
Uint8 caldir_pos_256(VEC3 *from, VEC3 *to)
{
    (void)from; (void)to;
    CHECK(0); /* This case must follow the bounce branch. */
    return 0;
}

static void cammy(const PlayerData *data, int side, int rules)
{
    PLAYER_WORK *p = timing_fighter(data, rules, side, PL_CAMMY);
    PLAYER_WORK *v = p->target_w;
    p->pl_dir = p->disp_dir = !side;
    act_st_set(p, N_SUPER);
    ultimate_projectiles_begin_bee(p);
    p->hit_flag = HR_HIT;
    p->pos.y = v->pos.y = DOT_Y(110);
    p->routine_3 = 1;
    for (int hit = 0; hit <= 1; ++hit) {
        if (hit) ultimate_projectiles_hit(v, p);
        for (seed = 0; seed < 256; ++seed) {
            draws = 0;
            p->dir = side ? 16 : 0;
            int nominal = side ? 0 : 12;
            int delta = hit && rules == RULE_ULTIMATE ? 0 : (int)(seed & 3) - 1;
            killerbee_dir_ck(p, PL24_LW(p));
            CHECK(p->dir == ((nominal + delta) & 31));
            CHECK(draws == 1);
        }
    }
}

static void war_machine(const PlayerData *data, int side, int rules)
{
    PLAYER_WORK *p = timing_fighter(data, rules, side, PL_WAR_MACHINE);
    PLAYER_WORK head = {0}, shot;
    p->pl_dir = p->disp_dir = !side;
    act_st_set(p, N_SUPER);
    ultimate_projectiles_begin_proton(p);
    CHAR_PART_COPY(&head, p);
    head.pl_no = head.work_no = side;
    head.pos.y = 313.5f;
    for (int hit = 0; hit <= 1; ++hit) {
        if (hit) ultimate_projectiles_hit(p->target_w, &shot);
        for (seed = 0; seed < 256; ++seed) {
            int height = shl2e_06_y_tbl[seed & 15];
            if (hit && rules == RULE_ULTIMATE) height = -12 + 3 * (height + 12) / 4;
            memset(&shot, 0, sizeof shot);
            shot.ef_w = &head;
            shot.master_w = p;
            shot.type = 1;
            shot.sub_type = seed & 1;
            shot.ef_no = 0x2e06;
            shot.chain_no = CHAIN_SHL;
            draws = 0;
            hit_work_cnt[side] = 0;
            shl2e_06_part_init(&shot, p);
            CHECK(hit_work_cnt[side] == 1 && hit_work_w[side][0] == &shot);
            CHECK(shot.disp_dir == !side && (side ? shot.spd.x < 0 : shot.spd.x > 0));
            CHECK(shot.pos.y == FMAC(height, 2.142857f, head.pos.y));
            CHECK(draws == 1);
        }
    }
}

static void jill(const PlayerData *data, int side, int rules)
{
    PLAYER_WORK *p = timing_fighter(data, rules, side, PL_JILL);
    PLAYER_WORK rocket;
    p->target_w->pos.y = DOT_Y(180);
    p->pl_dir = p->disp_dir = !side;
    act_st_set(p, N_SUPER);
    ultimate_projectiles_begin_rocket(p);
    for (int hit = 0; hit <= 1; ++hit) {
        if (hit) ultimate_projectiles_hit(p->target_w, &rocket);
        for (int i = 0; i < 4; ++i) {
            memset(&rocket, 0, sizeof rocket);
            rocket.master_w = p;
            rocket.type = 1;
            rocket.sub_type = i;
            rocket.ef_no = 0x1102;
            rocket.chain_no = CHAIN_SHL;
            shl11_02_ew_w = (SHL11_02_LOCAL_W *)&rocket.obj_flag;
            shl11_02_b_init(&rocket);
            CHECK(rocket.pos.y == shl11_02_tbl[i][1] + (hit && rules == RULE_ULTIMATE ? DOT_Y(6) : 0));
            CHECK(rocket.pos.x == (side ? -1 : 1) * shl11_02_tbl[i][0]);
            CHECK(rocket.spd.y == shl11_02_tbl[i][3]);
        }
    }
}

void test_trajectories(const char *disc)
{
    PlayerData bee = timing_load(disc, "PL24_DAT.BIN");
    PlayerData proton = timing_load(disc, "PL2E_DAT.BIN");
    PlayerData rocket = timing_load(disc, "PL11_DAT.BIN");
    for (int side = 0; side < 2; ++side) {
        for (int i = 0; i < 2; ++i) {
            int rules = i == 0 ? RULE_ORIGINAL : RULE_ULTIMATE;
            cammy(&bee, side, rules);
            war_machine(&proton, side, rules);
            jill(&rocket, side, rules);
        }
    }
    seed = draws = 0;
    free(bee.data);
    free(proton.data);
    free(rocket.data);
    puts("Cammy and War Machine: 256 seeds, both sides and rules, before and after a hit. Jill: four spawns.");
}
