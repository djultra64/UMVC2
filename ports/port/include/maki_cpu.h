/* Arcade choices for Maki. The converter, the DC module and the tests share
   them. No engine state is read or written here. */
#ifndef MAKI_CPU_H
#define MAKI_CPU_H
#include "fighter_cpu.h"
#include "maki_command.h"

/* Enough vitality left for the computer to risk Reppu Kyaku: a quarter. */
enum { MK_CPU_LIFE = 36 };

/* The lists that differ from the shared ones in build_cpu. Each is a
   complete em_script.c list: 17 is SP_CMD( no, renda, pk, level, lever ),
   6 and 7 crouch and stand, 11 punches, 3 and 8 finish. She has no projectile,
   so the run covers the long range. Launching answers a jump without
   spending vitality. */
static inline void maki_cpu_scripts(uint8_t (*code)[16]) {
    static const struct { uint8_t tactic, list[10]; } own[] = {
        {FC_SHOT,       {17, MK_HAYAGAKE, 0, 1, 1, 0, 4, 9, 3}},
        {FC_RUSH,       {17, MK_GENKO, 0, 0, 1, 0, 3}},
        {FC_HOP,        {17, MK_SAKA, 0, 1, 1, 0, 3}},
        {FC_RISE,       {17, MK_REPPU, 0, 1, 1, 0, 3}},
        {FC_COUNTER,    {11, 0, 17, MK_GENKO, 0, 0, 0, 0, 8}},
        {FC_ANTI_AIR,   {6, 11, 1, 7, 8}},
        {FC_HYPER_SHOT, {17, MK_TESSHIN, 0, 1, 0, 0, 3}},
        {FC_HYPER_RISE, {17, MK_AJISAI, 0, 0, 0, 0, 3}},
        {FC_HYPER_KICK, {17, MK_AJISAI, 0, 0, 0, 0, 3}},
        {FC_FINISH,     {17, MK_RAKUYO3, 0, 0, 2, 0, 3}}
    };
    unsigned i, j;
    for (i = 0; i < sizeof own / sizeof *own; ++i)
        for (j = 0; j < sizeof code[0]; ++j) code[own[i].tactic][j] = j < sizeof own[i].list ? own[i].list[j] : 0;
}

/* An order from a script or the confirm routine, checked against the same
   limits as the player's. A level above her meter uses what is there. */
static inline MakiCommand maki_cpu_command(int move, int level, const MakiContext* c) {
    const MakiCommand none = {-1, 0};
    if (level < 0 || level > 2) level = 2;
    if (c->run)
        return move == (c->run == MK_RUN_FORWARD ? MK_SAKA : MK_HAYAGAKE) ? (MakiCommand){move, level} : none;
    if (maki_is_hyper(move)) {
        int base = maki_hyper_base(move), cost = move == base ? level + 1 : maki_hyper_cost(move);
        if (!c->hyper || !c->bars || (!c->ground && base != MK_RAKUYO)) return none;
        if (cost > c->bars) cost = c->bars;
        return (MakiCommand){maki_hyper(base, cost), cost - 1};
    }
    if (!c->special) return none;
    switch (move) {
    case MK_GENKO: case MK_HAYAGAKE: case MK_SAKA: return c->ground ? (MakiCommand){move, level} : none;
    case MK_REPPU: return c->ground && c->vital ? (MakiCommand){move, level} : none;
    case MK_TENGU: return !c->ground ? (MakiCommand){move, level} : none;
    case MK_HASSOU: case MK_HASSOU_P: return !c->ground && c->wall ? (MakiCommand){move, level} : none;
    default: return none;
    }
}

/* What ends a run: 0 to 2 a kick, 3 the turn into the other run, -1 run on.
   Rolls 0 to 6 of 16 and their distances are PL24's. Other rolls would let
   her run past the rival. Here she slides or hops. Draw the roll once per run.
   distance is in source pixels, ticks what is left of the sixty. */
static inline int maki_cpu_follow(int run, unsigned roll, int distance, int ticks) {
    roll &= 15;
    if (run == MK_RUN_BACK) return roll < 3 && ticks < 20 ? (int)roll : -1;
    if (run != MK_RUN_FORWARD) return -1;
    if (roll < 2) return distance < 48 ? 0 : -1;
    if (roll > 3 && roll < 7) return distance < 64 ? 3 : -1;
    if (roll == 2 || (roll > 6 && roll < 12)) return distance < 112 ? 1 : -1;
    return distance < 96 ? 2 : -1;
}
#endif
