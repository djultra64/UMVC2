/* The works: the pool they come from, their lists and draw priorities (hit_work.c), and the hit
   check (hit.c). player.h includes it. */
#ifndef HIT_WORK_H
#define HIT_WORK_H

#define HIT_W_MAX	94	/* works each side can enter for the hit check */

/* hit_work.c: the works and their lists */
#define WORK_MAX	256	/* works in the pool */
#define WORK_SIZE	0x1d0	/* each one's size: an effect's work ends where a player's act_st starts */
typedef struct { Uint8 buff[WORK_SIZE]; } WORK_BUFF;	/* one work of the pool */
#define LIST_MAX	14	/* lists of works */
/* the lists (chains), a work's chain_no */
#define CHAIN_PL		0	/* a player: not from the pool */
#define CHAIN_SHL		1	/* shots (shlXX_YY) */
#define CHAIN_SHL_ST	2	/* shots that go on while a hyper combo stops the game */
#define CHAIN_PLS		3	/* player effects (plsXX_YY) */
#define CHAIN_PLS_ST	4	/* player effects that go on through the stop */
#define CHAIN_SET		5	/* the stage's objects (setXX_YY) and the menus' pieces */
#define CHAIN_BACK		6	/* shadows, the hyper combo's background */
#define CHAIN_EF		7	/* dust, sparks, guard and damage effects */
#define CHAIN_MARK		8	/* clash marks, hyper sparks and waves */
#define CHAIN_FINISH	9	/* the finish (finish_ef) */
#define CHAIN_DM		10	/* damage effects (dmXX_YY) */
#define CHAIN_PIT		11	/* gauges, messages, the scenes' own pieces */
#define CHAIN_FRONT		12	/* in front of everything */
#define CHAIN_PAUSE		13	/* the pause's menus (disp_pause) */
/* work_get()'s flag: where the work joins its list */
#define LIST_TOP	0
#define LIST_END	1
#define LIST_BEHIND	2	/* after m_work */
#define LIST_BEFORE	3	/* before m_work */
#define PRIO_MAX	16	/* draw priorities */
#define PRIO_W_MAX	96	/* works drawn at each priority */
extern void work_init( void );
extern void Work_chain_init( Uint8 chain_no );
extern void Work_move( Uint8 chain_no );
extern PLAYER_WORK *work_get( PLAYER_WORK *m_work, Uint8 chain_no, Uint8 flag );	/* a free work, keeping 10 back */
extern PLAYER_WORK *Pull_work( PLAYER_WORK *m_work, Uint8 chain_no, Uint8 flag );	/* a free work, or 0 */
extern void work_list_disp( Uint8 chain_no );
extern void Push_work( PLAYER_WORK *work );	/* gives a work back to the pool */
extern void disp_prio_set( PLAYER_WORK *w );
extern void disp_prio_clr( void );

/* hit.c: the hit check */
extern void hit_ck0( void );
extern void hit_work_init( void );
extern void hit_work_set( PLAYER_WORK *w );	/* enters a work for this frame's hit check */
extern int box_ck( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Sint16 at_no, Sint16 dm_no );	/* do two boxes overlap? */
extern void all_work_move( void );

#endif
