/* Each role indexes a native command list in the added fighter's own data.
   Profiles without a tactical table continue to use the engine's dice. */
#ifndef FIGHTER_CPU_H
#define FIGHTER_CPU_H

enum FighterTactic {
    FC_APPROACH, FC_JAB, FC_KICK, FC_SHOT, FC_RUSH, FC_HOP, FC_ASSIST, FC_CLOSE,
    FC_BLOCK, FC_RISE, FC_COUNTER, FC_STEP, FC_FOLLOW, FC_LAUNCH, FC_LOW,
    FC_HYPER_SHOT, FC_HYPER_RISE, FC_HYPER_KICK, FC_FINISH, FC_TAG, FC_WAIT,
    FC_ANTI_AIR, FC_DEFEND, FC_RETREAT, FC_COUNT
};

struct PLAYER_WORK;
typedef struct FighterCpu {
    int close, reach, grab;       /* world units between the fighters' centres */
    int finisher_cost;
    int rise_min_health;          /* use a launcher below this threshold if the anti-air costs vitality */
    int (*confirm)(struct PLAYER_WORK*, int level);
} FighterCpu;

typedef struct {
    int distance, level, health, bars;
    int airborne, attacking, can_assist, can_tag;
} FighterSituation;

int fighter_cpu_choose(const FighterCpu*, const FighterSituation*, unsigned roll);
#endif
