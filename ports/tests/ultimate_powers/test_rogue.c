#include "fixture.h"

/* Use the native command and startup handlers with the shared motion parser. */
#include "s_pl0a.c"

static int solo_motion(PLAYER_WORK *rogue, Uint16 punches)
{
    fixture_input(rogue, KEY_DOWN);
    CHECK(!solo_hyper_ck(rogue));
    fixture_input(rogue, KEY_DOWN | KEY_BACK);
    CHECK(!solo_hyper_ck(rogue));
    fixture_input(rogue, KEY_BACK | punches);
    return solo_hyper_ck(rogue);
}

static void check_solo_start(PLAYER_WORK *rogue)
{
    CHECK(rogue->act_st == N_SUPER);
    CHECK(rogue->pl_sp_type == pl0a_sp_team);
    CHECK(*rogue->gauge_level == 1);
    team_init(rogue);
    CHECK(*rogue->gauge_level == 0);
    team_wait(rogue);
    CHECK(fixture_flash_cost == 0);
    CHECK(*rogue->gauge_level == 0);
}

void test_rogue(int side, int rules, int abyss_form)
{
    PLAYER_WORK *rogue = &pl_work[side];
    const int enabled = rules == RULE_ULTIMATE && !abyss_form;

    fixture_reset(rules, abyss_form);
    rogue->pl_type = PL_ROGUE;
    PL0A_LW(rogue)->power_type = PL_KEN;
    rogue->tlocal[TM_POWER_1] = 70;
    CHECK(solo_motion(rogue, KEY_PUNCH) == enabled);
    if (enabled) {
        check_solo_start(rogue);
        CHECK(PL0A_LW(rogue)->power_type == PL_KEN);
        CHECK(rogue->tlocal[TM_POWER_1] == 70);
    } else {
        CHECK(*rogue->gauge_level == 1 && rogue->act_st == N_STAND);
    }

    fixture_reset(rules, abyss_form);
    CHECK(!solo_motion(rogue, KEY_HP));
    CHECK(*rogue->gauge_level == 1 && rogue->act_st == N_STAND);

    fixture_reset(rules, abyss_form);
    rogue->cpu_flag = rogue->cpu_sp_flag = 1;
    rogue->cpu_sp_no = pl0a_sp_team;
    rogue->pl_stance = STANCE_AIR;
    CHECK(!solo_hyper_ck(rogue));
    CHECK(*rogue->gauge_level == 1);
    rogue->pl_stance = STANCE_STAND;
    *rogue->gauge_level = 0;
    CHECK(!solo_hyper_ck(rogue));
    *rogue->gauge_level = 1;
    CHECK(solo_hyper_ck(rogue) == enabled);
    if (!enabled) return;

    check_solo_start(rogue);

    fixture_reset(rules, abyss_form);
    CHECK(solo_motion(rogue, KEY_PUNCH));
    *rogue->gauge_level = 0;
    team_init(rogue);
    CHECK(*rogue->gauge_level == 0 && rogue->act_st == N_STAND);
    CHECK(fixture_flash_cost == -1);
}
