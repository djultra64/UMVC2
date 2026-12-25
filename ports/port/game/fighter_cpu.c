#include "fighter_cpu.h"

/* Use the roll the interpreter already drew. Make a new decision only when
   it starts a list, so the difficulty never changes halfway through a move. */
int fighter_cpu_choose(const FighterCpu* p, const FighterSituation* s, unsigned roll) {
    unsigned skill = s->level > 7 ? 7 : s->level < 0 ? 0 : (unsigned)s->level;
    roll &= 31;
    if (s->attacking && roll < 5 + 2 * skill) return FC_BLOCK;
    if (s->airborne && s->distance <= p->reach) {
        if (s->bars && roll < skill) return FC_HYPER_RISE;
        if (roll >= 16 + 2 * skill) return FC_STEP;
        return s->health < p->rise_min_health ? FC_LAUNCH : FC_RISE;
    }
    if (s->distance > p->reach && s->can_tag && s->health <= 42 && roll < 5 + skill)
        return FC_TAG;
    if (s->can_assist && roll >= 26 && roll < 28 + skill) return FC_ASSIST;
    if (roll >= 25 + skill) return FC_WAIT;
    if (!s->airborne && p->finisher_cost > 0 && s->bars >= p->finisher_cost &&
        s->distance <= p->grab && roll < 3 + skill) return FC_FINISH;
    if (s->distance > p->reach) {
        if (s->bars && !s->airborne && roll < skill) return FC_HYPER_SHOT;
        return roll < 10 ? FC_SHOT : FC_CLOSE;
    }
    if (s->distance > p->close) {
        if (s->bars && roll < skill) return FC_HYPER_KICK;
        if (roll < 13) return FC_APPROACH;
        return roll < 20 ? FC_RUSH : FC_HOP;
    }
    if (s->bars && roll < 2 + skill) return FC_HYPER_KICK;
    if (roll < 6 + skill) return FC_LAUNCH;
    if (roll < 10 + skill) return FC_LOW;
    if (roll < 20) return FC_JAB;
    return roll < 24 ? FC_RUSH : FC_KICK;
}
