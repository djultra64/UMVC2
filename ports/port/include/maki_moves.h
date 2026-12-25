#ifndef MAKI_MOVES_H
#define MAKI_MOVES_H
#include "maki_pack.h"

#ifndef PL_MAKI
#define PL_MAKI 63
#endif

/* The first eleven commands keep PL24's order. Each bar price has its own
   ID, so a delayed hyper keeps both its price and its power. */
enum {
    MK_GENKO, MK_HAYAGAKE, MK_TENGU, MK_HASSOU, MK_REPPU,
    MK_AJISAI, MK_RAKUYO, MK_TESSHIN, MK_TAUNT, MK_COUNTER, MK_SAKA,
    MK_SNAP, MK_AJISAI2, MK_AJISAI3, MK_RAKUYO2, MK_RAKUYO3,
    MK_TESSHIN2, MK_TESSHIN3, MK_HASSOU_P, MK_MOVES
};

/* 600 of CvS2's vitality on Marvel's 144-point scale. */
enum { MK_REPPU_LIFE = 6 };

/* The hop throw's release beside the end of the stage, after maki_pack.h's
   rows, and the share of 32 that Tengu Daoshi keeps on a rival her own
   blows already hold in the air. */
enum { MK_AT_CORNER = MK_AT_ASSIST_SLIDE + 1, MK_TENGU_COMBO = 23 };

static inline int maki_is_hyper(int move) {
    return (move >= MK_AJISAI && move <= MK_TESSHIN) || (move >= MK_AJISAI2 && move <= MK_TESSHIN3);
}
static inline int maki_hyper_cost(int move) {
    switch (move) {
    case MK_AJISAI2: case MK_RAKUYO2: case MK_TESSHIN2: return 2;
    case MK_AJISAI3: case MK_RAKUYO3: case MK_TESSHIN3: return 3;
    default: return 1;
    }
}
/* base is one of the three one-bar IDs. */
static inline int maki_hyper(int base, int bars) {
    return bars < 2 ? base : MK_AJISAI2 + (base - MK_AJISAI) * 2 + (bars > 2);
}
static inline int maki_hyper_base(int move) {
    return move >= MK_AJISAI2 && move <= MK_TESSHIN3 ? MK_AJISAI + (move - MK_AJISAI2) / 2 : move;
}
/* The host's atck_pk: 1 for the moves ordered with a kick. */
static inline int maki_is_kick(int move) {
    return move == MK_HAYAGAKE || move == MK_SAKA || move == MK_HASSOU || move == MK_REPPU ||
           move == MK_TESSHIN || move == MK_TESSHIN2 || move == MK_TESSHIN3;
}
#endif
