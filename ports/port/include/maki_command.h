/* Maki's commands, target chain and throw choice. Directions are numpad
   digits relative to the opponent. This header never reads a controller. */
#ifndef MAKI_COMMAND_H
#define MAKI_COMMAND_H
#include <stdint.h>
#include "maki_moves.h"

enum { MK_LP = 1, MK_HP = 2, MK_LK = 4, MK_HK = 8, MK_PP = 3, MK_KK = 12, MK_MP = 16, MK_MK = 32,
       MK_BOTH_KICKS = 64, MK_BOTH_PUNCHES = 128 };
enum { MK_HCF, MK_QF, MK_QB, MK_MOTIONS };
enum { MK_RUN_NONE, MK_RUN_FORWARD, MK_RUN_BACK };
enum { MK_READY_TICKS = 5, MK_STEP_TICKS = 12, MK_FOLLOW_TICKS = 2 };

typedef struct { uint8_t step, remaining, edge, ready; } MakiMotion;
typedef struct {
    MakiMotion m[MK_MOTIONS];
    uint8_t kicks;               /* ticks left of a pressed pair of kicks */
    uint8_t follow, follow_wait; /* a run's kick, held back for its pair */
} MakiInput;
typedef struct { int move, level; } MakiCommand;
typedef struct { uint8_t ground, special, hyper, bars, wall, vital, run; } MakiContext;

/* A held heavy and a fresh light give the medium strength. */
static inline unsigned maki_medium(unsigned edge, unsigned now) {
    if ((now & MK_PP) == MK_PP && (edge & MK_PP) == MK_LP) edge |= MK_MP;
    if ((now & MK_KK) == MK_KK && (edge & MK_KK) == MK_LK) edge |= MK_MK;
    return edge;
}
/* Specials accept a press or a release, as in CvS2. The supers and Reppu
   Kyaku spend meter or vitality, so a pair has its own bit, set only when
   both buttons go down in the same tick. Letting go of one button while
   pressing the other changes both, but is no pair. */
static inline unsigned maki_edges(unsigned now, unsigned old) {
    unsigned edge = maki_medium((now ^ old) & 15, now);
    if ((now & ~old & MK_PP) == MK_PP) edge |= MK_BOTH_PUNCHES;
    if ((now & ~old & MK_KK) == MK_KK) edge |= MK_BOTH_KICKS;
    return edge;
}
static inline unsigned maki_presses(unsigned now, unsigned old) {
    return maki_medium(now & ~old & 15, now);
}
static inline int maki_strength(unsigned edge, int kick) {
    if (edge & (kick ? MK_MK : MK_MP)) return 1;
    return edge & (kick ? MK_HK : MK_HP) ? 2 : 0;
}

static inline void maki_input_step(MakiInput* in, int dir, unsigned edges) {
    static const char* const sequence[MK_MOTIONS] = {"4123", "236", "214"};
    static const uint8_t buttons[MK_MOTIONS] = {MK_PP, MK_PP | MK_KK, MK_PP | MK_KK};
    unsigned i;
    for (i = 0; i < MK_MOTIONS; ++i) {
        MakiMotion* m = &in->m[i];
        const char* rule = sequence[i];
        if (m->ready && !--m->ready) m->edge = 0;
        if (m->remaining && !--m->remaining) m->step = 0;
        else if (rule[m->step] && dir == rule[m->step] - '0') {
            m->step++;
            /* CvS2 decrements the button timer on the last direction, too. */
            m->remaining = rule[m->step] ? MK_STEP_TICKS : MK_STEP_TICKS - 1;
        }
        if (!rule[m->step] && (edges & buttons[i])) {
            m->edge = (uint8_t)edges;
            m->ready = MK_READY_TICKS;
            m->remaining = m->step = 0;
        }
    }
    if (in->kicks) in->kicks--;
    if (edges & MK_BOTH_KICKS) in->kicks = MK_READY_TICKS;
}
/* The supers first: one quarter circle and both buttons, always for one
   bar. Only the CPU requests higher levels. Reading never consumes
   the input. A super she cannot pay for leaves the special under it. */
static inline MakiCommand maki_command(const MakiInput* in, const MakiContext* c) {
    unsigned f = in->m[MK_QF].edge, b = in->m[MK_QB].edge, h = in->m[MK_HCF].edge;
    if (c->run) {
        if (c->run == MK_RUN_FORWARD && (b & MK_KK)) return (MakiCommand){MK_SAKA, maki_strength(b, 1)};
        if (c->run == MK_RUN_BACK && (f & MK_KK)) return (MakiCommand){MK_HAYAGAKE, maki_strength(f, 1)};
        return (MakiCommand){-1, 0};
    }
    if (c->hyper && c->bars) {
        if (b & MK_BOTH_PUNCHES) return (MakiCommand){MK_RAKUYO, 0};
        if (c->ground && (f & MK_BOTH_PUNCHES)) return (MakiCommand){MK_AJISAI, 0};
        if (c->ground && (f & MK_BOTH_KICKS)) return (MakiCommand){MK_TESSHIN, 0};
    }
    if (c->special && c->ground) {
        if (f & MK_KK) return (MakiCommand){MK_HAYAGAKE, maki_strength(f, 1)};
        if (f & MK_PP) return (MakiCommand){MK_GENKO, maki_strength(f, 0)};
        if (b & MK_KK) return (MakiCommand){MK_SAKA, maki_strength(b, 1)};
        if (in->kicks && c->vital) return (MakiCommand){MK_REPPU, 1};
    } else if (c->special) {
        if (c->wall && (b & MK_PP)) return (MakiCommand){MK_HASSOU_P, maki_strength(b, 0)};
        if (h & MK_PP) return (MakiCommand){MK_TENGU, maki_strength(h, 0)};
        if (c->wall && (b & MK_KK)) return (MakiCommand){MK_HASSOU, maki_strength(b, 1)};
    }
    return (MakiCommand){-1, 0};
}

/* The kick of a run: 0 light, 1 medium, 2 heavy, -1 none. Takes
   maki_presses. A release must not pick one: the kick that started the
   run is still held. */
static inline int maki_followup(unsigned presses) {
    if ((presses & MK_MK) || (presses & MK_KK) == MK_KK) return 1;
    return presses & MK_HK ? 2 : presses & MK_LK ? 0 : -1;
}
/* The same, holding a lone kick two ticks for its pair. Once per tick. */
static inline int maki_follow_step(MakiInput* in, unsigned presses) {
    int kick;
    in->follow |= (uint8_t)(presses & (MK_KK | MK_MK));
    if (!in->follow) return -1;
    kick = maki_followup(in->follow);
    if (kick != 1 && !in->follow_wait) {
        in->follow_wait = MK_FOLLOW_TICKS;
        return -1;
    }
    if (kick != 1 && --in->follow_wait) return -1;
    in->follow = in->follow_wait = 0;
    return kick;
}

/* Normal numbers are PL24's attack animations A0 to A33. maki_pack.h names
   the last four. MK_CHAIN_THROW is the chain's down + heavy
   punch, which first asks the engine for a grab. */
enum { MK_CHAIN_THROW = 254, MK_NO_NORMAL = 255 };
enum { MK_LEVER_BACK = 1, MK_LEVER_FORWARD = 2, MK_LEVER_DOWN = 4, MK_LEVER_UP = 8 };
typedef struct {
    uint8_t prev;                 /* the normal that just hit, or MK_NO_NORMAL */
    uint8_t air, crouch, diagonal;/* diagonal: a jump forward or back */
    uint8_t kick, level;          /* level 0, 1 or 2 */
    uint8_t lever, both;          /* both punches held */
    uint8_t cpu;
    int distance;                 /* between centres, in source pixels */
} MakiNormalAsk;
typedef struct {
    uint8_t no, level, advance, half_x; /* advance: pixels to step once, on the first tick */
} MakiNormal;

static inline MakiNormal maki_normal(const MakiNormalAsk* a) {
    int level = a->level > 2 ? 0 : a->level, d = a->distance < 0 ? -a->distance : a->distance;
    MakiNormal n = {0, (uint8_t)level, 0, 0};
    if (a->air) {
        if (!a->kick && (a->lever & MK_LEVER_DOWN) && (level == 1 || a->both))
            return (MakiNormal){MK_ELBOW, 1, 0, a->diagonal != 0};
        n.no = (uint8_t)((a->diagonal ? 24 : 18) + (a->kick ? 3 : 0) + level);
        return n;
    }
    if (a->prev == MK_CHAIN_HP && !a->kick && level == 2 && a->lever == MK_LEVER_DOWN && !a->cpu)
        return (MakiNormal){MK_CHAIN_THROW, 2, 0, 0};
    if (a->crouch) {
        n.no = (uint8_t)(12 + (a->kick ? 3 : 0) + level);
        return n;
    }
    if (!a->lever && !a->cpu) {
        if (a->prev <= 1 && !a->kick && level == 1) return (MakiNormal){MK_CHAIN_MP, 1, 16, 0};
        if (a->prev == MK_CHAIN_MP && !a->kick && level == 2) return (MakiNormal){MK_CHAIN_HP, 2, 16, 0};
        if (a->prev == MK_CHAIN_HP && a->kick && level == 2) return (MakiNormal){MK_CHAIN_HK, 2, 8, 0};
    }
    {
        static const uint8_t near_[2][3] = {{32, 46, 58}, {48, 48, 42}};
        n.no = (uint8_t)((a->kick ? 6 : 0) + level * 2 + (d >= near_[a->kick != 0][level]));
    }
    return n;
}

/* The host's chain_tbl: the next strength for LP, HP, LK and HK, or -1.
   After the chain's heavy punch the table follows the lever on every tick. */
static inline const signed char* maki_chain(int no, int level, int super_jump, int kick, int lever) {
    static const signed char ground[3][4] = {{1, 2, 1, 2}, {-1, 2, -1, 2}, {-1, -1, -1, -1}};
    static const signed char series[3][4] = {{1, 2, 0, 2}, {-1, 2, 1, 2}, {-1, -1, -1, 2}};
    static const signed char to_kick[4] = {-1, -1, -1, 2}, to_throw[4] = {-1, 2, -1, -1};
    if (level < 0 || level > 2 || no == MK_ELBOW || no == MK_CHAIN_HK || no == MK_CHAIN_THROW) return ground[2];
    if (no == MK_CHAIN_HP) return !lever ? to_kick : lever == MK_LEVER_DOWN ? to_throw : ground[2];
    return super_jump && !kick ? series[level] : ground[level];
}

/* Heavy button near the rival: 0 toss, 1 knees, 2 in the air, -1 none. */
enum { MK_THROW_P, MK_THROW_K, MK_THROW_AIR };
static inline int maki_throw(int air, int crouch, int heavy, int kick, int lever) {
    if (!heavy || crouch) return -1;
    if (lever != MK_LEVER_FORWARD && lever != MK_LEVER_BACK && !(air && (lever & MK_LEVER_DOWN))) return -1;
    return air ? MK_THROW_AIR : kick ? MK_THROW_K : MK_THROW_P;
}
#endif
