/* The continue scene: the count while a side may continue, and where the game goes after it
  . */
#include "player.h"

extern void disp_stage_front( void ) ;
extern void cont_ef0_set( void ) ;
extern void cont_ef1_set( void ) ;
#ifdef TARGET_DC
extern void load_stop( void ) ;
extern void fight_load_start( int no ) ;	/* am_load.c: asks the disc for a scene's files */
#endif

static void cont_start( void ) ;
static void cont_count( void ) ;
static void cont_over( void ) ;
static void cont_restart( void ) ;

/****************************************************************/
/*			The continue scene, run each frame					*/
/****************************************************************/
void cont_main( void )
{
	static void ( *cont_jmp[] )( void ) = {
		cont_start, cont_count, cont_over, cont_restart,
	} ;

	cont_jmp[Sys->r_no_3]() ;
	Work_move( CHAIN_SET ) ;
	Work_move( CHAIN_PIT ) ;
	if( !Sys->r_no_7 ) SysTransSet( disp_stage_front ) ;
}

/*==============================================================*/
/*			The continue's start, if a continue is allowed		*/
/*==============================================================*/
static void cont_start( void )
{
	SYSTEM_WORK *sys ;

	light_init() ;
	bright_init() ;
	TexLoad( 15 ) ;
	back_color_set2( 0xff000000, 0xff000000 ) ;
	sys = Sys ;
#ifdef TARGET_DC
	/* the home game has no continue setting */
	if( sys->event_flag ){
		sys->r_no_3 = 2 ;
		return ;
	}
	sys->r_no_3 ++ ;
	Sys->entry_stop = 0 ;
	Sys->cnt_2 = 9 ;
	Sys->cnt_3 = 120 ;
	se_vol_up( 0, 1 ) ;
	se_vol_up( 1, 1 ) ;
	scene_song_req( 4, 23 ) ;
	na_req( 60 ) ;
#else
	if( sys->event_flag ) goto skip ;
	if( sys->cont_enable ){
		sys->r_no_3 ++ ;
		Sys->entry_stop = 0 ;
		Sys->cnt_2 = 9 ;
		Sys->cnt_3 = 120 ;
		se_vol_up( 0, 1 ) ;
		se_vol_up( 1, 1 ) ;
		song_req( 4 ) ;
		song_req( 4 ) ;
		na_req( 60 ) ;
	} else {
skip:
		sys->r_no_3 = 2 ;
		return ;
	}
#endif
	cont_ef0_set() ;
	cont_ef1_set() ;
	back_color_set( 0xffffffff ) ;
#ifdef TARGET_DC
	/* the select's files are read while the count runs */
	load_stop() ;
	fight_load_start( 8 ) ;
#endif
}

/*==============================================================*/
/*			The count, from the side still in its continue		*/
/*==============================================================*/
static void cont_count( void )
{
	int side ;

	light_dummy() ;
	if( Sys->new_side ){
		Sys->r_no_3 = 3 ;
		Sys->cnt_1 = 180 ;
		fade_out_set( 0, 20 ) ;
		na_req( 65 ) ;
		Sys->r_no_7 = 2 ;
		return ;
	}
	if( !Sys->cont_flag ){
		Sys->r_no_3 ++ ;
		Sys->cnt_2 = 0 ;
		Sys->cnt_3 = 0 ;
	} else {
		if( Sys->cont_flag == 3 ){
			if( pl_work[0].entry_timer > pl_work[1].entry_timer ) side = 0 ;
			else side = 1 ;
		} else side = Sys->cont_flag - 1 ;
		Sys->cnt_2 = pl_work[side].entry_timer - 1 ;
		Sys->cnt_3 = pl_work[side].entry_timer2 - 1 ;
		if( Sys->cnt_2 < 0 ) Sys->cnt_2 = 0 ;
	}
	if( !Sys->cnt_2 && !Sys->r_no_4 ){
		Sys->r_no_4 ++ ;
		na_req( 62 ) ;
	}
}

/*==============================================================*/
/*			No one continued: on to the game over				*/
/*==============================================================*/
static void cont_over( void )
{
	Sys->r_no_2 = 5 ;
	Sys->r_no_3 = 0 ;
	Sys->entry_stop = 1 ;
	sound_all_off() ;
	se_all_off() ;
}

/*==============================================================*/
/*			A side continued: wait for the fade, then start		*/
/*			again												*/
/*==============================================================*/
static void cont_restart( void )
{
	if( Sys->r_no_7 ) Sys->r_no_7 -- ;
	if( !Sys->cnt_1 -- ){
		Sys->r_no_2 = 0 ;
		Sys->r_no_3 = 0 ;
		Sys->r_no_4 = 0 ;
		Sys->r_no_3 = 0 ;
		Sys->r_no_5 = 0 ;
		Sys->r_no_6 = 0 ;
		Sys->r_no_7 = 0 ;
		Sys->entry_stop = 1 ;
		work_init() ;
		back_color_set( 0xff000000 ) ;
		sound_all_off() ;
		se_all_off() ;
		stream_stop() ;
	}
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "cont.c" End of File	*/
