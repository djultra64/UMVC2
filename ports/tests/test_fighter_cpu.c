/* Arcade decisions use a fighter's own scripts. No game files are required. */
#include "fighter_cpu.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    FighterCpu profile = {.close = 120, .reach = 225, .grab = 155, .finisher_cost = 3};
    FighterSituation s = {.distance = 480, .level = 2, .health = 144};
    unsigned seen = 0;
    for (unsigned roll = 0; roll < 32; ++roll) {
        int a = fighter_cpu_choose(&profile, &s, roll);
        assert(a == FC_CLOSE || a == FC_SHOT || a == FC_WAIT);
        seen |= 1u << a;
    }
    assert((seen & (1u << FC_CLOSE)) && (seen & (1u << FC_SHOT)));
    s.distance = 90;
    s.level = 7;
    s.can_assist = 1;
    s.can_tag = 1;
    for (int bars = 0; bars <= 3; ++bars) {
        s.bars = bars;
        seen = 0;
        for (unsigned roll = 0; roll < 32; ++roll) {
            int a = fighter_cpu_choose(&profile, &s, roll);
            assert(a >= 0 && a < FC_COUNT && a != FC_TAG);
            if (!bars) assert(a != FC_HYPER_KICK && a != FC_HYPER_SHOT && a != FC_HYPER_RISE);
            if (bars < 3) assert(a != FC_FINISH);
            seen |= 1u << a;
        }
        assert(seen & (1u << FC_LAUNCH));
        assert(!!(seen & (1u << FC_FINISH)) == (bars == 3));
    }
    s.distance = 370;
    s.health = 24;
    assert(fighter_cpu_choose(&profile, &s, 0) == FC_TAG);
    s.can_tag = 0;
    assert(fighter_cpu_choose(&profile, &s, 0) != FC_TAG);
    s.distance = 130;
    s.airborne = 1;
    assert(fighter_cpu_choose(&profile, &s, 0) == FC_HYPER_RISE);
    s.bars = 0;
    assert(fighter_cpu_choose(&profile, &s, 0) == FC_RISE);
    s.attacking = 1;
    assert(fighter_cpu_choose(&profile, &s, 0) == FC_BLOCK);
    s.airborne = s.attacking = 0;
    s.distance = 125;
    s.bars = 3;
    profile.grab = 100;
    for (unsigned roll = 0; roll < 32; ++roll) assert(fighter_cpu_choose(&profile, &s, roll) != FC_FINISH);
    /* Simulate another fighter with different reach and cost. */
    profile.grab = 140;
    profile.finisher_cost = 2;
    s.bars = 2;
    assert(fighter_cpu_choose(&profile, &s, 0) == FC_FINISH);
    puts("fighter_cpu ok");
}
