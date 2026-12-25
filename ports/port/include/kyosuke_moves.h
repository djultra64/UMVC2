#ifndef KYOSUKE_MOVES_H
#define KYOSUKE_MOVES_H

#define PL_KYOSUKE 59

/* Shared by the converter, the CPU scripts and the in-game routines. */
enum {
    KY_AT_LAUNCH = 8,   /* ATCK_CROUCH_HP, within the engine's 18 normal attacks */
    KY_AT_THROW_P = 19, /* keep the remaining IDs stable after retiring the command uppercut */
    KY_AT_THROW_K, KY_AT_THROW_AIR, KY_AT_TAG, KY_AT_SNAP,
    KY_AT_DYNAMIC
};

#define	KY_SP_CUTTER		0	/* Cross Cutter, on the ground */
#define	KY_SP_UPPER			1	/* Lightning Upper */
#define	KY_SP_GENEI			2	/* Genei Kick */
#define	KY_SP_JGENEI		3	/* Genei Kick in the air */
#define	KY_SP_JCUTTER		4	/* Cross Cutter in the air */
#define	KY_SP_SCUTTER		5	/* Super Cross Cutter (hyper) */
#define	KY_SP_DGENEI		6	/* Double Genei Kick (hyper), on the ground or in the air */
#define	KY_SP_HOP			7	/* Shadow Breaker, the hop */
#define	KY_SP_TAUNT			8
#define	KY_SP_SUPPER		9	/* Super Lightning Upper (hyper) */
#define	KY_SP_GRAB			10	/* the Final Symphony (level 3 hyper) */
#define	KY_SP_SNAPBACK		11

/* Effect animations in group 22, shared by the moves and their projection. */
#define	KY_EF_GENEI			20
#define	KY_EF_GROUND		25	/* ground bolt on a confirmed blow */
#define	KY_EF_DOUBLE_FIRST	31	/* 27 is just the first picture, held indefinitely */
#define	KY_EF_DOUBLE_RISE	36

/* CPU choices, command checks, flash payment and team prepayment must agree. */
enum { KY_SYMPHONY_COST = 3 };
static inline int kyosuke_hyper_cost(int move) {
    return move == KY_SP_GRAB ? KY_SYMPHONY_COST : 1;
}

#endif
