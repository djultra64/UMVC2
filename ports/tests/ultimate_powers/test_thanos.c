#include "fixture.h"

#include "ultimate_routes.h"

PLAYER_WORK *pl36_catch_ck(PLAYER_WORK *fighter);
void pl36_catch_set(PLAYER_WORK *fighter);
void pl36_catch(PLAYER_WORK *fighter);

static FRAME_BOX frames[60];
static HIT_BOX boxes[98];

static void setup_jump(PLAYER_WORK *thanos, PLAYER_WORK *victim)
{
    memset(frames, 0, sizeof frames);
    memset(boxes, 0, sizeof boxes);
    thanos->pl_type = PL_THANOS;
    thanos->atck_lever = KEY_FORWARD;
    thanos->atck_level = 1;
    thanos->pl_stance = victim->pl_stance = STANCE_AIR;
    thanos->pos.y = victim->pos.y = 100.0f;
    thanos->frame_box_tbl = victim->frame_box_tbl = frames;
    thanos->hit_box_tbl = victim->hit_box_tbl = boxes;
    thanos->frame_box = &frames[58];
    victim->frame_box = &frames[59];
    thanos->disp_dir = thanos->pl_no == 0;
    victim->disp_dir = thanos->disp_dir ^ 1;
    thanos->scale.x = thanos->scale.y = victim->scale.x = victim->scale.y = 1.0f;
    frames[58].atck_box2 = frames[59].atck_box2 = (Sint16)(0x8000 | 97);
    frames[59].catch_box = 1;
    boxes[97] = (HIT_BOX){-26, 13, -68, 9};
    boxes[1] = (HIT_BOX){0, 10, -68, 15};
    victim->pos.x = thanos->disp_dir ? 40.0f : -40.0f;
    victim->dm_flag = 0x80;
}

static void start_hold(PLAYER_WORK *thanos, PLAYER_WORK *victim)
{
    CHECK(pl36_catch_ck(thanos) == victim);
    CHECK(thanos->catch_no == ULTIMATE_THANOS_AIR_THROW);
    thanos->catch_w = victim;
    victim->catch_w = thanos;
    victim->catch_no = thanos->catch_no;
    thanos->routine_1 = PL_CATCH;
    victim->routine_1 = PL_CAUGHT;
    victim->catch_type = 0;
    pl36_catch_set(thanos);
    thanos->hit_stop = 0; /* run the active hold after the initial freeze */
}

static void check_protection(PLAYER_WORK *victim)
{
    Sint8 recovery_frames[sizeof(CHAR_DATA) * 2] = {0};

    /* The caught damage handler applies protection on the release hit. */
    ultimate_routes_protect(victim);
    victim->routine_2 = 1;
    victim->recover_timer = 1;
    CHECK(!ultimate_can_defend(victim));
    ultimate_routes_step(victim);
    ultimate_routes_end_step();
    CHECK(ultimate_routes_protected(victim));
    victim->recover_timer = 0;
    CHECK(ultimate_can_defend(victim));
    ultimate_routes_step(victim);
    CHECK(ultimate_routes_protected(victim));
    ultimate_routes_end_step();
    CHECK(!ultimate_routes_protected(victim));

    victim->routine_2 = 2;
    victim->pl_stance = STANCE_DOWN;
    victim->escape_timer = 1;
    victim->ukemi_flag = 120;
    CHECK(!ultimate_can_defend(victim));
    victim->routine_3 = 3;
    CHECK(ultimate_can_defend(victim));
    victim->escape_timer = -1;
    CHECK(!ultimate_can_defend(victim));

    victim->routine_2 = 3;
    victim->pl_stance = STANCE_AIR;
    victim->pl_type = PL_DHALSIM;
    victim->cg_adrs = recovery_frames;
    victim->cg_ctr = 1;
    CHECK(!ultimate_can_defend(victim));
    recovery_frames[sizeof(CHAR_DATA) + 1] = 1;
    CHECK(ultimate_can_defend(victim));
    victim->cg_adrs = NULL;
}

static void check_recapture_gate(PLAYER_WORK *thanos, PLAYER_WORK *victim)
{
    setup_jump(thanos, victim);
    victim->act_st = N_JUMP_AIR;
    victim->sjump_flag = 1;
    CHECK(pl36_catch_ck(thanos) == victim);
    ultimate_routes_protect(victim);
    CHECK(!pl36_catch_ck(thanos));
    ultimate_routes_step(victim);
    CHECK(!pl36_catch_ck(thanos));
    ultimate_routes_end_step();
    CHECK(pl36_catch_ck(thanos) == victim);
}

void test_thanos(int side, int rules, int abyss_form)
{
    PLAYER_WORK *thanos = &pl_work[side];
    PLAYER_WORK *victim = &pl_work[side ^ 1];
    const int enabled = rules == RULE_ULTIMATE && !abyss_form;
    HIT_DATA *throw_hit;
    int facing;
    int step;

    fixture_reset(rules, abyss_form);
    setup_jump(thanos, victim);
    CHECK((pl36_catch_ck(thanos) == victim) == enabled);
    thanos->cpu_flag = 1;
    thanos->atck_lever = KEY_BACK;
    thanos->frame_box = &frames[59];
    CHECK((pl36_catch_ck(thanos) == victim) == enabled);
    thanos->atck_pk = 1;
    CHECK(!pl36_catch_ck(thanos));
    thanos->atck_pk = 0;
    victim->pos.x *= 3;
    CHECK(!pl36_catch_ck(thanos));
    victim->pos.x /= 3;

    thanos->pl_stance = victim->pl_stance = STANCE_STAND;
    thanos->pos.y = victim->pos.y = 0.0f;
    CHECK(pl36_catch_ck(thanos) == victim);
    CHECK(thanos->catch_no == 0);
    thanos->pl_stance = victim->pl_stance = STANCE_AIR;
    thanos->pos.y = victim->pos.y = 100.0f;

    if (!enabled) {
        victim->catch_w = thanos;
        victim->catch_no = ULTIMATE_THANOS_AIR_THROW;
        CHECK(!ultimate_thanos_air_throw_data(victim));
        return;
    }

    facing = thanos->disp_dir;
    start_hold(thanos, victim);
    CHECK(thanos->disp_dir == (facing ^ 1));
    for (step = 0; step < 15; ++step) {
        pl36_catch(thanos);
        CHECK(victim->catch_type == 0);
    }
    pl36_catch(thanos);
    CHECK(thanos->routine_1 == PL_NORM);
    CHECK(victim->catch_type == ULTIMATE_THANOS_AIR_THROW_REACTION);
    CHECK(thanos->disp_dir == (facing ^ 1));
    CHECK(victim->pl_dir != thanos->pl_dir);
    throw_hit = ultimate_thanos_air_throw_data(victim);
    CHECK(throw_hit && throw_hit->damage == 12 && throw_hit->vector == 24);
    check_protection(victim);
    victim->catch_no |= CATCH_ESC_NG | CATCH_ESC2_NG;
    CHECK(!ultimate_thanos_air_throw_data(victim)); /* Death Sphere catch */

    fixture_reset(rules, abyss_form);
    setup_jump(thanos, victim);
    start_hold(thanos, victim);
    victim->routine_1 = PL_NORM; /* a successful native throw break */
    pl36_catch(thanos);
    CHECK(thanos->routine_1 == PL_NORM);
    CHECK(victim->catch_type == 0 && !ultimate_routes_protected(victim));

    fixture_reset(rules, abyss_form);
    check_recapture_gate(thanos, victim);
}
