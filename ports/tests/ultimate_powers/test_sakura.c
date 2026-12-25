#include "fixture.h"

/* The command reader and the phases use the same counters as standard play. */
#include "s_pl22.c"

static int transform(PLAYER_WORK *sakura)
{
    fixture_input(sakura, KEY_BACK);
    CHECK(!dark_ck(sakura));
    fixture_input(sakura, KEY_DOWN);
    CHECK(!dark_ck(sakura));
    fixture_input(sakura, KEY_DOWN | KEY_BACK | KEY_LK);
    return dark_ck(sakura);
}

static void teleport(PLAYER_WORK *sakura, Uint16 direction)
{
    Uint8 (*command)(PLAYER_WORK *) = direction == KEY_FORWARD ? ashura_f_ck : ashura_b_ck;

    fixture_input(sakura, direction);
    CHECK(!command(sakura));
    fixture_input(sakura, KEY_DOWN);
    CHECK(!command(sakura));
    fixture_input(sakura, KEY_DOWN | direction | KEY_PUNCH);
    CHECK(command(sakura));
    ashura_f_init(sakura);
}

static void finish_teleport(PLAYER_WORK *sakura, int vulnerable)
{
    int step;

    fixture_animation_end = 1;
    sakura->routine_2 = 3; /* the last step of pose 44 */
    ashura_f_end(sakura);
    fixture_animation_end = 0;
    if (!vulnerable) {
        CHECK(sakura->act_st == N_STAND);
        return;
    }
    CHECK(sakura->char_no.b.grp == Char_Stand);
    CHECK(sakura->routine_2 == ASHURA_VULNERABLE);
    for (step = 0; step < 11; ++step) {
        ashura_recover(sakura);
        CHECK(sakura->act_st == N_SUPER);
    }
    ashura_recover(sakura);
    CHECK(sakura->act_st == N_STAND);
}

static void test_teleports(PLAYER_WORK *sakura, int rules, int abyss_form, int enabled)
{
    PLAYER_WORK *mirror = sakura->target_w;

    fixture_reset(rules, abyss_form);
    sakura->pl_type = mirror->pl_type = PL_SAKURA;
    sakura->obj_flag = mirror->obj_flag = 1;

    fixture_steps(1);
    teleport(sakura, KEY_FORWARD);
    finish_teleport(sakura, 0);
    fixture_steps(80);
    teleport(sakura, KEY_BACK);
    /* A hit interrupts this activation after it started. */
    sakura->routine_1 = PL_DAMAGE;
    sakura->act_st = N_DAMAGE;
    sakura->hit_stop = 1;
    fixture_steps(150);
    sakura->hit_stop = 0;
    sakura->routine_1 = PL_NORM;
    pl_stand_ret(sakura);
    vs_sys_work.game_stop = 1;
    fixture_steps(150);
    vs_sys_work.game_stop = 0;
    fixture_steps(69);
    teleport(mirror, KEY_FORWARD);
    finish_teleport(mirror, 0);
    teleport(sakura, KEY_FORWARD);
    finish_teleport(sakura, enabled);

    fixture_reset(rules, abyss_form);
    sakura->pl_type = PL_SAKURA;
    sakura->obj_flag = 1;
    fixture_steps(1);
    teleport(sakura, KEY_FORWARD);
    finish_teleport(sakura, 0);
    fixture_steps(80);
    teleport(sakura, KEY_BACK);
    finish_teleport(sakura, 0);
    fixture_steps(70);
    teleport(sakura, KEY_FORWARD);
    finish_teleport(sakura, 0);
    sakura->vital_new = 0;
    fixture_steps(1);
    sakura->vital_new = 144;
    teleport(sakura, KEY_BACK);
    finish_teleport(sakura, 0);
}

void test_sakura(int side, int rules, int abyss_form)
{
    PLAYER_WORK *sakura = &pl_work[side];
    const int enabled = rules == RULE_ULTIMATE && !abyss_form;
    const int cost = enabled ? 2 : 3;

    fixture_reset(rules, abyss_form);
    sakura->pl_type = PL_SAKURA;
    *sakura->gauge_level = cost - 1;
    CHECK(!transform(sakura));
    CHECK(*sakura->gauge_level == cost - 1 && !sakura->obj_flag);

    fixture_reset(rules, abyss_form);
    sakura->pl_type = PL_SAKURA;
    *sakura->gauge_level = cost;
    CHECK(transform(sakura));
    sp_dark(sakura);
    CHECK(sakura->obj_flag);
    CHECK(*sakura->gauge_level == (enabled ? 0 : cost));
    sp_dark(sakura);
    CHECK(fixture_flash_cost == (enabled ? 0 : cost));
    CHECK(*sakura->gauge_level == 0);

    fixture_reset(rules, abyss_form);
    sakura->pl_type = PL_SAKURA;
    sakura->obj_flag = 1;
    sakura->cpu_flag = sakura->cpu_sp_flag = 1;
    sakura->cpu_sp_no = pl22_sp_shungoku;
    *sakura->gauge_level = 2;
    CHECK(!shungoku_ck(sakura));
    *sakura->gauge_level = 3;
    CHECK(shungoku_ck(sakura));
    CHECK(sakura->pl_sp_type == pl22_sp_shungoku);

    test_teleports(sakura, rules, abyss_form, enabled);
}
