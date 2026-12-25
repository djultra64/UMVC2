/* The frame's drawing: the stage's models and the works' models in their lists, the sprites by
   draw priority, and the screen fade. */
#ifdef HOST_PORT
extern void host_hud( int on ) ;
extern void rd_hud_obj( int begin ) ;
extern int nl_hud_words ;
#endif
#include "player.h"
#include "char_tbl.h"
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "fighter_mods.h"
#include "stage_mods.h"
#include "port_session.h"
#include "training_boxes.h"
extern void host_ultimate_fight_draw( Float opacity ) ;
#endif

extern void ef12_disp( PLAYER_WORK *w ) ;
extern void scr_matrix_set( void ) ;	/* the camera for the stage */
extern void scr_far_matrix_set( void ) ;	/* the camera for the far stage */
extern void scr_2d_matrix_set( void ) ;	/* the camera for the front */
extern void scr_matrix_set3( void ) ;
extern void sel_mes_disp( void ) ;
extern void spr_mark_disp( void ) ;
extern int sprite_disp( PLAYER_WORK *w ) ;
#ifdef TARGET_DC
extern void vs_record_disp( void ) ;
extern void menu_obj_disp( PLAYER_WORK *w ) ;
extern void pause_obj_disp( PLAYER_WORK *w ) ;
#endif

static void obj_calc_list( Uint8 list ) ;
static void obj_calc( PLAYER_WORK *w, Uint8 list ) ;
static void obj_disp_list( Uint8 list ) ;
static void obj_disp( PLAYER_WORK *w, Uint8 list ) ;
static void obj_fade_set( PLAYER_WORK *w ) ;
static void obj_func( PLAYER_WORK *w ) ;
static void prio_disp( void ) ;
static void pl_disp( PLAYER_WORK *w ) ;
static void ef_disp( PLAYER_WORK *w ) ;
static void stage_disp( void ) ;
static void stage_fade_set( void ) ;
static void stage_obj_disp( void ) ;
static void stage_obj2_disp( void ) ;
static void far_obj_disp( void ) ;
static void far_obj2_disp( void ) ;
static void front_ef_disp( void ) ;
static void front_disp( void ) ;

/* the box drawn over the screen in a scene's colour */
static NLVERTEX00 scene_vtx[4] = {
	{ 0.0f, 0.0f, 10.0f, 0x30202020 },
	{ 0.0f, 480.0f, 10.0f, 0x30202020 },
	{ 640.0f, 0.0f, 10.0f, 0x30202020 },
	{ 640.0f, 480.0f, 10.0f, 0x30202020 },
} ;

/* the box the fade draws */
static NLVERTEX00 fade_vtx[4] = {
	{ 0.0f, 0.0f, 10.0f, 0xffffffff },
	{ 0.0f, 480.0f, 10.0f, 0xffffffff },
	{ 640.0f, 0.0f, 10.0f, 0xffffffff },
	{ 640.0f, 480.0f, 10.0f, 0xffffffff },
} ;

/****************************************************************/
/*			The largest of a scale's three parts				*/
/****************************************************************/
Float obj_scale_max( VEC3 *scale )
{
	Float max ;

	max = scale->x ;
	if( scale->y > max ) max = scale->y ;
	if( scale->z > max ) max = scale->z ;
	return max ;
}

/*==============================================================*/
/*			Make the matrices of a list's models				*/
/*==============================================================*/
static void obj_calc_list( Uint8 list )
{
	PLAYER_WORK *w ;

	w = Work_chain_top[list] ;
	if( !w ) return ;
	do {
		obj_calc( w, list ) ;
		w = w->work_next ;
	} while( w ) ;
}

/*==============================================================*/
/*			Make a model's matrix: its place, its turns			*/
/*			towards the camera and its own, and its scale		*/
/*==============================================================*/
static void obj_calc( PLAYER_WORK *w, Uint8 list )
{
	VEC3 pos ;

	nlPushMatrix( 0 ) ;
	if( w->base_mtx ) nlLoadMatrix( w->base_mtx ) ;
	else nlUnitMatrix() ;
	if( w->obj_flag & OBJ_MTX ) nlMultiMatrix( &w->obj_mtx ) ;
#ifdef TARGET_DC
	/* a screen that shows every line: the front's models are made to fit */
	if( option_w.adjust_size == 1 && ( w->obj_flag & OBJ_FIT ) && list == 11 && !w->base_mtx ){
		nlScale( 1.0f, 0.93f, 1.0f ) ;
	}
#endif
	if( w->obj_flag & OBJ_POS ){
		switch( list ){
		case 5:
		case 6:
		case 11:
		case 13:
			nlTranslateV( &w->pos ) ;
			break ;
		case 7:
		case 8:
		case 9:
			pos = w->pos ;
			pos.x *= 0.1f ;
			pos.y *= 0.1f ;
			pos.z *= 0.1f ;
			nlTranslateV( &pos ) ;
			break ;
		}
	}
	if( w->obj_flag & OBJ_FACE_Y ){
		VEC3 v ;

		v.x = scr_work.eye[1].x - w->pos.x ;
		v.z = scr_work.eye[1].z - w->pos.z ;
		nlRotateAY( nlArcTan( v.x / v.z ) ) ;
	}
	if( w->obj_flag & OBJ_FACE_X ){
		VEC3 v ;

		v.y = scr_work.eye[1].y - w->pos.y ;
		v.z = scr_work.eye[1].z - w->pos.z ;
		nlRotateAX( nlArcTan( -v.y / v.z ) ) ;
	}
	if( w->obj_flag & OBJ_ROT_Z ) nlRotateAZ( w->rot[2] ) ;
	if( w->obj_flag & OBJ_ROT_Y ) nlRotateAY( w->rot[1] ) ;
	if( w->obj_flag & OBJ_ROT_X ) nlRotateAX( w->rot[0] ) ;
	if( w->obj_flag & OBJ_SCALE ) nlScaleV( &w->scale ) ;
	nlGetMatrix( &w->obj_mtx ) ;
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
/*			Draw a list's models								*/
/*==============================================================*/
#if defined(HOST_PORT) && defined(TARGET_DC)
static PLAYER_WORK *vital_w ;	/* a side's vital gauge drawn in this frame's fight, the least faded; NULL for none */

static void vital_disp_ck( PLAYER_WORK *w )
{
	/* the two frames of gauge_set */
	if( !obj_dm00 || ( w->obj != obj_dm00->obj[61] && w->obj != obj_dm00->obj[70] ) ) return ;
	if( !vital_w || w->fade.trnsl > vital_w->fade.trnsl ) vital_w = w ;
}
#endif

static void obj_disp_list( Uint8 list )
{
	PLAYER_WORK *w ;

	w = Work_chain_top[list] ;
	if( !w ) return ;
	do {
		if( w->disp_flag && w->obj ){
#ifdef HOST_PORT
			if( list == 11 ) rd_hud_obj( 1 ) ;
#ifdef TARGET_DC
			if( list == 11 ) vital_disp_ck( w ) ;
#endif
#endif
			if( w->disp_func ) obj_func( w ) ;
			obj_disp( w, list ) ;
#ifdef HOST_PORT
			if( list == 11 ) rd_hud_obj( 0 ) ;
#endif
		}
		w = w->work_next ;
	} while( w ) ;
}

#if defined(HOST_PORT) && defined(TARGET_DC)
/* The wet roof in Osaka reflects the fighters. Keep the usual shadow during hyper backgrounds. */
static int storm_shadows( void )
{
	return stage_no == STAGE_MOD_BASE && host_stage_kind() == STAGE_KIND_OSAKA_STORM &&
		!Sys->hyper_bg && !flash_flag_get() ;
}
#endif

/*==============================================================*/
/*			Draw a model										*/
/*==============================================================*/
static void obj_disp( PLAYER_WORK *w, Uint8 list )
{
#if defined(HOST_PORT) && defined(TARGET_DC)
	/* Replace only the oval from shadow.c. The silhouette is drawn with the sprite in pl_disp. */
	if( list == CHAIN_BACK && storm_shadows() && obj_efky && w->obj == obj_efky->obj[11] ) return ;
#endif
#ifdef HOST_PORT
	extern void host_stage_obj( int stage, int list, void *obj, float *pos, float *scale, int flag ) ;
	host_stage_obj( stage_no, list, w->obj, &w->pos.x, &w->scale.x, w->obj_flag ) ;
#endif
	nlPushMatrix( 0 ) ;
	nlLoadMatrix( &w->obj_mtx ) ;
	if( w->obj_flag & OBJ_SCALE ) nlSetScaleFactor( obj_scale_max( &w->scale ) ) ;
	obj_fade_set( w ) ;
	if( w->obj_flag & OBJ_SHADOW ){
		nlObjPutMvSetIntensity( 0x80 ) ;
		nlObjPutMvClosedVolumeUseViewMatrix( w->obj ) ;
	} else {
		if( w->obj_flag & OBJ_ENV ) nlObjPutCheapEnvMap( w->obj ) ;
		if( w->obj_flag & OBJ_TRNSL ){
			if( list == 11 || list == 13 ) nlObjPutTrnsl( w->obj, w->fade.trnsl ) ;
			else nlObjPutUseViewMatrixTrnsl( w->obj, w->fade.trnsl ) ;
		} else {
			if( list == 11 || list == 13 ) nlObjPut( w->obj ) ;
			else nlObjPutUseViewMatrix( w->obj ) ;
		}
	}
#ifdef HOST_PORT
	{
		extern void host_stage_side( int stage, int list, void *obj ) ;
		host_stage_side( stage_no, list, w->obj ) ;
	}
#endif
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
/*			A model's fade colour: its own, the stage's,		*/
/*			both, or none										*/
/*==============================================================*/
static void obj_fade_set( PLAYER_WORK *w )
{
	Float r, g, b ;

	if( w->obj_flag & OBJ_FADE ){
		if( w->obj_flag & OBJ_BRIGHT ){
			r = w->fade.r * bright_work.rate[1] ;
			g = w->fade.g * bright_work.rate[2] ;
			b = w->fade.b * bright_work.rate[3] ;
		} else {
			r = w->fade.r ;
			g = w->fade.g ;
			b = w->fade.b ;
		}
	} else if( w->obj_flag & OBJ_BRIGHT ){
		r = bright_work.rate[1] ;
		g = bright_work.rate[2] ;
		b = bright_work.rate[3] ;
	} else {
		r = 1.0f ;
		g = 1.0f ;
		b = 1.0f ;
	}
	nlObjPutSetFadeColor( r, g, b ) ;
}

#ifdef HOST_PORT
/* The two foreground marks have different local coordinates. Draw the new
   lettering with the parent's matrix, brightness and opacity. */
static void ultimate_badge( PLAYER_WORK *w, int menu )
{
	extern void host_ultimate_draw( int menu, Float opacity ) ;

	if( w->fade.trnsl <= 0.0f ) return ;
	nlPushMatrix( &w->obj_mtx ) ;
	obj_fade_set( w ) ;
	host_ultimate_draw( menu, w->fade.trnsl ) ;
	nlPopMatrix( 1 ) ;
}

void obj_ultimate_title( PLAYER_WORK *w )
{
	ultimate_badge( w, 0 ) ;
}

void obj_ultimate_menu( PLAYER_WORK *w )
{
	ultimate_badge( w, 1 ) ;
}

/* the same mark on OPTION MODE's pages, where it sits at full size */
void obj_ultimate_option( PLAYER_WORK *w )
{
	ultimate_badge( w, 2 ) ;
}
#endif

/****************************************************************/
/*			Give a model a routine to run before it is drawn	*/
/****************************************************************/
void obj_func_set( PLAYER_WORK *w, void ( *func )( PLAYER_WORK *w ) )
{
	w->disp_func = func ;
}

/*==============================================================*/
/*			Run it												*/
/*==============================================================*/
static void obj_func( PLAYER_WORK *w )
{
	w->disp_func( w ) ;
}

/****************************************************************/
/*			Draw the front, and unless only the front is		*/
/*			wanted the stage, the far stage and list 1, then	*/
/*			spr_num_disp's display (at home, the versus			*/
/*			record)												*/
/****************************************************************/
void disp_all( void )
{
#ifndef TARGET_DC
	SYSTEM_WORK *sys ;
#endif

#ifdef HOST_PORT
	{
		extern void host_wide_fill( void ) ;
		extern void host_hud_select( void ) ;
		host_wide_fill() ;
		host_hud_select() ;
	}
#endif

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
	scr_far_matrix_set() ;
	obj_calc_list( 7 ) ;
	obj_disp_list( 7 ) ;
	obj_calc_list( 1 ) ;
	obj_disp_list( 1 ) ;
#ifdef TARGET_DC
	vs_record_disp() ;
#else
	sys = Sys ;
	if( ( Sys->cpu_level_type || sys->vms_mode ) && sys->r_no_2 == 1 && !sys->heart_step ){
		sel_mes_disp() ;
		spr_num_disp( vms_work.point_lv, vms_work.point ) ;
	}
#endif
}

/****************************************************************/
/*			Draw the front, and the stage's objects unless		*/
/*			only the front is wanted							*/
/****************************************************************/
void disp_front_stage( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the front's models								*/
/****************************************************************/
void disp_front_obj( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

/****************************************************************/
/*			Draw the front's models, a box over the screen		*/
/*			and the sprites of list 6							*/
/****************************************************************/
void disp_front_spr( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	nlDispStripTrnsl( 4, scene_vtx ) ;
	nlSetCommonTextureOffset( 0 ) ;
	w = Work_chain_top[CHAIN_BACK] ;
	if( !w ) return ;
	do {
		nlSprPut( &w->tile_top ) ;
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The same as disp_front_stage						*/
/****************************************************************/
void disp_front_stage2( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the front's models, then spr_num_disp's		*/
/*			display (the arcade's alone)						*/
/****************************************************************/
void disp_front_info( void )
{
#ifndef TARGET_DC
	SYSTEM_WORK *sys ;
#endif

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
#ifndef TARGET_DC
	sys = Sys ;
	if( sys->cpu_level_type == 0 && sys->vms_mode == 0 ) return ;
	spr_num_disp( vms_work.point_lv, vms_work.point ) ;
#endif
}

/****************************************************************/
/*			Draw the stage's objects from another camera		*/
/****************************************************************/
void disp_stage_obj( void )
{
	scr_matrix_set3() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the stage's objects, then the front's			*/
/****************************************************************/
void disp_stage_front( void )
{
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

#ifdef TARGET_DC
/****************************************************************/
/*			The home menu: the front's models, then list 12		*/
/*			as models or as the menu's own works				*/
/****************************************************************/
void disp_menu( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->home_mode == HOME_NETWORK ){
		obj_calc_list( 12 ) ;
		obj_disp_list( 12 ) ;
		return ;
	}
	w = Work_chain_top[12] ;
	if( !w ) return ;
	do {
		if( w->disp_flag ) menu_obj_disp( w ) ;
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The pause: list 13, a work with work2 set drawn		*/
/*			by the pause's own routine							*/
/****************************************************************/
void disp_pause( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 13 ) ;
	w = Work_chain_top[13] ;
	if( !w ) return ;
	do {
		if( w->disp_flag ){
			if( w->work2 ) pause_obj_disp( w ) ;
			else obj_disp( w, 13 ) ;
		}
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The same as disp_front_obj							*/
/****************************************************************/
void disp_front_obj2( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

/****************************************************************/
/*			The end of the start demo: its sprite word			*/
/****************************************************************/
void disp_st_demo_end( void )
{
	spr_mes_put( 12, 12 ) ;
}
#endif

/****************************************************************/
/*			The fight's drawing, in the mode flash_flag_get		*/
/*			gives												*/
/****************************************************************/
void game_disp( void )
{
	int mode ;

#ifdef HOST_PORT
	{
		extern void host_wide_fill_off( void ) ;
		host_wide_fill_off() ;	/* never in a fight's stage */
	}
	{
		extern void host_stage_frame( int stage, float eye_x, float eye_y, float eye_z, float left, float right, float *x1, float *x2, int stage_drawn ) ;
		host_stage_frame( stage_no, scr_work.eye[0].x, scr_work.eye[0].y, scr_work.eye[0].z, scr_work.stage_left, scr_work.stage_right, &pl_work[0].pos.x, &pl_work[1].pos.x, !flash_flag_get() && !Sys->hyper_bg ) ;
	}
#ifdef TARGET_DC
	{
		extern void host_fight_frame( int state, int clock, int stage, int mod ) ;
		host_fight_frame( vs_sys_work.vs_st, vs_sys_work.round_time, stage_no, stage_mod_id ) ;
	}
#endif
#ifdef MVC2_STAGE_DEBUG
	{
		/* the stage review (port/sdl/main_sdl.c): once the fight is on, the clock stands, every life is full, the second side
		   does not move and the first side's hyper combo gauge is full, but while a hyper combo's screen effect runs */
		extern int host_review_on( void ) ;
		int i ;

		if( host_review_on() && vs_sys_work.vs_st == VS_FIGHT ){
			vs_sys_work.round_time = 99 ;
			vs_sys_work.cpu_time = 99 ;
			vs_sys_work.time_frame = vs_sys_work.time_frame_max ;
			for( i = 0 ; i < 6 ; i ++ ){
				pl_work[i].vital_new = pl_work[i].vital_red = 144 ;
				if( pl_work[i].pl_no ) pl_work[i].cpu_flag = 0 ;
			}
			if( !Sys->hyper_bg && !vs_sys_work.hyper_bg_req ) vs_sys_work.gauge_level[0] = 5 ;
		}
	}
#endif
#endif
#if defined(HOST_PORT) && defined(TARGET_DC)
	vital_w = NULL ;
#endif
	if( ( mode = flash_flag_get() ) ){
		if( mode == 1 ){
			far_obj2_disp() ;
			front_disp() ;
		} else {
			prio_disp() ;
			far_obj_disp() ;
			far_obj2_disp() ;
		}
	} else {
		prio_disp() ;
		if( !Sys->hyper_bg ){
			stage_disp() ;
			stage_obj_disp() ;
		}
		stage_obj2_disp() ;
		far_obj_disp() ;
		front_disp() ;
	}
	if( Sys->cpu_level_max == 1 ) spr_mark_disp() ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	/* with the vital gauges and as they are: there while one is drawn, gone when they go, in their brightness and fade */
	if( ultimate_active() && vital_w && vital_w->fade.trnsl > 0.0f ){
		nlObjPutSetFadeColor( bright_work.rate[1], bright_work.rate[2], bright_work.rate[3] ) ;
		host_ultimate_fight_draw( vital_w->fade.trnsl ) ;
	}
#endif
}

/*==============================================================*/
/*			Draw the sprites, by priority						*/
/*==============================================================*/
static void prio_disp( void )
{
	int i, j ;
	PLAYER_WORK *w ;

	for( i = 0 ; i < PRIO_MAX ; i ++ ){
		for( j = 0 ; j < disp_prio_cnt[i] ; j ++ ){
			w = disp_prio_w[i][j] ;
			if( w->chain_no == CHAIN_PL ) pl_disp( w ) ;
			else ef_disp( w ) ;
		}
	}
#if defined(HOST_PORT) && defined(TARGET_DC)
	training_boxes_view() ;
#endif
}

#if defined(HOST_PORT) && defined(TARGET_DC)
/* A trail, a detached item or a second actor can share the player's
   sprite bank. Common effects keep their own geometry. Apply this before
   camera and frame zoom, leaving the work's gameplay scale alone. */
static void sprite_projection( PLAYER_WORK *w )
{
	const FighterDef *def = host_fighter_source( w->spr_adrs ) ;
	if( def ){
		Float size = fighter_sprite_scale( def, w->char_no.b.grp, w->char_no.b.no ) ;
		w->disp_zm_x = DOT_Y( w->scale.x ) * fighter_pixel_aspect( def ) * size ;
		w->disp_zm_y = DOT_Y( w->scale.y ) * size ;
	} else {
		w->disp_zm_x = DOT_X( w->scale.x ) ;
		w->disp_zm_y = DOT_Y( w->scale.y ) ;
	}
}
#else
#define sprite_projection( w ) do { ( w )->disp_zm_x = DOT_X( ( w )->scale.x ) ; ( w )->disp_zm_y = DOT_Y( ( w )->scale.y ) ; } while( 0 )
#endif

/*==============================================================*/
/*			Draw a player's sprite								*/
/*==============================================================*/
static void pl_disp( PLAYER_WORK *w )
{
	Float sx, sy, sz ;
	Float k ;
	SPR_PRM *p ;
	int n ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	extern void host_sprite_shadow( Float feet, Float ground, Float eye_z ) ;
	int shadow ;
#endif

	if( !w->disp_flag ) return ;
	scr_matrix_set() ;
	nlMakeModelViewProjectMatrix( 640.0f, 480.0f ) ;
	nlScreenPoint( w->pos.x, w->pos.y, w->pos.z, &sx, &sy, &sz ) ;
	w->disp_x = sx ;
	w->disp_y = sy ;
	w->disp_z = prio_z[w->prio] + scr_work.eye[1].z * 0.1f ;
	sprite_projection( w ) ;
	w->disp_ang = w->rot[2] ;
	w->disp_flip = w->disp_dir ;
	w->disp_list = 0 ;
	w->disp_ofs_x = w->rot_ofs_x ;
	w->disp_ofs_y = w->rot_ofs_y ;
	k = scr_work.eye[1].z / 812.3573f ;
	w->disp_zm_x /= k ;
	w->disp_zm_y /= k ;
	if( w->cg_zoom ){
		p = ( SPR_PRM * )w->char_adrs + w->cg_zoom ;
		w->disp_zm_x *= p->zm_x / 1000.0f ;
		w->disp_zm_y *= p->zm_y / 1000.0f ;
		w->disp_ang = ( Uint16 )( w->disp_ang + p->ang ) ;
		w->disp_ofs_x = p->ofs_x ;
		w->disp_ofs_y = p->ofs_y ;
		w->disp_flip ^= p->flip ;
	}
#if defined(HOST_PORT) && defined(TARGET_DC)
	/* Same eligibility and floor as shadow_main. Use sprite_put's rounded origin and place the
	   projection behind the entire sprite priority range. No changes to the simulation or tile count. */
	shadow = storm_shadows() && w->be_flag && w->routine_0 < 2 && w->cg_shadow != 0xff ;
	if( shadow ){
		nlScreenPoint( w->pos.x, w->pos.z, w->pos.z, &sx, &sy, &sz ) ;
		host_sprite_shadow( nlFloor( w->disp_y ), sy, scr_work.eye[1].z ) ;
	}
#endif
	n = sprite_disp( w ) ;
#if defined(HOST_PORT) && defined(TARGET_DC)
	if( shadow ) host_sprite_shadow( 0.0f, 0.0f, 0.0f ) ;
#endif
	Sys->spr_cnt += n ;
	prio_z[w->prio] += n * 0.001f ;
}

/*==============================================================*/
/*			Draw an effect's sprite								*/
/*==============================================================*/
static void ef_disp( PLAYER_WORK *w )
{
	Float sx, sy, sz ;
	Float k ;
	SPR_PRM *p ;
	int n ;
	int prio ;

	if( !w->disp_flag ) return ;
	if( w->chain_no <= 0 ) return ;
	if( w->chain_no >= 5 ) return ;
	prio = w->prio ;
	nlScreenPoint( w->pos.x, w->pos.y, w->pos.z, &sx, &sy, &sz ) ;
	w->disp_x = sx ;
	w->disp_y = sy ;
	w->disp_z = prio_z[prio] + scr_work.eye[1].z * 0.1f ;
	sprite_projection( w ) ;
	w->disp_ang = w->rot[2] ;
	w->disp_flip = w->disp_dir ;
	w->disp_list = 0 ;
	w->disp_ofs_x = w->rot_ofs_x ;
	w->disp_ofs_y = w->rot_ofs_y ;
	k = scr_work.eye[1].z / 812.3573f ;
	w->disp_zm_x /= k ;
	w->disp_zm_y /= k ;
	if( w->cg_zoom ){
		p = ( SPR_PRM * )pl_work[w->work_no].char_adrs + w->cg_zoom ;
		w->disp_zm_x *= p->zm_x / 1000.0f ;
		w->disp_zm_y *= p->zm_y / 1000.0f ;
		w->disp_ang = ( Uint16 )( w->disp_ang + p->ang ) ;
		w->disp_ofs_x = p->ofs_x ;
		w->disp_ofs_y = p->ofs_y ;
		w->disp_flip ^= p->flip ;
	}
	n = sprite_disp( w ) ;
	Sys->spr_cnt += n ;
	prio_z[prio] += n * 0.001f ;
}

/*==============================================================*/
/*			Draw the stage's model								*/
/*==============================================================*/
static void stage_disp( void )
{
	if( stage_no == 8 ) return ;
	scr_matrix_set() ;
	nlPushMatrix( 0 ) ;
	nlUnitMatrix() ;
	stage_fade_set() ;
#ifdef HOST_PORT
	{
		extern void host_stage_obj( int stage, int list, void *obj, float *pos, float *scale, int flag ) ;
		host_stage_obj( stage_no, -1, obj_stg->obj[0], 0, 0, 0 ) ;
	}
#endif
#if defined(HOST_PORT) && defined(TARGET_DC)
	/* the Osaka arena's own work draws its model 0, tinted as the stage's steps go (src/stg_osaka.c) */
	if( stage_no != STAGE_MOD_BASE || host_stage_kind() != STAGE_KIND_OSAKA )
#endif
	nlObjPutUseViewMatrix( obj_stg->obj[0] ) ;
#ifdef HOST_PORT
	{
		extern void host_stage_side( int stage, int list, void *obj ) ;
		host_stage_side( stage_no, -1, obj_stg->obj[0] ) ;
	}
#endif
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
static void stage_fade_set( void )
{
	nlObjPutSetFadeColor( bright_work.rate[1], bright_work.rate[2], bright_work.rate[3] ) ;
}

/*==============================================================*/
static void stage_obj_disp( void )
{
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/*==============================================================*/
static void stage_obj2_disp( void )
{
	scr_matrix_set() ;
	obj_calc_list( 6 ) ;
	obj_disp_list( 6 ) ;
}

/*==============================================================*/
static void far_obj_disp( void )
{
	scr_far_matrix_set() ;
	obj_calc_list( 7 ) ;
	obj_disp_list( 7 ) ;
	scr_far_matrix_set() ;
	obj_calc_list( 8 ) ;
	obj_disp_list( 8 ) ;
}

/*==============================================================*/
static void far_obj2_disp( void )
{
	scr_far_matrix_set() ;
	obj_calc_list( 9 ) ;
	obj_disp_list( 9 ) ;
}

/*==============================================================*/
/*			The effects drawn in front							*/
/*==============================================================*/
static void front_ef_disp( void )
{
	PLAYER_WORK *w ;

#if defined(HOST_PORT) && defined(TARGET_DC)
	/* The rematch shows the final result while the old bonus text is still queued. */
	if( session_rematch()->active ) return ;
#endif
	w = Work_chain_top[CHAIN_FRONT] ;
	if( !w ) return ;
	do {
#ifdef HOST_PORT
		/* Only the two sides' combo words go out with the wide HUD. The result's words (7) and the bonus lines (8)
		   are laid out about the middle: moved by halves, a line's label leaves its number. */
		int sides = w->ef_no != 7 && w->ef_no != 8 ;

		if( sides ) rd_hud_obj( 1 ) ;
		nl_hud_words = sides ;	/* a letter that the wide HUD's move brings onto the canvas is not culled at the old edge */
#endif
		if( w->disp_flag ) ef12_disp( w ) ;
#ifdef HOST_PORT
		nl_hud_words = 0 ;
		if( sides ) rd_hud_obj( 0 ) ;
#endif
		w = w->work_next ;
	} while( w ) ;
}

/*==============================================================*/
static void front_disp( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
#ifdef HOST_PORT
	host_hud( 1 ) ;
#endif
	obj_disp_list( 11 ) ;
	if( Sys->game_status == 64 ){
#ifdef HOST_PORT
		host_hud( 0 ) ;
#endif
		return ;
	}
	front_ef_disp() ;
#ifdef HOST_PORT
	host_hud( 0 ) ;
#endif
}

/****************************************************************/
/*			Draw the fade's colour over the screen				*/
/****************************************************************/
void fade_disp( void )
{
	int i ;

	for( i = 0 ; i < 4 ; i ++ ) fade_vtx[i].col = fade_work.col ;
	nlDispStripCoordMode( 0 ) ;
	nlDispStripTrnsl( 4, fade_vtx ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "disp.c" End of File	*/
