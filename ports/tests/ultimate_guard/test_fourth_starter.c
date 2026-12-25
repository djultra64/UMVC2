/* Native Chun-Li stomp, its bounce, the fourth-hit exit and the recovery step. */
#include <stdio.h>

#include "fixture.h"
#include "ultimate_combat.h"
#include "ultimate_routes.h"
#include "pl1b_def.h"

extern const FRAME_BOX frame_box_34[];
extern const FRAME_BOX frame_box_1b[];

typedef struct {
    int health;
    int red_health;
    unsigned hits;
    int combo;
    int damage_combo;
    int meter;
    int bars;
    int victim_meter;
    int victim_bars;
} FightValues;

static FightValues values(const PLAYER_WORK *victim, const PLAYER_WORK *attacker)
{
    return (FightValues){
        victim->vital_new, victim->vital_red,
        vs_sys_work.hit_cnt[attacker->pl_no], victim->dm_hit_cnt, victim->combo_dm_cnt,
        *attacker->gauge, *attacker->gauge_level, *victim->gauge, *victim->gauge_level,
    };
}

static int same_values(FightValues a, FightValues b)
{
    return a.health == b.health && a.red_health == b.red_health &&
           a.hits == b.hits && a.combo == b.combo && a.damage_combo == b.damage_combo &&
           a.meter == b.meter && a.bars == b.bars &&
           a.victim_meter == b.victim_meter && a.victim_bars == b.victim_bars;
}

static void place_contact(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    const HIT_BOX *strike = &attack->hit_box_tbl[attack->frame_box->atck_box & BOX_MASK];
    const HIT_BOX *hurt = &victim->hit_box_tbl[victim->frame_box->body_box2 & BOX_MASK];

    /* Place the strike over an airborne hurtbox without rewriting the
       character's move or a fighter's reaction state. */
    attack->pos.x = victim->pos.x + DOT_X(hurt->x) * (victim->disp_dir ? -1 : 1)
                                 - DOT_X(strike->x) * (attack->disp_dir ? -1 : 1);
    attack->pos.y = victim->pos.y - DOT_Y(hurt->y) + DOT_Y(strike->y);
}

static void collide(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    victim->dm_flag = HIT_PL;
    attack->atck_flag = HIT_PL;
    hit_work_set(attack);
    hit_work_set(victim);
    hit_ck0();
}

static void ready_throw(PLAYER_WORK *victim, PLAYER_WORK *thrower)
{
    const HIT_BOX *reach;
    const HIT_BOX *body;

    thrower->pl_stance = STANCE_AIR;
    thrower->target_w = victim;
    thrower->frame_box = (FRAME_BOX *)&frame_box_1b[3];
    victim->frame_box = (FRAME_BOX *)&frame_box_34[3];
    reach = &thrower->hit_box_tbl[thrower->frame_box->atck_box2 & BOX_MASK];
    body = &victim->hit_box_tbl[victim->frame_box->catch_box];
    thrower->pos.x = victim->pos.x + DOT_X(body->x) * (victim->disp_dir ? -1 : 1)
                                   - DOT_X(reach->x) * (thrower->disp_dir ? -1 : 1);
    thrower->pos.y = victim->pos.y - DOT_Y(body->y) + DOT_Y(reach->y);
    victim->dm_flag = HIT_PL;
}

static void probe_strike(PLAYER_WORK *victim, PLAYER_WORK *probe)
{
    probe->frame_box = (FRAME_BOX *)&frame_box_34[9];
    probe->atck_no = ATCK_STAND_HP;
    probe->hit_flag = 0;
    victim->frame_box = (FRAME_BOX *)&frame_box_34[4];
    place_contact(victim, probe);
    collide(victim, probe);
}

static void victim_step(PLAYER_WORK *victim)
{
    ultimate_tick();
    if (victim->hit_stop) {
        victim->hit_stop--;
        return;
    }
    ultimate_step(victim);
    ultimate_routes_step(victim);
    fixture_move_knockaway(victim);
    pl_wall_ck(victim);
}

#define VERIFY(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d (rules=%d, player=%d, corner=%d): %s\n", \
                __func__, __LINE__, mode, side + 1, corner, #condition); \
        return 1; \
    } \
} while (0)

static int run_stomp_route(int mode, int side, int corner)
{
    fixture_reset(mode, side);
    PLAYER_WORK *attacker = &pl_work[side];
    PLAYER_WORK *victim = &pl_work[side ^ 1];
    PLAYER_WORK *probe = &pl_work[side + 2];

    fixture_prepare_stomp(attacker);
    fixture_prepare_defender(victim);
    attacker->pl_stance = victim->pl_stance = STANCE_AIR;
    attacker->jump_atk_cnt = JATK_ONE;
    victim->pos.y = 1000.0f;
    if (corner) {
        scr_work.eye[0].x = side ? -680.0f : 680.0f;
        victim->pos.x = side ? -965.0f : 965.0f;
    }
    act_st_set(attacker, N_JUMP_AIR);
    act_st_set(victim, N_JUMP_AIR);

    for (int cycle = 0; cycle < 4; cycle++) {
        if (cycle) VERIFY(victim->routine_1 == PL_DAMAGE && !ultimate_can_defend(victim));
        attacker->pos.y = victim->pos.y + 100.0f;
        fixture_input(attacker, 0);
        fixture_input(attacker, KEY_DOWN | KEY_HK);
        VERIFY(pl_nml_atck_ck(attacker));
        VERIFY(attacker->atck_no == pl1b_at_jdown_hk && attacker->frame_box->atck_box);
        victim->frame_box = (FRAME_BOX *)&frame_box_34[4];
        place_contact(victim, attacker);
        FightValues before = values(victim, attacker);

        collide(victim, attacker);
        if (cycle == 3 && mode) {
            VERIFY(same_values(values(victim, attacker), before));
            VERIFY(victim->routine_1 == PL_DAMAGE && victim->dm_no == 1);
            VERIFY(victim->pl_stance == STANCE_AIR && !victim->recover_ng_flag);
            VERIFY(ultimate_routes_protected(victim));
            break;
        }

        VERIFY(victim->vital_new < before.health);
        VERIFY(vs_sys_work.hit_cnt[attacker->pl_no] == before.hits + 1);
        VERIFY(victim->dm_hit_cnt == before.combo + 1);
        VERIFY(!ultimate_routes_protected(victim));
        if (cycle == 3) return 0;

        /* Let the real stomp animation bounce and finish. The victim
           advances through damage on the same clock without a free step. */
        for (int step = 0; step < 48 && attacker->act_st == N_NML_ATCK; step++) {
            if (!victim->hit_stop) VERIFY(!ultimate_can_defend(victim));
            victim_step(victim);
            VERIFY(victim->routine_1 == PL_DAMAGE);
            if (attacker->hit_stop) attacker->hit_stop--;
            else fixture_move_stomp(attacker);
            hit_work_set(attacker);
            hit_work_set(victim);
            hit_ck0();
        }
        VERIFY(attacker->act_st == N_JUMP_AIR);
    }

    probe->be_flag = 1;
    FightValues protected_values = values(victim, attacker);
    int entered_recovery = 0;
    for (int step = 0; step < 60; ++step) {
        VERIFY(!ultimate_can_defend(victim));
        victim_step(victim);
        VERIFY(ultimate_routes_protected(victim));
        if (victim->act_st == N_AIR_RECOVER) {
            entered_recovery = 1;
            break;
        }
        probe_strike(victim, probe);
        VERIFY(!probe->hit_flag && !victim->hit_box_no);
        VERIFY(same_values(values(victim, attacker), protected_values));
    }
    VERIFY(entered_recovery && ultimate_can_defend(victim));

    /* The knockback asked for another action update in this simulation
       step. A real normal is accepted before the collision pass expires
       the protection. A legal throw box cannot recapture in that pass. */
    VERIFY(vs_sys_work.move_again_flag);
    ultimate_step(victim);
    ultimate_routes_step(victim);
    ready_throw(victim, attacker);
    VERIFY(!pl_catch_ck(attacker));
    fixture_input(victim, KEY_LP);
    fixture_move_air_recovery(victim);
    VERIFY(victim->act_st == N_NML_ATCK && victim->atck_no == ATCK_JUMP_LP);
    VERIFY(ultimate_routes_protected(victim));
    VERIFY(!pl_catch_ck(attacker));
    probe_strike(victim, probe);
    VERIFY(!probe->hit_flag && !victim->hit_box_no);
    VERIFY(!ultimate_routes_protected(victim));

    ready_throw(victim, attacker);
    VERIFY(pl_catch_ck(attacker) == victim);
    int health = victim->vital_new;
    probe_strike(victim, probe);
    VERIFY(probe->hit_flag && victim->vital_new < health);
    return 0;
}

int fixture_test_fourth_starter(int mode, int side)
{
    int failures = run_stomp_route(mode, side, 0);

    return failures + run_stomp_route(mode, side, 1);
}
