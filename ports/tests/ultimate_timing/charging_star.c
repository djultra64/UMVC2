#include <stdio.h>

#include "timing.h"

#include "s_pl0b.c"

static Timing charging_star(const PlayerData *data, int side, int shield,
                            int rules, int lights, int contact)
{
    PLAYER_WORK *fighter = timing_fighter(data, rules, side, PL_CAPTAIN_AMERICA);
    PL0B_LOCAL_W *local = PL0B_LW(fighter);
    Timing timing = {0};
    int step;
    int saw_variant = 0;

    local->shield_st = !shield;
    timing_confirm(fighter, lights);
    timing_input(fighter, KEY_DOWN);
    CHECK(!hcharge_ck(fighter));
    timing_input(fighter, KEY_DOWN | KEY_FORWARD);
    CHECK(!hcharge_ck(fighter));
    timing_input(fighter, KEY_FORWARD | KEY_KICK);
    CHECK(hcharge_ck(fighter));
    timing_input(fighter, 0);

    for (step = 1; step <= 160; ++step) {
        if (fighter->routine_2) {
            CHECK(fighter->routine_2 == (shield ? 2 : 1));
            saw_variant = 1;
            if (contact && fighter->routine_3 == 2) fighter->hit_flag = HR_HIT;
        }
        sp_hcharge(fighter, local);
        if (fighter->act_st == N_STAND) break;
        timing_record(&timing, fighter, step);
    }
    CHECK(step <= 160 && saw_variant);
    CHECK(!*fighter->gauge_level);
    timing.total_steps = step;
    return timing;
}

void test_charging_star(const PlayerData *data)
{
    int side, shield, hit;

    for (side = 0; side < 2; ++side) {
        for (shield = 0; shield <= 1; ++shield) {
            for (hit = 0; hit <= 1; ++hit) {
                char label[120];
                Timing original = charging_star(data, side, shield, RULE_ORIGINAL, 0, hit);
                Timing original_confirmed = charging_star(data, side, shield, RULE_ORIGINAL, 2, hit);
                Timing ultimate = charging_star(data, side, shield, RULE_ULTIMATE, 0, hit);
                Timing single_light = charging_star(data, side, shield, RULE_ULTIMATE, 1, hit);
                Timing ultimate_confirmed = charging_star(data, side, shield, RULE_ULTIMATE, 2, hit);

                snprintf(label, sizeof label, "P%d Hyper Charging Star %s shield, %s",
                         side + 1, shield ? "with" : "without", hit ? "dash contact" : "whiff");
                timing_compare(label, original, original_confirmed, ultimate, ultimate_confirmed);
                CHECK(single_light.first_active == original.first_active);
                CHECK(single_light.total_steps == original.total_steps);
                CHECK(ultimate_confirmed.active_steps == original.active_steps);
            }
        }
    }
}
