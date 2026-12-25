/* The grid room of Capcom vs. SNK 2 (Japan), its stage 10 (Training), from the player's own disc image
   (ports/port/sdl/stage_mods.c): a port of that game's table of one model and its one kind of movement, which is still.
   That game's stage has no fog, no light of its own (light 0) and no sound. The one model is the stage's own, which the
   stage draws itself, so this work shows nothing: it is here so that the stage has its set, fog and light as the others
   do. The room is 1400 wide, 800 high and 1400 deep; this game's fighters and camera go further than that game's, so the
   stage's drawing (stage_wide.c) draws the room stretched 2.2 across and 2.4 up: see the notes. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "stage_mods.h"

static VEC3 tra_light = { 0.0f, 1.0f, 1.0f } ;

static void tra_main( PLAYER_WORK *ew ) ;

/*==============================================================*/
/*			The stage's model set, its fog and its light		*/
/*==============================================================*/
void stage_cvs2training_set( void )
{
	PLAYER_WORK *ew = work_get( 0, CHAIN_SET, LIST_END ) ;

	if( ew ){
		ew->jmp_addr = tra_main ;
		ew->id = 0 ;
		ew->type = 0 ;
		ew->obj = 0 ;
		ew->disp_flag = 0 ;
	}
	else host_stage_warn( "no free work for the stage's models" ) ;
	light_dir_set( &tra_light ) ;
	fog_work.on = 0 ;	/* that game's stage 10 has no fog (fog number 18) */
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void tra_00_move( PLAYER_WORK *ew )
{
}

static void tra_main( PLAYER_WORK *ew )
{
	ew->disp_flag = 0 ;
	tra_00_move( ew ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_cvs2training.c" End of File	*/
#endif
