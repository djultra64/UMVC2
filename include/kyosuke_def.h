#ifndef KYOSUKE_DEF_H
#define KYOSUKE_DEF_H

/* Kyosuke Kagami (a Capcom vs. SNK 2 fighter in the host build): the numbers his code and his player data share.
   His image (ports/port/include/fighter_pack.h) puts CvS2's own animations in group 21 (Char_Special), his effects in
   group 22 and his shots in group 23, each at its CvS2 number. */

#include "kyosuke_moves.h"

/* CvS2's animation numbers (group 21), the first of each strength's three */
#define	KY_OWN_TAUNT		0
#define	KY_OWN_THROW_A		1
#define	KY_OWN_THROW_B		2
#define	KY_OWN_CUTTER		3
#define	KY_OWN_JCUTTER		6
#define	KY_OWN_JCUTTER_LAND	9
#define	KY_OWN_HOP			12
#define	KY_OWN_HOP_LAND		15
#define	KY_OWN_GENEI		18
#define	KY_OWN_GENEI_LAND	21
#define	KY_OWN_UPPER		24
#define	KY_OWN_SCUTTER		27
#define	KY_OWN_SUPPER		30
#define	KY_OWN_DGENEI		33
#define	KY_OWN_DGENEI_LAND	36
#define	KY_OWN_GRAB_A		39
#define	KY_OWN_GRAB_B		40
#define	KY_OWN_GENEI_UP		43	/* the kick after the Lightning Upper */
#define	KY_OWN_GENEI_DK		44	/* the kick after the Double Genei Kick */
#define	KY_OWN_JGENEI		45
#define	KY_OWN_JDGENEI		48
#define	KY_OWN_SNAP			51	/* the snapback: the Upper's pose with a strike, made by the converter */

/* CvS2's shot animations (group 23) */
#define	KY_SHOT_CUTTER_AIR	3	/* the cutter thrown from the air: three, by strength */
#define	KY_SHOT_UPPER		6	/* the Lightning Upper's column */
#define	KY_SHOT_PILLAR		9	/* the Super Lightning Upper's column */
#define	KY_SHOT_PILLAR_END	12
#define	KY_SHOT_KICK		16	/* the Double Genei Kick's air shot */
#define	KY_SHOT_BURST		22
#define	KY_SHOT_SPIN		32	/* nine turns of a cutter, 32 to 40 */

/* his work, in tlocal (0x80 bytes); the game state, so it is copied with the rest of the work */
typedef struct KYO_LOCAL_W {
	Uint8	lvl;		/* CvS2's strength of the move: 0, 1 (an assist's) or 2 */
	Uint8	from;		/* where a Genei Kick began: 0 the ground, 1 after the Upper, 2 after the Double Genei Kick, 3 the air */
	Uint8	flash;		/* a hyper's flash has been done */
	Uint8	hit_ef;		/* the hop's flash under the opponent has been shown */
	Uint8	follow;		/* a Genei Kick may follow this move */
	Uint8	grab;		/* phase of Final Symphony's paired animation */
	Uint8	stage;		/* the CvS2 move's own step (his routine_3) */
	Uint8	shl_cnt;	/* his shots out (CvS2's pl_shl_cnt); kyosuke_shot_count counts them again from the works */
	Uint8	upper_flag;	/* the Cross Cutter that rises is still out: the one that falls ends where it comes down */
	Uint8	finish_wait;	/* Final Symphony partners yet to make their finishing contact */
	Uint8	reaction;	/* pose in the victim's own damage animations */
	Uint8	turn;		/* face the partner attacking from the far side */
	Uint8	hit_seen;	/* the hit that began a follow-up window has been seen */
	Uint8	contact;	/* source contact number, independent of shared damage values */
	Float	mid, apex;	/* Final Symphony's camera centre and throw height */
	Float	x0, y0;		/* release position, then the target of the next partner's blow */
	Float	lift, gravity;	/* current arc of the captured fighter */
	Sint32	timer;
	Uint8	steer;	/* ticks left to turn a normal throw */
} KYO_LOCAL_W;
#define	KY_LW( w )	( ( KYO_LOCAL_W * )( w )->tlocal )
#define KY_FINISH_FAR	1
#define KY_FINISH_NEAR	2
extern int kyosuke_figure_hit( PLAYER_WORK *ew );

/* a CvS2 speed (16.16 fixed point, in its own pixels) as MvC2's dots per frame, across and up */
#define	KY_X( v )	DOT_X( ( Float )( v ) / 65536.0f )
#define	KY_Y( v )	DOT_Y( ( Float )( v ) / 65536.0f )

/* the shots and effects: pl_pshl.c's pshl25_set, pls25_set */
extern void *kyosuke_shot_set( PLAYER_WORK *pl_w, Uint8 kind, Uint8 no );
extern int kyosuke_shot_count( PLAYER_WORK *pl_w );	/* his shots out, counted from the works */
extern void *kyosuke_ef_set( PLAYER_WORK *pl_w, Uint8 kind, Uint8 no );
extern void kyosuke_ground_flash( PLAYER_WORK *owner, PLAYER_WORK *victim );
#define	KY_SHOT_SPIN_LV		41	/* the turns 32 to 40 of the fan's own box sets: 41 + 9 * level (made by the converter) */
#define	KY_SHOT_FLAT		19	/* the flat crescent on the floor of the Super Cross Cutter, 19 + level */
#define	KY_SHOT_CUTTER		0	/* a pair, no 0 and 1 */
#define	KY_SHOT_FIG3		3	/* the level 3 hyper's two figures */
#define	KY_SHOT_FIG4		4
#define	KY_SHOT_RISE		1	/* the Lightning Upper's column */
#define	KY_SHOT_JCUTTER		2
#define	KY_SHOT_SPILLAR		5	/* the Super Lightning Upper's pillar */
#define	KY_SHOT_KICKS		6
#define	KY_SHOT_SCUT		7	/* the Super Cross Cutter's fan, no 0 to 5 */
#define	KY_EF_FOLLOW		0	/* an effect that follows him */
#define	KY_EF_STILL			1	/* one left where it began */
#define	KY_EF_IMPACT		2	/* fixed to the contact point */

#endif
