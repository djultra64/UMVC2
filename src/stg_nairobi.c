/* The animated Nairobi stage of Capcom vs. SNK 2 (Japan), from the player's own disc image (ports/port/sdl/stage_mods.c):
   a port of that game's stage 2 table of 18 models and its 12 kinds of movement. Two rally cars pass along their own
   lines over the dunes behind the fighters, one each 2000 and 1800 frames, growing as they come, each with its axles,
   a dust trail that stirs, puffs that swell and fade and, as they go by, the two sounds of that game; the flags, the
   sand pictures and the little people nearby stir as they go past. The clouds slide slowly. Only the models are the
   disc's; nothing here changes a fighter. This game's work draws its place in a tenth of that game's units and
   keeps its turns as angles, so what is in that game's units (pos, rot in degrees, scale, in_screen, and the rest below)
   is in a table of its own, nai_st, by the work's sub_type, and is written to the work at the end of each frame. The
   work's own fields hold what that game's work does: id the first model, type its kind, dir its own, timer0 and timer1
   its timers, routine_0 its step, master_w the work it rides on. */
#if defined(HOST_PORT) && defined(TARGET_DC)
#include "player.h"
#include "scr.h"
#include "stage_mods.h"
#include "stage_audio.h"

/* four turns are added so that a negative angle rounds as a positive one */
#define DEG_ANG( n )	( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f + 262144.0f ) & 0xffff )
#define NAI_SLOTS		96		/* that game's 18 models, 6 more clouds, a car's 3 parts and the puffs alive at once */
#define NAI_UNIT		10.0f	/* this game's units in that game's */
#define NAI_KINDS		12
#define NAI_UV_MAX		160		/* the most vertices of a model that is scrolled (that game's 148) */

typedef struct NAI_EF {
	Uint8	no ;	/* its first model */
	Uint8	pos ;	/* its place in nai_pos, 0 none */
	Uint8	rot ;	/* its turn in nai_rot, 0 none */
	Uint8	kind ;
	Uint8	dir ;
	Sint16	timer ;
} NAI_EF ;

/* what the game's work holds in that game's units */
typedef struct NAI_ST {
	VEC3	pos ;
	VEC3	spd ;	/* where it began */
	VEC3	acc ;
	VEC3	rot ;	/* degrees */
	VEC3	scale ;
	Float	scroll_u ;	/* the texture's scroll, when uv is set */
	Float	scroll_v ;
	Sint16	utimer ;
	Sint8	type0 ;
	Sint8	pan ;	/* kind 4: the last place in nai_pan it read (that game's routine_3) */
	Uint8	in_screen ;
	Uint8	uv ;
	Uint8	used ;
	Uint8	puff ;	/* kind 8: its number, which gives how long it lives */
	Float	lift ;	/* this port's: kind 4's extra height in its last jump, in this game's units */
	Float	shift ;	/* this port's: how far the 16:9 layout moves it on x, in this game's units */
} NAI_ST ;

/* a table of a line's points: its value and the key it starts at (that game's TBL_POINT) */
typedef struct NAI_PT {
	Sint16	val ;
	Sint16	key ;
} NAI_PT ;

/* that game's 18 models, then the clouds again to either side (rows 18 to 23: kind 1 with the places 15 to 20), where only
   this one's camera looks: the cloud sheet is 14754 wide and ends at x 3262 to the right and -11492 to the left */
static const NAI_EF nai_ef[24] = {
	{ 0, 0, 0, 0, 0, 0 }, { 1, 1, 1, 6, 10, 0 }, { 2, 2, 2, 0, 0, 0 }, { 3, 3, 3, 0, 0, 0 },
	{ 4, 4, 4, 1, 0, 0 }, { 4, 5, 4, 1, 0, 0 }, { 4, 6, 4, 1, 0, 0 }, { 5, 7, 0, 4, 0, 0 },
	{ 6, 8, 0, 4, 1, 128 }, { 8, 0, 0, 2, 0, 0 }, { 9, 0, 0, 2, 1, 128 }, { 10, 9, 0, 9, 10, 0 },
	{ 13, 10, 0, 3, 10, 0 }, { 16, 11, 0, 11, 0, 0 }, { 17, 12, 0, 0, 0, 0 }, { 18, 0, 0, 0, 0, 0 },
	{ 19, 13, 2, 10, 0, 0 }, { 20, 14, 3, 10, 1, 0 },
	{ 4, 15, 4, 1, 0, 0 }, { 4, 16, 4, 1, 0, 0 }, { 4, 17, 4, 1, 0, 0 },
	{ 4, 18, 4, 1, 0, 0 }, { 4, 19, 4, 1, 0, 0 }, { 4, 20, 4, 1, 0, 0 },
} ;
#define NAI_ROWS_GAME	18
static const VEC3 nai_pos[21] = {
	{ 0.0f, 0.0f, 0.0f }, { -68.0f, 13.0f, -27.6f }, { -90.0f, 27.0f, -112.0f }, { -79.0f, 27.0f, -33.0f },
	{ 0.0f, 251.37f, -1739.0f }, { 0.0f, 312.0f, 0.0f }, { 0.0f, 372.73f, 1738.9f }, { 0.0f, 103.0f, -930.0f },
	{ 56.0f, 100.0f, -926.0f }, { -56.0f, 24.0f, -22.0f }, { -64.0f, 24.0f, -22.0f }, { -33.0f, 2.6f, -19.0f },
	{ -51.0f, 3.0f, -46.0f }, { -91.3f, 51.78f, -92.5f }, { -74.4f, 46.0f, -13.0f },
	/* the extra clouds: 1475 to the left and the right (14754 in this game's units), the three heights of kind 1 */
	{ -1475.0f, 251.37f, -1739.0f }, { -1475.0f, 312.0f, 0.0f }, { -1475.0f, 372.73f, 1738.9f },
	{ 1475.0f, 251.37f, -1739.0f }, { 1475.0f, 312.0f, 0.0f }, { 1475.0f, 372.73f, 1738.9f },
} ;
static const VEC3 nai_rot[5] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, -108.0f, 0.0f }, { 0.0f, 86.0f, 0.0f }, { 0.0f, 103.0f, 0.0f }, { -2.0f, 0.0f, 0.0f },
} ;

/* kind 4's lines on the near side (dir 0): its turns on x, y and z, in 1440/65536ths of a degree, and its height and
   depth, in 16ths */
static const NAI_PT nai_rx0[30] = {
	{ -781, 4 }, { -977, 124 }, { 1460, 196 }, { -1251, 268 }, { -1442, 292 }, { 792, 332 },
	{ 1719, 368 }, { -990, 416 }, { -616, 532 }, { 1719, 596 }, { -196, 662 }, { -1218, 736 },
	{ 238, 762 }, { 1469, 810 }, { 1748, 888 }, { -547, 928 }, { -584, 970 }, { 675, 1006 },
	{ 1193, 1034 }, { -246, 1052 }, { 411, 1074 }, { -757, 1106 }, { -378, 1116 }, { 148, 1124 },
	{ -712, 1134 }, { -935, 1150 }, { -803, 1160 }, { -579, 1164 }, { 609, 1176 }, { 3006, 1198 },
} ;
static const NAI_PT nai_ry0[17] = {
	{ 0, 4 }, { -314, 120 }, { 174, 208 }, { -764, 268 }, { 0, 292 }, { 0, 336 },
	{ -26, 352 }, { 736, 396 }, { -768, 544 }, { 111, 678 }, { -445, 756 }, { -338, 840 },
	{ 0, 888 }, { 55, 932 }, { -161, 1018 }, { 16, 1078 }, { 0, 1104 },
} ;
static const NAI_PT nai_rz0[18] = {
	{ 0, 4 }, { -621, 132 }, { 0, 196 }, { 0, 292 }, { 469, 338 }, { 171, 344 },
	{ 0, 416 }, { 785, 528 }, { -338, 676 }, { -465, 748 }, { 0, 840 }, { 0, 888 },
	{ 380, 936 }, { 0, 1040 }, { 0, 1124 }, { -272, 1166 }, { 236, 1174 }, { -46, 1192 },
} ;
static const NAI_PT nai_y0[19] = {
	{ 1648, 4 }, { 1914, 116 }, { 1866, 180 }, { 1409, 256 }, { 1753, 324 }, { 1223, 400 },
	{ 1511, 528 }, { 1009, 686 }, { 987, 762 }, { 606, 896 }, { 891, 976 }, { 438, 1030 },
	{ 423, 1058 }, { 407, 1080 }, { 353, 1094 }, { 376, 1136 }, { 691, 1162 }, { 532, 1192 },
	{ 580, 1234 },
} ;
static const NAI_PT nai_z0[12] = {
	{ -14879, 4 }, { -13163, 168 }, { -12121, 284 }, { -11179, 396 }, { -10846, 474 }, { -8936, 624 },
	{ -8427, 676 }, { -6105, 904 }, { -3293, 1092 }, { -1065, 1152 }, { 549, 1196 }, { 2687, 1268 },
} ;
static const NAI_PT *const nai_line0[5] = { nai_rx0, nai_ry0, nai_rz0, nai_y0, nai_z0 } ;
static const Sint8 nai_line0_n[5] = { 30, 17, 18, 19, 12 } ;

/* and on the far side (dir 1) */
static const NAI_PT nai_rx1[49] = {
	{ -802, 4 }, { 318, 72 }, { -620, 92 }, { 214, 160 }, { -646, 192 }, { 631, 196 },
	{ -1350, 248 }, { 422, 280 }, { -124, 312 }, { -489, 344 }, { -1167, 384 }, { 1035, 408 },
	{ -724, 456 }, { -1106, 512 }, { 1380, 540 }, { 120, 560 }, { -479, 572 }, { 1215, 604 },
	{ 407, 656 }, { -427, 680 }, { -1157, 744 }, { 381, 784 }, { 1111, 820 }, { -1022, 888 },
	{ 904, 922 }, { 1063, 956 }, { 150, 962 }, { -494, 978 }, { 501, 988 }, { 1146, 1004 },
	{ 1011, 1024 }, { 176, 1048 }, { -260, 1058 }, { 501, 1064 }, { 325, 1074 }, { -397, 1080 },
	{ -602, 1088 }, { -230, 1098 }, { 359, 1102 }, { 854, 1118 }, { 1098, 1132 }, { 567, 1144 },
	{ -442, 1152 }, { -1240, 1164 }, { -661, 1174 }, { 2699, 1196 }, { 3012, 1248 }, { 2374, 1296 },
	{ 4448, 1596 },
} ;
static const NAI_PT nai_ry1[29] = {
	{ 0, 4 }, { 0, 72 }, { -379, 96 }, { 367, 148 }, { 0, 192 }, { 0, 196 },
	{ 320, 248 }, { -313, 308 }, { 0, 344 }, { 0, 412 }, { -417, 456 }, { 396, 520 },
	{ 0, 572 }, { -398, 604 }, { 0, 656 }, { -161, 684 }, { 0, 744 }, { 500, 792 },
	{ 528, 832 }, { 0, 888 }, { 0, 932 }, { -112, 996 }, { -577, 1032 }, { 0, 1048 },
	{ 0, 1080 }, { -105, 1100 }, { 0, 1128 }, { 0, 1160 }, { 0, 1600 },
} ;
static const NAI_PT nai_rz1[38] = {
	{ 0, 4 }, { 0, 72 }, { 0, 92 }, { 0, 160 }, { 0, 192 }, { 0, 196 },
	{ 0, 248 }, { -190, 280 }, { 0, 312 }, { 0, 344 }, { -559, 376 }, { 0, 412 },
	{ 405, 460 }, { 0, 520 }, { 0, 560 }, { 0, 572 }, { 0, 604 }, { 0, 656 },
	{ 0, 680 }, { 538, 760 }, { 0, 784 }, { -313, 824 }, { 0, 888 }, { 0, 932 },
	{ 0, 956 }, { 0, 964 }, { 462, 1000 }, { 0, 1024 }, { -303, 1048 }, { 0, 1056 },
	{ -284, 1072 }, { 0, 1080 }, { -454, 1100 }, { 0, 1112 }, { 538, 1132 }, { 0, 1160 },
	{ -921, 1178 }, { -1325, 1600 },
} ;
static const NAI_PT nai_y1[35] = {
	{ 1600, 4 }, { 1918, 40 }, { 1921, 76 }, { 1973, 100 }, { 1816, 120 }, { 1681, 160 },
	{ 1782, 188 }, { 1605, 232 }, { 1734, 272 }, { 1698, 280 }, { 1374, 320 }, { 1576, 372 },
	{ 1527, 404 }, { 1098, 448 }, { 1410, 512 }, { 1231, 556 }, { 1236, 584 }, { 983, 624 },
	{ 881, 668 }, { 921, 680 }, { 971, 720 }, { 1076, 748 }, { 1076, 788 }, { 402, 854 },
	{ 819, 908 }, { 349, 952 }, { 650, 988 }, { 110, 1040 }, { 282, 1080 }, { 482, 1104 },
	{ 301, 1128 }, { 77, 1156 }, { 456, 1180 }, { 837, 1218 }, { 414, 1600 },
} ;
static const NAI_PT nai_z1[18] = {
	{ -14815, 4 }, { -13861, 40 }, { -12878, 160 }, { -12350, 200 }, { -11620, 312 }, { -10920, 368 },
	{ -8508, 564 }, { -8251, 620 }, { -7644, 720 }, { -6750, 800 }, { -5611, 920 }, { -4375, 984 },
	{ -3965, 1042 }, { -2733, 1084 }, { -2110, 1116 }, { -1384, 1152 }, { 2040, 1240 }, { 2417, 1600 },
} ;
static const NAI_PT *const nai_line1[5] = { nai_rx1, nai_ry1, nai_rz1, nai_y1, nai_z1 } ;
static const Sint8 nai_line1_n[5] = { 49, 29, 38, 35, 18 } ;

/* where kind 4's two axles sit on it (each model is a pair of wheels) */
static const VEC3 nai_part_pos[2] = { { 0.0f, 4.5f, 18.0f }, { 0.0f, 4.5f, -14.0f } } ;

/* the frames kind 4 sets its puffs at, on each side */
static const Sint16 nai_puff0[13] = { 78, 232, 592, 614, 716, 748, 778, 1106, 1138, 1218, 1280, 1292, 1298 } ;
static const Sint16 nai_puff1[14] = { 48, 144, 202, 292, 582, 624, 806, 1098, 1164, 1254, 1292, 1312, 1326, 1536 } ;
static const Sint16 *const nai_puff_tbl[2] = { nai_puff0, nai_puff1 } ;
static const Sint8 nai_puff_n[2] = { 13, 14 } ;

/* kind 4's sound's pan, by side and where the camera is; one with its top bit set (-113, 0x80 and 15) is played three
   quarters as loud */
static const Sint8 nai_pan[2][17] = {
	{ 15, 14, 13, 12, 11, 10, 9, 8, 8, 8, 7, 6, 5, 4, 3, 2, 0 },
	{ -113, -113, 15, 14, 13, 13, 12, 12, 11, 11, 10, 10, 9, 9, 8, 8, 0 },
} ;

/* kind 6's rocking as kind 4 passes, and after. That game reads kind 6's second table with a turn for each of 5 keys of
   6 and, from its last frames, a key before its first (the tables lie one after the other there): they are one array here
   so that the same values are found. The table in use starts at 3. */
static const Float nai_rock[9] = {
	0.5f, 0.0f, 1.0f,
	0.4f, -0.2f, 0.1f, 0.0f, -0.1f, 0.0f,
} ;

/* how long each of kind 4's puffs lasts, by its number */
static const Sint16 nai_puff_time[15] = { 6, 6, 12, 12, 12, 25, 25, 50, 52, 54, 58, 50, 50, 50, 50 } ;

/* kind 10's swell */
static const Float nai_swell[16] = {
	0.0f, 0.1f, 0.5f, 2.0f, 0.5f, 0.0f, -0.5f, 0.0f,
	0.1f, 0.0f, -0.2f, -1.0f, -0.5f, 0.0f, 0.1f, 0.4f,
} ;

/* kind 11's models, counted from its first */
static const Sint16 nai_no11[8] = { 0, 0, 0, 11, 12, 12, 11, 0 } ;

/* the fog and light of that game's third stage (fog 2 and light 2 of its tables): a pale haze, and a light from the
   right and above. Its ambient colour is 0.8 on each of r, g and b */
static VEC3 nai_light = { 12.75f, 9.75f, 0.5f } ;
#define NAI_AMBIENT		0.8f
#define NAI_FOG_LEN		100
#define NAI_FOG_DENSITY	60000.0f

static NAI_ST nai_st[NAI_SLOTS] ;
static int nai_short ;		/* a work was wanted and there was none */
static int nai_gone ;		/* the work that is running gave itself back */
static Uint8 nai_car ;		/* a bit for each side's kind 4, set on the frame it sets its eighth or ninth puff */

#define ST( w )		( &nai_st[( w )->sub_type] )

static void nai_main( PLAYER_WORK *ew ) ;

/*==============================================================*/
/*			The one place the stage's sounds go through, as		*/
/*			that game's calls: 0 CpSnd_sw_vo_Req (a sound		*/
/*			starts, pan 0), 1 CpSnd_st_vol_Req (the volume of	*/
/*			one running, 0 to 127), 2 CpSnd_st_pan_Req (its pan	*/
/*			0 to 15, as that game computes it). Kind 3 is this	*/
/*			stage's in the audio's numbering (index + 1)		*/
/*==============================================================*/
enum { NAI_SE_START, NAI_SE_VOL, NAI_SE_PAN } ;
#define NAI_SE_KIND		3

static void nai_se( int what, int no, int val )
{
	switch( what ){
	case NAI_SE_START : host_stage_se( NAI_SE_KIND, no, val ) ; break ;
	case NAI_SE_VOL : host_stage_se_vol( NAI_SE_KIND, no, val ) ; break ;
	case NAI_SE_PAN : host_stage_se_pan( NAI_SE_KIND, no, val ) ; break ;
	}
}

/*==============================================================*/
/*			Where the camera is, in that game's units, as an	*/
/*			index into nai_pan (that game's camera goes to		*/
/*			+-312 on x, this one's to +-960)					*/
/*==============================================================*/
static int nai_pan_at( void )
{
	int at = ( int )( ( scr_work.eye[0].x * ( 312.0f / 960.0f ) + 320.0f ) / 40.0f ) ;

	if( at < 0 ) at = 0 ;
	if( at > 15 ) at = 15 ;
	return at ;
}

/*==============================================================*/
/*			A value between the keys of a curve					*/
/*==============================================================*/
static Float nai_tblmove( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = now / len ;

	return key[no] + ( key[( no + 1 ) % keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The same, the keys taken from the last				*/
/*==============================================================*/
static Float nai_tblrevs( const Float *key, Sint32 time, Sint32 now, Sint32 keys )
{
	Sint32 len = time / keys ;
	Sint32 no = keys - now / len - 1 ;

	keys = ( no - 1 ) % keys ;
	if( no == 0 ) keys = 0 ;
	return key[no] + ( key[keys] - key[no] ) / len * ( now % len ) ;
}

/*==============================================================*/
/*			The model a curve of numbers gives					*/
/*==============================================================*/
static Sint16 nai_mdlmove( const Sint16 *key, Sint32 time, Sint32 now, Sint32 keys )
{
	return key[now / ( time / keys ) % keys] ;
}

/*==============================================================*/
/*			The value of a line at x, between its points		*/
/*==============================================================*/
static Float nai_line( const NAI_PT *tbl, int x, int n )
{
	int i, j ;
	Float a ;

	for( i = 0 ; i < n ; i ++ ) if( tbl[i].key > x ) break ;
	if( i == n ) return tbl[n - 1].val ;
	if( i == 0 ) return tbl[0].val ;
	j = i - 1 ;
	a = ( Float )( x - tbl[j].key ) / ( Float )( tbl[i].key - tbl[j].key ) ;
	return tbl[j].val + ( ( Float )tbl[i].val - ( Float )tbl[j].val ) * a ;
}

/*==============================================================*/
/*			A model's texture scrolled (OBJ_UV_SCROLL of that	*/
/*			game): its vertices' u and v moved by the work's	*/
/*			scroll just before it is drawn, and put back before	*/
/*			the next such model, or the next frame, is. Only	*/
/*			the models of this stage's scrolled works are		*/
/*			ever changed, and each is drawn by them alone.		*/
/*			A model is its groups (80 bytes of header, the size	*/
/*			of the rest at 76), those their primitives (a head,	*/
/*			a count, then vertices of 32 bytes with bit 0 of	*/
/*			the first word set, or 8 bytes that point back);	*/
/*			u and v are at 24 and 28 of a vertex.				*/
/*==============================================================*/
static int *nai_uv_obj ;
static Float nai_uv_keep[NAI_UV_MAX * 2] ;

/* mode 0: keep what is there and move it by (du, dv); 1: put back what was kept */
static void nai_uv_walk( int *obj, int mode, Float du, Float dv )
{
	const Uint8 *p = ( const Uint8 * )obj + 24 ;
	int n = 0 ;

	while( *( const Sint32 * )p != 0 ){
		const Uint8 *prim = p + 80, *end = prim + *( const Sint32 * )( p + 76 ) ;

		while( prim < end && *( const Sint32 * )prim > 0 ){
			Sint32 head = *( const Sint32 * )prim ;
			Sint32 cnt = *( const Sint32 * )( prim + 4 ) * ( head & 8 ? 3 : 1 ) ;

			prim += 8 ;
			while( cnt -- > 0 ){
				if( *( const Sint32 * )prim & 1 ){
					Float *uv = ( Float * )( prim + 24 ) ;

					if( n < NAI_UV_MAX ){
						if( mode == 0 ){
							nai_uv_keep[n * 2] = uv[0] ;
							nai_uv_keep[n * 2 + 1] = uv[1] ;
							uv[0] += du ;
							uv[1] += dv ;
						} else {
							uv[0] = nai_uv_keep[n * 2] ;
							uv[1] = nai_uv_keep[n * 2 + 1] ;
						}
					}
					n ++ ;
					prim += 32 ;
				} else prim += 8 ;
			}
		}
		p += 80 + *( const Sint32 * )( p + 76 ) ;
	}
}

static void nai_uv_undo( void )
{
	if( nai_uv_obj ) nai_uv_walk( nai_uv_obj, 1, 0.0f, 0.0f ) ;
	nai_uv_obj = 0 ;
}

/* the work's routine run before it is drawn (disp_func); u is moved by scroll_u and v taken by scroll_v, as that game does */
static void nai_uv_pre( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	nai_uv_undo() ;
	if( !ew->obj ) return ;
	nai_uv_walk( ( int * )ew->obj, 0, s->scroll_u, -s->scroll_v ) ;
	nai_uv_obj = ( int * )ew->obj ;
}

/*==============================================================*/
/*			A work of the stage, or none						*/
/*==============================================================*/
static PLAYER_WORK *nai_get( PLAYER_WORK *master, Uint8 flag, int no, int kind, Sint32 draw )
{
	PLAYER_WORK *ew ;
	int slot ;

	for( slot = 0 ; slot < NAI_SLOTS && nai_st[slot].used ; slot ++ ) ;
	if( slot >= NAI_SLOTS || !( ew = work_get( master, CHAIN_SET, flag ) ) ){
		if( !nai_short ++ ) host_stage_warn( "no free work for the stage's models" ) ;
		return 0 ;
	}
	memset( &nai_st[slot], 0, sizeof( NAI_ST ) ) ;
	nai_st[slot].used = 1 ;
	nai_st[slot].scale.x = nai_st[slot].scale.y = nai_st[slot].scale.z = 1.0f ;
	ew->sub_type = slot ;
	ew->jmp_addr = nai_main ;
	ew->disp_func = 0 ;
	ew->id = no ;
	ew->obj = obj_stg->obj[no] ;
	ew->type = kind ;
	ew->dir = 0 ;
	ew->timer0 = 0 ;
	ew->timer1 = 0 ;
	ew->routine_0 = 0 ;
	ew->master_w = master ;
	ew->base_mtx = 0 ;
	ew->obj_flag = draw | OBJ_BRIGHT ;
	ew->fade.trnsl = 1.0f ;
	ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
	return ew ;
}

/*==============================================================*/
/*			A work given back, which then runs no more			*/
/*==============================================================*/
static void nai_free( PLAYER_WORK *ew )
{
	ST( ew )->used = 0 ;
	ew->disp_flag = 0 ;
	ew->disp_func = 0 ;
	ew->base_mtx = 0 ;
	Push_work( ew ) ;
	nai_gone = 1 ;
}

/*==============================================================*/
/*			This port's 16:9 layout: how far a place of nai_pos	*/
/*			moves on x. Each assembly moves rigidly by the		*/
/*			distance of its one anchor: the parked jeep with	*/
/*			its people and flags (STAGE_NAI_JEEP_SHIFT, as in	*/
/*			stage_fill_nairobi.c), and the far flag with its	*/
/*			banner. The cars' lines and the clouds stay.		*/
/*==============================================================*/
#define NAI_FLAG_X		(-900.0f)

static Float nai_shift( int pos )
{
	switch( pos ){
	case 1 : case 3 : case 9 : case 10 : case 11 : case 12 : case 14 :
		return STAGE_NAI_JEEP_SHIFT ;
	case 2 : case 13 :
		return stage_layout_x( NAI_FLAG_X, 900.0f, 250.0f ) - NAI_FLAG_X ;
	}
	return 0.0f ;
}

/*==============================================================*/
/*			The stage's models set, its fog and its light		*/
/*==============================================================*/
void stage_nairobi_set( void )
{
	PLAYER_WORK *ew ;
	int i ;

	memset( nai_st, 0, sizeof( nai_st ) ) ;
	nai_short = 0 ;
	nai_car = 0 ;
	nai_uv_obj = 0 ;	/* the model file is read afresh with each stage, so nothing is left to put back */
	for( i = 0 ; i < 24 ; i ++ ){
		const NAI_EF *ef = &nai_ef[i] ;
		NAI_ST *s ;
		Sint32 draw = 0 ;

		if( ef->pos ) draw |= OBJ_POS ;
		if( ef->rot ) draw |= OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z ;
		if( !( ew = nai_get( 0, LIST_END, ef->no, ef->kind, draw ) ) ) continue ;
		s = ST( ew ) ;
		ew->dir = ef->dir ;
		ew->timer0 = ef->timer ;
		s->shift = nai_shift( ef->pos ) ;
		s->pos = s->spd = nai_pos[ef->pos] ;
		s->rot = nai_rot[ef->rot] ;
		/* the first is the stage's own model, which the stage draws itself: this one only stands for it */
		if( i == 0 ) ew->obj = 0 ;
	}
	light_dir_set( &nai_light ) ;
	light_amb_set( NAI_AMBIENT ) ;
	fog_work.on = 1 ;
	fog_work.len = NAI_FOG_LEN ;
	fog_work.density = NAI_FOG_DENSITY ;
	fog_work.r = bright_work.rate[1] * 230 ;
	fog_work.g = bright_work.rate[2] * 230 ;
	fog_work.b = bright_work.rate[3] * 190 ;
}

/*==============================================================*/
/*			Kind 0: still										*/
/*==============================================================*/
static void nai_00_move( PLAYER_WORK *ew )
{
}

/*==============================================================*/
/*			Kind 1: slides slowly down and away; the three		*/
/*			sheets (and their copies to either side) meet		*/
/*			again as it starts over								*/
/*==============================================================*/
static void nai_01_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	if( ++ ew->timer0 >= 15000 ) ew->timer0 = 0 ;
	s->pos.z = s->spd.z - ew->timer0 * 1738.9f / 15000.0f ;
	s->pos.y = s->spd.y - ew->timer0 * 60.73f / 15000.0f ;
}

/*==============================================================*/
/*			Kind 2: shown once a lap, as kind 4 passes, with	*/
/*			its texture scrolled								*/
/*==============================================================*/
static void nai_02_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;
	Sint32 at, end, len ;

	if( ew->dir == 0 ){
		end = 2000 ;
		at = 1132 ;
		len = 80 ;
	} else {
		end = 1800 ;
		len = 100 ;
		at = 1110 ;
	}
	s->in_screen = 0 ;
	s->uv = 0 ;
	if( ++ ew->timer0 >= end ) ew->timer0 = 0 ;
	if( ew->timer0 == at ) ew->timer1 = len ;
	if( ew->timer1 ){
		/* The scrolling sand follows the dune for each car. Blend the vertex
		   alpha at the sides of its strip and ease it in and out over eight frames. */
		int age = len - ew->timer1 ;
		int fade = age < ew->timer1 ? age : ew->timer1 ;
		ew->obj_flag |= OBJ_TRNSL ;
		ew->fade.trnsl = 0.48f * ( fade < 8 ? fade * 0.125f : 1.0f ) ;
		s->in_screen = 1 ;
		s->uv = 1 ;
		s->scroll_u = 0.0f ;
		s->scroll_v = -0.75f / len * age ;
		ew->timer1 -- ;
	}
}

/*==============================================================*/
/*			Kind 3: through its models six times as kind 4		*/
/*			passes												*/
/*==============================================================*/
static void nai_03_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_ROT_X | OBJ_ROT_Z ;
	case 1 :
		if( nai_car ){
			ew->routine_0 ++ ;
			s->type0 = 0 ;
		}
		break ;
	case 2 :
		if( ++ ew->timer0 >= ew->dir * 3 ){
			ew->timer0 = 0 ;
			s->type0 ++ ;
			if( s->type0 >= 6 ) ew->routine_0 = 1 ;
		}
		ew->obj = obj_stg->obj[ew->id + ew->timer0 / ew->dir] ;
		break ;
	}
}

/*==============================================================*/
/*			A part of kind 4's model, on it: an axle that turns	*/
/*			(kind 5). Its place is kept in that game's units as	*/
/*			it is, not times the car's scale as that game does:	*/
/*			its matrix here has the car's scale in it already	*/
/*==============================================================*/
static void nai_04_pull_sub( PLAYER_WORK *ew, int no )
{
	PLAYER_WORK *nw = nai_get( ew, LIST_BEHIND, 7, 5, OBJ_POS | OBJ_ROT_X ) ;

	if( !nw ) return ;
	ST( nw )->pos = ST( nw )->spd = nai_part_pos[no] ;
	nw->base_mtx = &ew->obj_mtx ;
}

/*==============================================================*/
/*			Kind 4's scrolled texture, on it (kind 7)			*/
/*==============================================================*/
static void nai_04_pull_sub2( PLAYER_WORK *ew )
{
	PLAYER_WORK *nw = nai_get( ew, LIST_BEHIND, ew->dir + 22, 7, 0 ) ;

	if( !nw ) return ;
	nw->base_mtx = &ew->obj_mtx ;
	nw->obj_flag |= OBJ_TRNSL ;
}

/*==============================================================*/
/*			Kind 4's puff no (kind 8), where it is				*/
/*==============================================================*/
static void nai_04_pull_sub3( PLAYER_WORK *ew, Sint16 no )
{
	NAI_ST *s = ST( ew ) ;
	PLAYER_WORK *nw = nai_get( ew, LIST_BEHIND, 21, 8, OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z | OBJ_SCALE | OBJ_TRNSL ) ;

	if( !nw ) return ;
	ST( nw )->puff = no ;
	ST( nw )->pos = ST( nw )->spd = s->pos ;
	ST( nw )->scale = s->scale ;
	ST( nw )->rot = s->rot ;
	nw->fade.trnsl = 1.0f ;
}

/*==============================================================*/
/*			This port's: kind 4's last jump flies over the		*/
/*			fighters. That game's line brings the cars down to	*/
/*			their heads with this camera. The height is added	*/
/*			to the drawn car only, from the frame it leaves the	*/
/*			ground (nai_jump), so its puffs stay where the		*/
/*			wheels touched; its trail of dust thins as it rises	*/
/*==============================================================*/
static const struct { Sint16 from, full ; Float up ; } nai_jump[2] = {
	{ 1138, 1158, 180.0f }, { 1164, 1178, 180.0f },
} ;

static Float nai_lift( int dir, int at )
{
	Float t = ( Float )( at - nai_jump[dir].from ) / ( Float )( nai_jump[dir].full - nai_jump[dir].from ) ;

	if( t <= 0.0f ) return 0.0f ;
	if( t > 1.0f ) t = 1.0f ;
	return nai_jump[dir].up * t * t * ( 3.0f - 2.0f * t ) ;
}

/*==============================================================*/
/*			Kind 4: passes along its lines once a lap, with		*/
/*			its parts, its puffs and its sound					*/
/*==============================================================*/
static void nai_04_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;
	const NAI_PT *const *line ;
	const Sint8 *n ;
	const Sint16 *p ;
	Sint32 len, end ;
	Sint8 i, hit ;
	Uint8 se ;

	if( ew->routine_0 == 0 ){
		ew->routine_0 ++ ;
		nai_car = 0 ;
		ew->obj_flag = OBJ_POS | OBJ_ROT_X | OBJ_ROT_Y | OBJ_ROT_Z | OBJ_SCALE | OBJ_BRIGHT ;
		nai_04_pull_sub2( ew ) ;
		nai_04_pull_sub( ew, 0 ) ;
		nai_04_pull_sub( ew, 1 ) ;
		s->utimer = 0 ;
		s->pan = 0 ;
	}
	if( ew->dir == 0 ){
		line = nai_line0 ;
		n = nai_line0_n ;
		end = 1600 ;
		len = 2000 ;
	} else {
		line = nai_line1 ;
		n = nai_line1_n ;
		end = 1600 ;
		len = 1800 ;
	}
	if( ++ ew->timer0 >= len ) ew->timer0 = 0 ;
	if( ew->timer0 >= end ){
		s->in_screen = 0 ;
		return ;
	}
	hit = 0 ;
	p = nai_puff_tbl[ew->dir] ;
	for( i = 0 ; i < nai_puff_n[ew->dir] ; i ++ ){
		if( ew->timer0 == *p ){
			nai_04_pull_sub3( ew, i ) ;
			if( i == 8 || i == 7 ){
				hit = 1 ;
				nai_car |= 1 << ew->dir ;
			}
		}
		p ++ ;
	}
	if( !hit ) nai_car &= ~( 1 << ew->dir ) ;

	s->scale.x = s->scale.y = s->scale.z = ew->timer0 * 1.0f / len + 0.28f ;
	s->rot.x = nai_line( line[0], ew->timer0, n[0] ) * 1440.0f / 65536.0f ;
	s->rot.y = nai_line( line[1], ew->timer0, n[1] ) * 1440.0f / 65536.0f ;
	s->rot.z = nai_line( line[2], ew->timer0, n[2] ) * 1440.0f / 65536.0f ;
	s->pos.y = nai_line( line[3], ew->timer0, n[3] ) / 16.0f ;
	s->pos.z = nai_line( line[4], ew->timer0, n[4] ) / 16.0f ;
	s->lift = nai_lift( ew->dir, ew->timer0 ) ;

	se = !ew->dir ? 8 : 9 ;
	if( ew->timer0 == end / 2 ){
		nai_se( NAI_SE_START, se, 0 ) ;
		nai_se( NAI_SE_VOL, se, 0 ) ;
		s->utimer = 0 ;
		s->pan = nai_pan_at() ;
		nai_se( NAI_SE_PAN, se, nai_pan[ew->dir][s->pan] & 15 ) ;
	}
	if( ew->timer0 == 1100 ){
		nai_se( NAI_SE_START, se + 2, 0 ) ;
		s->pan = nai_pan_at() ;
		nai_se( NAI_SE_PAN, se + 2, nai_pan[ew->dir][s->pan] & 15 ) ;
	}
	if( ew->timer0 > end / 2 ){
		if( ( ew->timer0 & 15 ) == 0 ){
			s->pan = nai_pan_at() ;
			nai_se( NAI_SE_PAN, se, nai_pan[ew->dir][s->pan] & 15 ) ;
		}
		if( ( ew->timer0 & 7 ) == 0 ){
			s->utimer += 4 ;
			if( s->utimer >= 127 ) s->utimer = 127 ;
			if( nai_pan[ew->dir][s->pan] < 0 ) nai_se( NAI_SE_VOL, se, s->utimer / 4 * 3 ) ;
			else nai_se( NAI_SE_VOL, se, s->utimer ) ;
		}
	}
}

/*==============================================================*/
/*			Kind 5: a part of kind 4, its axle turning			*/
/*==============================================================*/
static void nai_05_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	s->in_screen = ST( ew->master_w )->in_screen ;
	s->pos = s->spd ;
	if( ++ ew->timer0 >= 360 ) ew->timer0 = 0 ;
	s->rot.x = ew->timer0 * 20.0f ;
}

/*==============================================================*/
/*			Kind 6: rocks six times as kind 4 passes, then		*/
/*			four times less										*/
/*==============================================================*/
static void nai_06_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_ROT_X | OBJ_ROT_Z ;
	case 1 :
		if( nai_car ){
			ew->routine_0 ++ ;
			s->type0 = 0 ;
		}
		break ;
	case 2 :
		if( ++ ew->timer0 >= ew->dir * 3 ){
			ew->timer0 = 0 ;
			s->type0 ++ ;
			if( s->type0 >= 6 ) ew->routine_0 ++ ;
		} else {
			s->rot.x = nai_tblmove( &nai_rock[0], ew->dir * 3, ew->timer0, 3 ) ;
			s->rot.z = nai_tblrevs( &nai_rock[0], ew->dir * 3, ew->timer0, 3 ) ;
		}
		break ;
	case 3 :
		if( nai_car == 0 ){
			if( ++ ew->timer0 >= 48 ){
				ew->timer0 = 0 ;
				s->type0 ++ ;
				if( s->type0 >= 4 ) ew->routine_0 = 1 ;
			} else {
				s->rot.x = nai_tblmove( &nai_rock[3], 48, ew->timer0, 5 ) ;
				s->rot.z = nai_tblrevs( &nai_rock[3], 48, ew->timer0, 5 ) ;
			}
		} else {
			ew->routine_0 = 2 ;
			s->type0 = 0 ;
			ew->timer0 = 0 ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 7: kind 4's texture, scaled with it and		*/
/*			scrolled											*/
/*==============================================================*/
static void nai_07_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	s->in_screen = ST( ew->master_w )->in_screen ;
	s->uv = 1 ;
	s->scroll_u = 0.0f ;
	s->scroll_v = ew->timer1 * 0.02f ;
	if( ++ ew->timer1 >= 50 ) ew->timer1 = 0 ;
	/* the dust is raised from the ground: none once the car is well off it in its last jump */
	ew->fade.trnsl = 1.0f - ST( ew->master_w )->lift / 80.0f ;
	if( ew->fade.trnsl <= 0.0f ) s->in_screen = 0 ;
}

/*==============================================================*/
/*			Kind 8: a puff that swells and fades				*/
/*==============================================================*/
static void nai_08_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ), *m = ST( ew->master_w ) ;
	static Sint16 scroll = 0 ;

	( void )scroll ;
	s->uv = 1 ;
	s->scroll_u = 0.0f ;
	s->scroll_v = ew->timer0 * 0.01f ;
	if( ++ ew->timer0 >= 100 ) ew->timer0 = 0 ;
	s->scale = m->scale ;
	s->rot = m->rot ;
	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		s->in_screen = 1 ;
		ew->timer1 = nai_puff_time[s->puff] ;
		s->acc.x = 0.024f ;
		s->acc.y = 1.0f / ew->timer1 ;
		ew->fade.trnsl = 1.0f ;
		s->acc.z = 0.0f ;
	case 1 :
		ew->timer1 -- ;
		if( ew->timer1 <= 0 ){
			ew->routine_0 ++ ;
			s->in_screen = 0 ;
			break ;
		}
		s->acc.z = s->acc.z + s->acc.x ;
		s->scale.x = s->scale.x + s->acc.z ;
		s->scale.y = s->scale.y + s->acc.z ;
		ew->fade.trnsl = ew->fade.trnsl - s->acc.y ;
		break ;
	case 2 :
		nai_free( ew ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 9: through its models, and through six others	*/
/*			as kind 4 passes									*/
/*==============================================================*/
static void nai_09_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_ROT_X | OBJ_ROT_Z ;
		ew->timer0 = 0 ;
	case 1 :
		if( nai_car ){
			ew->routine_0 ++ ;
			s->type0 = 0 ;
		} else {
			if( ++ ew->timer0 >= ew->dir * 3 ) ew->timer0 = 0 ;
			ew->obj = obj_stg->obj[ew->timer0 / ew->dir + 24] ;
		}
		break ;
	case 2 :
		if( ++ ew->timer0 >= ew->dir * 3 ){
			ew->timer0 = 0 ;
			s->type0 ++ ;
			if( s->type0 >= 6 ) ew->routine_0 = 1 ;
		} else {
			ew->obj = obj_stg->obj[ew->timer0 / ew->dir + 10] ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Kind 10: swells and shrinks on z, its way by dir	*/
/*==============================================================*/
static void nai_0a_move( PLAYER_WORK *ew )
{
	NAI_ST *s = ST( ew ) ;

	switch( ew->routine_0 ){
	case 0 :
		ew->routine_0 ++ ;
		ew->obj_flag |= OBJ_SCALE ;
		s->scale.x = 1.0f ;
		s->scale.y = 1.0f ;
		s->scale.z = 1.0f ;
	case 1 :
		if( ++ ew->timer0 >= 256 ) ew->timer0 = 0 ;
		if( ew->dir ) s->scale.z = nai_tblmove( nai_swell, 256, ew->timer0, 16 ) ;
		else s->scale.z = nai_tblrevs( nai_swell, 256, ew->timer0, 16 ) ;
		break ;
	}
}

/*==============================================================*/
/*			Kind 11: through its models once as kind 4 passes	*/
/*==============================================================*/
static void nai_0b_move( PLAYER_WORK *ew )
{
	switch( ew->routine_0 ){
	case 0 :
		if( nai_car ) ew->routine_0 ++ ;
		break ;
	case 1 :
		if( ++ ew->timer0 >= 80 ){
			ew->timer0 = 0 ;
			ew->routine_0 = 0 ;
		} else {
			ew->obj = obj_stg->obj[nai_mdlmove( nai_no11, 80, ew->timer0, 8 ) + ew->id] ;
		}
		break ;
	}
}

/*==============================================================*/
/*			A model's frame, by its kind, then its place		*/
/*			and turns in this game's units						*/
/*==============================================================*/
static void nai_main( PLAYER_WORK *ew )
{
	static void ( *kind_tbl[NAI_KINDS] )( PLAYER_WORK *ew ) = {
		nai_00_move, nai_01_move, nai_02_move, nai_03_move, nai_04_move, nai_05_move,
		nai_06_move, nai_07_move, nai_08_move, nai_09_move, nai_0a_move, nai_0b_move,
	} ;
	NAI_ST *s = ST( ew ) ;

	nai_gone = 0 ;
	if( ew->id == 0 && ew->type == 0 && !ew->obj ) nai_uv_undo() ;	/* the first work, once a frame: what was scrolled goes back */
	s->in_screen = 1 ;
	kind_tbl[ew->type]( ew ) ;
	if( nai_gone ) return ;
	ew->obj_flag |= OBJ_BRIGHT ;
	/* the first model is the stage's own, which has no model here */
	ew->disp_flag = s->in_screen && ew->obj ? 1 : 0 ;
	ew->disp_func = s->uv ? nai_uv_pre : 0 ;
	ew->pos.x = s->pos.x * NAI_UNIT + s->shift ;
	ew->pos.y = s->pos.y * NAI_UNIT + s->lift ;
	ew->pos.z = s->pos.z * NAI_UNIT ;
	ew->rot[0] = DEG_ANG( s->rot.x ) ;
	ew->rot[1] = DEG_ANG( s->rot.y ) ;
	ew->rot[2] = DEG_ANG( s->rot.z ) ;
	ew->scale = s->scale ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "stg_nairobi.c" End of File	*/
#endif
