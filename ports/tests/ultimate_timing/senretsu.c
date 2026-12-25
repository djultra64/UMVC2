#include <stdio.h>

#include "timing.h"

#include "s_pl1b.c"

static Timing senretsu(const PlayerData *data, int side, int rules, int lights)
{
    PLAYER_WORK *fighter = timing_fighter(data, rules, side, PL_CHUN_LI);
    Timing timing = {0};
    int step;

    timing_confirm(fighter, lights);
    timing_input(fighter, KEY_DOWN);
    CHECK(!senretsu_ck(fighter));
    timing_input(fighter, KEY_DOWN | KEY_FORWARD);
    CHECK(!senretsu_ck(fighter));
    timing_input(fighter, KEY_FORWARD | KEY_KICK);
    CHECK(senretsu_ck(fighter));
    timing_input(fighter, 0);

    for (step = 1; step <= 160; ++step) {
        sp_senretsu(fighter);
        if (fighter->act_st == N_STAND) break;
        if (fighter->routine_2 == 2) ++timing.action_steps;
        timing_record(&timing, fighter, step);
    }
    CHECK(step <= 160 && !*fighter->gauge_level);
    timing.total_steps = step;
    return timing;
}

void test_senretsu(const PlayerData *data)
{
    int side;
    for (side = 0; side < 2; ++side) {
        char label[32];
        Timing original = senretsu(data, side, RULE_ORIGINAL, 0);
        Timing original_confirmed = senretsu(data, side, RULE_ORIGINAL, 2);
        Timing ultimate = senretsu(data, side, RULE_ULTIMATE, 0);
        Timing single_light = senretsu(data, side, RULE_ULTIMATE, 1);
        Timing ultimate_confirmed = senretsu(data, side, RULE_ULTIMATE, 2);

        snprintf(label, sizeof label, "P%d Senretsu Kyaku", side + 1);
        timing_compare(label, original, original_confirmed, ultimate, ultimate_confirmed);
        CHECK(single_light.first_active == original.first_active);
        CHECK(single_light.total_steps == original.total_steps);
        CHECK(original.action_steps == 60);
        CHECK(original_confirmed.action_steps == original.action_steps);
        CHECK(ultimate.action_steps == original.action_steps);
        CHECK(ultimate_confirmed.action_steps == original.action_steps);
        printf("  first active window %d -> %d, second active step %d -> %d\n",
               original.first_active_steps, ultimate_confirmed.first_active_steps,
               original.second_active, ultimate_confirmed.second_active);
    }
}
