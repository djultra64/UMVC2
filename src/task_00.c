/* Task 0, the start. */
#include "player.h"

extern void RndInit( void ) ;

static void task_init_rnd( void ) ;
static void task_init_end( void ) ;

/****************************************************************/
/*			Task 0: the start									*/
/****************************************************************/
void task_init( void )
{
	static void ( *task_00_jmp[] )( void ) = {
		task_init_rnd,
		task_init_end,
	} ;

	task_00_jmp[Sys->r_no_1]() ;
}

/*==============================================================*/
static void task_init_rnd( void )
{
	Sys->r_no_1 ++ ;
	RndInit() ;
}

/*==============================================================*/
static void task_init_end( void )
{
	Sys->game_status = 64 ;
	Sys->r_no_0 = 1 ;
	Sys->r_no_1 = 0 ;
	Sys->r_no_2 = 0 ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "task_init.c" End of File	*/
