#include "player.h"
#include "training_damage.h"

static TrainingDamage training_stats[2] = { { .stun = 80 }, { .stun = 80 } };

static int training_fight(void)
{
    return Sys->home_mode == HOME_TRAINING && vs_sys_work.vs_st == VS_FIGHT;
}

void host_training_damage_reset(void)
{
    training_stats[0] = training_stats[1] = (TrainingDamage){ .stun = 80 };
}

const TrainingDamage *host_training_damage(int player)
{
    return (unsigned)player < 2 ? &training_stats[player] : NULL;
}

void host_training_damage_tick(void)
{
    if (!training_fight())
        return;

    for (int player = 0; player < 2; ++player) {
        const PLAYER_WORK *defender = vs_sys_work.team_w[player ^ 1][0];
        if (defender)
            training_stats[player].stun = defender->stun_cnt;
    }
}

void host_training_damage_hits(int player, int count, int new_combo)
{
    if (!training_fight() || (unsigned)player >= 2 || count <= 0)
        return;

    TrainingDamage *side = &training_stats[player];
    if (new_combo) {
        side->hits = 0;
        side->damage = 0;
        side->last_hit = 0;
        side->stun_damage = 0;
    }

    side->hits += count;
    if (side->hits > side->max_hits)
        side->max_hits = side->hits;
}

void host_training_damage_contact(int player, int damage, int stun, int combo_active)
{
    if (!training_fight() || (unsigned)player >= 2 || damage < 0)
        return;

    if (!combo_active) {
        if (!damage && stun <= 0)
            return;
        host_training_damage_hits(player, 1, 1);
    }

    TrainingDamage *side = &training_stats[player];
    side->last_hit = damage;
    side->damage += damage;
    if (stun > 0)
        side->stun_damage += stun;

    if (side->last_hit > side->max_hit)
        side->max_hit = side->last_hit;
    if (side->damage > side->max_damage)
        side->max_damage = side->damage;
}
