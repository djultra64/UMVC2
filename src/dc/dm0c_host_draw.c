#ifdef HOST_PORT
/* DM0C, the port's part of OPTION MODE, THE DRAWING: the pills and the rows of each page, a question, drawn with the
   menu's own plates, cursor, wallpaper, headline and lettering. Only drawing: what the
   rows are, their values and what moving them does is options_host.c (host_opt_*), the state machine is dm0c_host.c.
   This file can be replaced as a whole by another look. None of this is in the original game. */
#include "player.h"
#include "nl.h"
#include "dm.h"
#include "port_actions.h"
#include "port_menu.h"
#include "music_menu.h"
#include "menu_type.h"
#include "disc_type.h"
#include "port_secret.h"
#include "fighter_mods.h"
extern int host_unlock ;

/* options_host.c (the host's own functions; no SDL on this side) */
extern int host_opt_on( void ) ;
extern const char *host_opt_title( int page ) ;
extern int host_opt_rows( int page ) ;
extern const char *host_opt_label( int page, int row ) ;
extern const char *host_opt_value( int page, int row, char *buf, int size ) ;
extern int host_opt_arrows( int page, int row ) ;
extern int host_opt_off( int page, int row ) ;
extern const char *host_opt_hint( int page, int row ) ;
extern int host_opt_press( int page, int row, int way ) ;
extern void host_opt_cursor( int page, int row ) ;
extern int host_opt_capture( void ) ;
extern int host_opt_alts( int page, int row, char names[][24], int max, int *cur ) ;
extern int host_opt_meter( int page, int row ) ;
extern const char *host_opt_note( int page, int row ) ;
extern int host_opt_slot( void ) ;
extern const char *host_opt_bindslot( int page, int row, int slot, char *buf, int size ) ;
extern int host_opt_capkind( void ) ;
extern const char *host_opt_pressing( void ) ;
extern int host_opt_field( char *text, int size, int *cursor, char *msg, int msize ) ;
extern const char *host_opt_device( int page, char *buf, int size ) ;
extern int host_kit_mode( void ) ;
extern void host_oval_at( int entry, Float *x, Float *y ) ;
extern void host_log( const char *fmt, ... ) ;
extern int strlen( const char *s ) ;
extern PLAYER_WORK *headline_set( int no ) ;
extern PLAYER_WORK *headline_sub_set( int no ) ;
extern void scr_2d_matrix_set( void ) ;
extern Float obj_scale_max( VEC3 *scale ) ;
extern void option_return( void ) ;
extern int decide_ck( void ) ;
extern int cancel_ck( void ) ;
extern int ud_select_loop( Uint16 sw, int no, int max ) ;
extern Uint16 menu_sw_get( Uint8 side_bit ) ;

#define PERSP		320.0f	/* the menu's perspective: a unit is PERSP / depth pixels */
#define PLATE_Z		13.0f	/* the depth the plates are put at */
#define GLASS_Z		12.4f	/* and the glass body's (170), whose vertices hold it */

#define PILLS	HOST_OPTION_PILLS
#define TZ	( 11.0f )

/* The old font lifetime hooks also run on the way out of the menu. The captured faces persist. */
void host_font_start( void )
{
	type_ready() ;
}

void host_font_stop( void )
{
}

void host_font_frame( void )
{
}

/****************************************************************/
/*			The menu's models, at the screen's pixels			*/
/****************************************************************/
void host_plate( int obj, Float cx, Float cy, Float sx, Float sy, Float zoff, Float r, Float g, Float b, Float trnsl )
{
	VEC3 sc ;
	Float unit = PERSP / ( obj == 170 ? GLASS_Z : PLATE_Z - zoff ) ;	/* pixels, at the depth it shows at */

	sc.x = sx ;
	sc.y = sy ;
	sc.z = 1.0f ;
	scr_2d_matrix_set() ;
	nlPushMatrix( 0 ) ;
	nlUnitMatrix() ;
	nlTranslate( ( cx + option_w.adjust_x - 320.0f ) / unit, ( 240.0f - cy - option_w.adjust_y ) / unit, -PLATE_Z + zoff ) ;
	nlScaleV( &sc ) ;
	nlSetScaleFactor( ( int )obj_scale_max( &sc ) ) ;
	nlObjPutSetFadeColor( r, g, b ) ;
	nlObjPutTrnsl( obj_dm0c->obj[obj], trnsl ) ;
	nlPopMatrix( 1 ) ;
}


/****************************************************************/
/*			Colours of text: a face and an edge					*/
/****************************************************************/
#define WHITE		0xffffff
#define BLACK		0x080810
#define EDGE_ROW	0xb7a5b1
#define EDGE_BIND	0xbda6b9
#define GREY_ALT	0x9a96a8
#define CYAN_ON		0x00b8d8
#define SLASH_COL	0xc1b9c5
#define YELLOW		0xffe800
#define BIND_IDLE	0xbbb7cd
#define OX			PICTURE_X0	/* the pages are laid out on the picture: the game's 640 by 480 starts here */
#define MID			PICTURE_MID	/* and its middle */
#define AT( x )		( ( x ) - 107.0f + OX )	/* a place given in the 854 by 480 picture, at the same place of the game's 640 */
#ifdef MVC2_PICTURE_43
#define WIDE( wide, narrow )	( narrow )
#else
#define WIDE( wide, narrow )	( wide )
#endif

static TypeStyle host_style( Uint32 face, Uint32 edge, int width )
{
	Uint32 bottom = ( ( ( face >> 16 ) & 255 ) * 94 / 100 << 16 ) |
	                ( ( ( face >> 8 ) & 255 ) * 94 / 100 << 8 ) | ( face & 255 ) * 94 / 100 ;
	TypeStyle style = { 0xff000000 | face, 0xff000000 | bottom, 0xff000000 | edge,
	                    width > 1 && edge != WHITE ? 1.9f : 1.0f } ;
	return style ;
}

/* A string by its middle in the 854 picture, with a shared cap height and baseline. */
static void host_word( Float cx, Float cy, Uint32 face, Uint32 edge, int edge_w, Float cap, Float maxw, const char *str )
{
	TypeStyle style = host_style( face, edge, edge_w ) ;
	cap = type_fit( cap, maxw, str ) ;
	type_put( cx + option_w.adjust_x - type_width( cap, str ) * 0.5f, cy + option_w.adjust_y - cap * 0.5f,
	          TZ, 0.0f, cap, &style, str ) ;
}

static Float word_w( Float cap, const char *str )
{
	return type_width( cap, str ) ;
}

/* A string turned counterclockwise about its middle. */
static void host_word_turn( Float cx, Float cy, Float cap, Float deg, const char *str )
{
	TypeStyle style = host_style( YELLOW, 0x000000, 2 ) ;
	Float ca = nlCos( DEG_ANG( deg ) ), sa = nlSin( DEG_ANG( deg ) ), w ;

	cap = type_fit( cap, 104.0f, str ) ;
	w = type_width( cap, str ) ;
	type_put( cx + option_w.adjust_x - ( w * ca + cap * sa ) * 0.5f,
	          cy + option_w.adjust_y + ( w * sa - cap * ca ) * 0.5f, TZ, deg, cap, &style, str ) ;
}

/****************************************************************/
/*			The disc's models, put by where they show			*/
/****************************************************************/
/* each model's bounds at the menu's depth: numbers from the draw logs, the models are the disc's */
static const struct { Sint16 obj ; Float x0, y0, x1, y1 ; } pbox[] = {
	{ 86, 256.92f, 232.61f, 383.08f, 247.39f },
	{ 87, 263.33f, 233.66f, 376.67f, 246.34f },
	{ 205, 290.65f, 230.15f, 349.35f, 249.85f },
	{ 95, 290.46f, 224.31f, 320.00f, 255.69f },
	{ 96, 196.92f, 224.31f, 443.08f, 255.69f },
	{ 97, 320.00f, 224.31f, 349.54f, 255.69f },
	{ 117, 273.23f, 230.40f, 366.77f, 249.60f },
	{ 141, 180.43f, 213.42f, 459.57f, 266.58f },
	{ 140, 180.43f, 213.42f, 459.57f, 266.58f },
	{ 142, 180.43f, 213.42f, 459.57f, 266.58f },
	{ 126, 298.93f, 228.46f, 341.07f, 251.54f },
	{ 125, 288.00f, 230.40f, 352.00f, 249.60f },
	{ 100, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 101, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 102, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 103, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 104, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 105, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 106, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 107, 305.23f, 230.77f, 334.77f, 249.23f },
	{ 161, 205.97f, 115.98f, 434.03f, 364.16f },
	{ 170, 180.16f, 195.31f, 308.66f, 335.16f },
	{ 127, 251.21f, 189.04f, 388.79f, 290.96f },
	{ 128, 253.28f, 190.57f, 386.72f, 289.43f },
	{ 203, 278.46f, 231.69f, 361.54f, 248.31f },
	{ 204, 278.46f, 231.69f, 361.54f, 248.31f },
	{ 108, 308.92f, 230.77f, 331.08f, 249.23f },
	{ 94, 234.62f, 230.77f, 405.38f, 249.23f },
	{ 163, 309.85f, 229.85f, 320.00f, 250.15f },
	{ 164, 292.92f, 229.85f, 347.08f, 250.15f },
	{ 165, 320.00f, 229.85f, 330.15f, 250.15f },
	{ 166, 308.92f, 228.92f, 320.00f, 251.08f },
	{ 167, 292.92f, 228.92f, 347.08f, 251.08f },
	{ 168, 320.00f, 228.92f, 331.08f, 251.08f },
} ;
#define PBOXES	( ( int )( sizeof( pbox ) / sizeof( pbox[0] ) ) )

static Float zbase ;	/* what a window's own pieces are put in front of (its glass is at 0.6 or so) */

static int pbox_find( int obj )
{
	int i ;

	for( i = 0 ; i < PBOXES ; i ++ ) if( pbox[i].obj == obj ) return i ;
	return -1 ;
}

/* the model obj with its bounds on the rectangle (x0, y0) to (x1, y1) of the 854 picture; negative sizes turn it about its middle */
static void host_piece( int obj, Float x0, Float y0, Float x1, Float y1, Float zoff, Float r, Float g, Float b, Float trnsl )
{
	int i = pbox_find( obj ) ;
	Float sx, sy, cx, cy, near = ( PLATE_Z - zoff - zbase ) / PLATE_Z ;	/* the bounds are the plates' depth's */

	if( i < 0 ) return ;
	x0 -= OX ;
	x1 -= OX ;
	sx = ( x1 - x0 ) / ( pbox[i].x1 - pbox[i].x0 ) ;
	sy = ( y1 - y0 ) / ( pbox[i].y1 - pbox[i].y0 ) ;
	cx = ( x0 + x1 ) * 0.5f - ( ( pbox[i].x0 + pbox[i].x1 ) * 0.5f - 320.0f ) * sx ;
	cy = ( y0 + y1 ) * 0.5f - ( ( pbox[i].y0 + pbox[i].y1 ) * 0.5f - 240.0f ) * sy ;
	host_plate( obj, cx, cy, sx * near, sy * near, zoff + zbase, r, g, b, trnsl ) ;
}

static void host_piece_at( int obj, Float cx, Float cy, Float w, Float h, Float zoff, Float shade, Float trnsl )
{
	host_piece( obj, cx - w * 0.5f, cy - h * 0.5f, cx + w * 0.5f, cy + h * 0.5f, zoff, shade, shade, shade, trnsl ) ;
}

/* a glass frame (the key page's body 170 and its frame 161, as one) on the rectangle: the rail tinted, the frame turned for the cyan
   one. The body's vertices hold its place (6 units left and 2 down of the middle, 10.2 by 11.1 units), so it is put by that */
static void host_glass( Float cx, Float cy, Float w, Float h, Float r, Float g, Float b, int turn )
{
	Float unit = PERSP / GLASS_Z, sx = w / ( 10.2f * unit ), sy = h / ( 11.1f * unit ) ;

	cx -= OX ;
	host_plate( 170, cx + 6.0f * unit * sx, cy - 2.0f * unit * sy, sx, sy, 13.0f, 1.0f, 1.0f, 1.0f, 1.0f ) ;
	host_plate( 161, cx, cy, turn ? -sx : sx, turn ? -sy : sy, 0.61f, r, g, b, 1.0f ) ;
}

/* the blink of the line the cursor is on */
static Float host_blink( PLAYER_WORK *w )
{
	return nlCos( DEG_ANG( w->timer1 ) ) * 0.5f + 0.5f ;
}

/* a capsule from x0 to x1, h tall: its two ends as they are and the middle stretched; dim at rest */
static void host_capsule( Float x0, Float x1, Float cy, Float h, Float shade )
{
	Float cap = h * 0.94f ;

	host_piece( 96, x0 + cap * 0.5f, cy - h * 0.5f, x1 - cap * 0.5f, cy + h * 0.5f, 0.0f, shade, shade, shade, 1.0f ) ;
	host_piece( 95, x0, cy - h * 0.5f, x0 + cap, cy + h * 0.5f, 0.01f, shade, shade, shade, 1.0f ) ;
	host_piece( 97, x1 - cap, cy - h * 0.5f, x1, cy + h * 0.5f, 0.01f, shade, shade, shade, 1.0f ) ;
}

/* the EXIT of a page: a capsule with the disc's lettering, and the glow when the cursor is on it */
static void host_exit( PLAYER_WORK *w, Float cx, Float cy, int sel )
{
	Float s = sel ? 1.0f : 0.85f ;

	host_capsule( cx - 51.5f, cx + 51.5f, cy, 31.0f, s ) ;
	host_piece_at( 126, cx, cy, 42.0f, 23.0f, 0.02f, s, 1.0f ) ;
	if( sel ) host_piece_at( 125, cx, cy, 80.0f, 22.0f, 0.03f, 1.0f, host_blink( w ) ) ;
}

/****************************************************************/
/*			The help: a line, and the keys under it				*/
/****************************************************************/
/* A short stroke in the same 854-wide coordinate space as the Options plates. */
static void hint_stroke( Float x, Float y, Float x1, Float y1, Uint32 color )
{
	NLVERTEX00 v[4] ;
	Float dx = x1 - x, dy = y1 - y, scale = 1.0f / _builtin_sqrtf( dx * dx + dy * dy ) ;
	int i ;

	for( i = 0 ; i < 4 ; i ++ ){
		Float k = i & 1 ? scale : -scale ;
		v[i].x = ( i < 2 ? x : x1 ) - OX - k * dy ;
		v[i].y = ( i < 2 ? y : y1 ) + k * dx ;
		v[i].z = 12.3f ;
		v[i].col = color ;
	}
	nlDispStripTrnsl( 4, v ) ;
}

static void hint_icon( Float x, Float y, int shape, Float w )
{
	Float r = 6.0f ;
	Uint32 col = 0xff92daff ;
	if( shape == HINT_CROSS ){
		hint_stroke( x - 5, y - 5, x + 5, y + 5, col ) ;
		hint_stroke( x + 5, y - 5, x - 5, y + 5, col ) ;
	} else if( shape == HINT_TRIANGLE ){
		col = 0xff66ffda ;
		hint_stroke( x - r, y + 5, x, y - r, col ) ;
		hint_stroke( x, y - r, x + r, y + 5, col ) ;
		hint_stroke( x + r, y + 5, x - r, y + 5, col ) ;
	} else if( shape == HINT_CIRCLE || shape == HINT_BUTTON ){
		int i ;
		if( shape == HINT_BUTTON ) r = 8.0f ;
		else col = 0xffff8b89 ;
		for( i = 0 ; i < 16 ; i ++ ){
			int a = i * 4096, b = a + 4096 ;
			hint_stroke( x + r * nlCos( a ), y + r * nlSin( a ), x + r * nlCos( b ), y + r * nlSin( b ), col ) ;
		}
	} else {
		if( shape == HINT_SQUARE ) col = 0xffff9fda ;
		else { r = 7.5f ; col = 0xff98bbde ; }
		hint_stroke( x - w, y - r, x + w, y - r, col ) ;
		hint_stroke( x - w, y + r, x + w, y + r, col ) ;
		hint_stroke( x - w, y - r, x - w, y + r, col ) ;
		hint_stroke( x + w, y - r, x + w, y + r, col ) ;
	}
}

static void host_help_at( Float cx, Float y, const char *line, Uint32 face, int kind )
{
	ActionHint hints[MAX_ACTION_HINTS] ;
	Float key[MAX_ACTION_HINTS], verb[MAX_ACTION_HINTS], width = 0.0f, x, cap ;
	int i, n = host_opt_hints( kind, hints ) ;

	if( line[0] ) host_word( cx, y, face, 0x000000, 1, 12.0f, 372.0f, line ) ;
	cap = n > 3 ? 9.0f : 10.0f ;
	for( i = 0 ; i < n ; i ++ ){
		key[i] = word_w( cap, hints[i].label ) + 10.0f ;
		if( key[i] > ( n > 3 ? 47.0f : 75.0f ) ) key[i] = n > 3 ? 47.0f : 75.0f ;
		if( key[i] < 18.0f ) key[i] = 18.0f ;
		if( hints[i].shape >= HINT_CROSS ) key[i] += 12.0f ;
		verb[i] = word_w( cap, hints[i].verb ) ;
		width += key[i] + 5.0f + verb[i] + 11.0f ;
	}
	x = cx - ( width - 11.0f ) * 0.5f ;
	y += 20.0f ;
	for( i = 0 ; i < n ; i ++ ){
		int shape = hints[i].shape ;
		Float icon = shape >= HINT_CROSS ? 17.0f : 0.0f ;
		hint_icon( x + ( icon ? 7.0f : key[i] * 0.5f ), y, shape, icon ? 5.5f : key[i] * 0.5f - 1.0f ) ;
		host_word( x + ( key[i] + icon ) * 0.5f, y, WHITE, 0, 1, cap, key[i] - ( icon ? icon : 6.0f ), hints[i].label ) ;
		x += key[i] + 5.0f ;
		host_word( x + verb[i] * 0.5f, y, 0xffdeff, 0, 1, cap, verb[i], hints[i].verb ) ;
		x += verb[i] + 11.0f ;
	}
}

/* the Options pages' help, left of the middle */
static void host_help( Float y, const char *line, Uint32 face, int kind )
{
	host_help_at( AT( 307.0f ), y, line, face, kind ) ;
}

/* the keys' line for a row of a page */
static int host_keys( int page, int row, int n )
{
	int kind = OPT_KEYS_OK ;

	if( row < n ){
		if( page >= HOST_PAGE_BIND1 && row < n - 2 ) kind = OPT_KEYS_BIND ;	/* FAMILY and DEFAULT SETTINGS end a player's page */
		else if( host_opt_arrows( page, row ) ) kind = OPT_KEYS_CHANGE ;
	}
	return kind ;
}

/****************************************************************/
/*			The title of a page									*/
/****************************************************************/
static void host_title( int page )
{
	host_word_turn( AT( 198.0f ), 67.0f, 16.0f, 15.0f, host_opt_title( page ) ) ;
	host_word_turn( AT( 205.0f ), 92.0f, 16.0f, 15.0f, page == HOST_PAGE_NETWORK ? "MODE" : "OPTION" ) ;
}

/****************************************************************/
/*			OPTION MODE: six pills, three by two				*/
/****************************************************************/
static const char *pill_name[PILLS] = {
	"GAME OPTION", "CONTROLS", "VIDEO", MUSIC_MENU_TITLE, "COLOR EDIT", "EXIT"
} ;
static const Uint32 pill_hue[PILLS] = { 0x00ffff, 0x4aa8ff, 0xb48cff, 0xff7be0, 0xffc030, 0xff5050 } ;
static const char *pill_help[PILLS] = {
	"CHANGE THE GAME'S OWN SETTINGS AND UNLOCK ALL.", "SET THE KEYS AND PAD INPUTS.", "PICTURE, WINDOW AND SCALING.",
	MUSIC_MENU_HINT, "MAKE AND SAVE FIGHTER COLORS.", "BACK TO THE MENU."
} ;

/* A pill: dim at rest, and the one the cursor is on brighter and larger, its glow breathing between half and full so
   that it is never lost. */
static void host_pill( PLAYER_WORK *w, Float cx, Float cy, Float pw, int sel, Uint32 hue, const char *name )
{
	Float shade = sel ? 1.0f : 0.55f, ph = sel ? 50.0f : 44.0f ;

	if( sel ) pw += 12.0f ;
	host_piece_at( 141, cx, cy, pw, ph, 0.0f, shade, 1.0f ) ;
	host_piece_at( 140, cx, cy, pw, ph, 0.005f, shade, 1.0f ) ;
	if( sel ) host_piece_at( 142, cx, cy, pw, ph, 0.01f, 1.0f, 0.5f + 0.5f * host_blink( w ) ) ;
	host_word( cx, cy, sel ? WHITE : hue, sel ? hue : 0x000000, 2, 19.0f, pw - 40.0f, name ) ;
}

static void host_root_draw( PLAYER_WORK *w )
{
	int i ;

	/* the second row is staggered the other way, as the disc's pills are */
	for( i = 0 ; i < PILLS ; i ++ ){
#ifdef MVC2_PICTURE_43
		host_pill( w, MID + 236.0f * ( i % 2 - 0.5f ) + ( i / 2 & 1 ? -14.0f : 14.0f ), 186.0f + 74.0f * ( i / 2 ), 214.0f, i == Sys->cnt_0, pill_hue[i], pill_name[i] ) ;
#else
		host_pill( w, MID + 248.0f * ( i % 3 - 1 ) + ( i / 3 ? -16.0f : 16.0f ), 226.0f + 92.0f * ( i / 3 ), 214.0f, i == Sys->cnt_0, pill_hue[i], pill_name[i] ) ;
#endif
	}
	host_help( 419.0f, pill_help[Sys->cnt_0 % PILLS], WHITE, OPT_KEYS_OK ) ;
}

/****************************************************************/
/*			The rows of a page									*/
/****************************************************************/
/* Each page's rows sit on a gentle arc, the middle one furthest left as on the disc's own pages: the middle row's heading at
   x, the rows' pitch, how far the first and last are pushed right, and the width of every heading's plate. */
static const struct { Float y, pitch, x, bow, plate ; } layout[3] = {
	{ 0, 0, 0, 0, 0 }, { 255.0f, 36.0f, WIDE( 252.0f, 112.0f ), WIDE( 50.0f, 24.0f ), 163.0f },
	{ 236.0f, 56.0f, WIDE( 275.0f, 112.0f ), WIDE( 26.0f, 20.0f ), 163.0f }
} ;
/* the rainbow of the headings, bright enough for the plates' dark grey: cyan to yellow */
static const Uint32 hue_tbl[7] = { 0x35e0ff, 0x6aa8ff, 0xa88cff, 0xe07cff, 0xff7ac8, 0xff9a6a, 0xffd24a } ;
/* the same, deep enough for the glass panels' pale face */
static const Uint32 glass_hue[8] = { 0x00bcff, 0x2b53b1, 0x6335aa, 0x8823a0, 0xa40d9e, 0xae0074, 0xa30051, 0xa00030 } ;

/* a row's heading: its plate dark at rest and pale under the cursor, the word in the row's colour (white with a thick edge
   on the cursor's row, plain grey when the row is off) */
static void host_heading( PLAYER_WORK *w, Float cx, Float cy, int sel, int off, Uint32 hue, const char *label, Float hw )
{
	Float shade = sel ? 1.0f : 0.5f ;

	host_piece_at( 87, cx, cy, hw, 20.0f, -0.01f, shade, 1.0f ) ;
	host_piece_at( 86, cx, cy, hw, 20.0f, 0.0f, shade, 1.0f ) ;
	if( sel && !off ) host_piece_at( 205, cx, cy, hw * 0.93f, 13.0f, 0.005f, 1.0f, host_blink( w ) * 0.6f ) ;
	if( off ) host_word( cx, cy, 0x9a94a4, 0x000000, 1, 13.0f, hw - 16.0f, label ) ;
	else if( sel ) host_word( cx, cy, WHITE, 0x000000, 3, 13.0f, hw - 16.0f, label ) ;
	else host_word( cx, cy, hue, 0x000000, 2, 13.0f, hw - 16.0f, label ) ;
}

/* the value in its capsule: all its choices with the current one marked, or the value alone, or the meter. k is its
   size; x0 is its left end, or its middle when centered */
static void host_value( PLAYER_WORK *w, int page, int row, int centered, Float k, Float x0, Float cy, int sel, int off, const char *val )
{
	char names[4][24] ;
	int n, cur, i ;
	Float tw[4], x, span, mk, shade = sel ? 1.0f : 0.7f, gap = 14.0f * k ;
	Uint32 on = sel ? WHITE : CYAN_ON ;

	mk = sel ? host_blink( w ) * 0.4f + 0.6f : 1.0f ;
	if( host_opt_meter( page, row ) ){
		int v = 0, seg ;
		Float lit ;

		for( i = 0 ; val[i] >= '0' && val[i] <= '9' ; i ++ ) v = v * 10 + val[i] - '0' ;
		host_capsule( x0, x0 + 356.0f, cy, 26.0f, shade ) ;
		lit = v * 8.0f / 100.0f ;
		for( seg = 0 ; seg < 8 ; seg ++ ){
			Float f = lit - seg ;

			if( f <= 0.0f ) break ;
			if( f > 1.0f ) f = 1.0f ;
			host_piece( 100 + seg, x0 + 36.0f + 31.0f * seg, cy - 7.0f, x0 + 36.0f + 31.0f * seg + 29.0f * f, cy + 7.0f, 0.02f, 1.0f, 1.0f, 1.0f, 1.0f ) ;
		}
		host_word( x0 + 322.0f, cy, sel ? WHITE : 0x00cced, 0x000000, 1, 13.0f, 34.0f, val ) ;
		return ;
	}
	n = host_opt_alts( page, row, names, 4, &cur ) ;
	if( n < 2 ){
		Float w1 = word_w( 14.0f * k, val ) ;
		Float most = centered ? 220.0f : 300.0f ;	/* the middle of the glass */

		if( w1 > most ) w1 = most ;
		if( centered ) x0 -= w1 * 0.5f + 38.0f * k ;
		host_capsule( x0, x0 + w1 + 76.0f * k, cy, 26.0f * k, shade ) ;
		if( !off ) host_piece_at( 117, x0 + 38.0f * k + w1 * 0.5f, cy, w1 + 40.0f * k, 15.0f * k, 0.02f, 1.0f, mk ) ;
		host_word( x0 + 38.0f * k + w1 * 0.5f, cy, off ? GREY_ALT : on, 0x000000, 1, 14.0f * k, most, val ) ;
		return ;
	}
	span = 0.0f ;
	for( i = 0 ; i < n ; i ++ ){
		tw[i] = word_w( 14.0f * k, names[i] ) ;
		span += tw[i] ;
	}
	span += ( n - 1 ) * ( 6.5f * k + 2.0f * gap ) ;
	if( centered ) x0 -= span * 0.5f + 38.0f * k ;
	host_capsule( x0, x0 + span + 76.0f * k, cy, 26.0f * k, shade ) ;
	x = x0 + 38.0f * k ;
	for( i = 0 ; i < n ; i ++ ){
		if( i == cur && !off ) host_piece_at( 117, x + tw[i] * 0.5f, cy, tw[i] + 40.0f * k, 15.0f * k, 0.02f, 1.0f, mk ) ;
		host_word( x + tw[i] * 0.5f, cy, i == cur && !off ? on : GREY_ALT, 0x000000, 1, 14.0f * k, 200.0f, names[i] ) ;
		x += tw[i] ;
		if( i < n - 1 ){
			host_word( x + gap + 3.25f * k, cy, SLASH_COL, 0x000000, 1, 14.0f * k, 20.0f, "/" ) ;
			x += 6.5f * k + 2.0f * gap ;
		}
	}
}

/* the place of a row on a page: the middle of its heading, and the row's colour */
static void host_row_at( int page, int row, int n, Float *x, Float *y, int *hue )
{
	Float mid = ( n - 1 ) * 0.5f, t = mid > 0.0f ? ( row - mid ) / mid : 0.0f ;

	*x = layout[page].x + layout[page].bow * t * t ;
	*y = layout[page].y + layout[page].pitch * ( row - mid ) ;
	*hue = n > 1 ? ( row * 6 + ( n - 1 ) / 2 ) / ( n - 1 ) : 0 ;
}

/* EXIT, one row below the last, in the middle of the picture */
static void host_exit_at( int page, int n, Float *x, Float *y )
{
	Float step = layout[page].pitch + 4.0f ;

	*x = MID ;
	*y = layout[page].y + layout[page].pitch * ( n - 1 ) * 0.5f + ( step > 50.0f ? 50.0f : step ) ;
}

/* a question in a glass window centered on (mx, my): YES and NO (sel 0 or 1), the question over them */
static void host_question_draw( PLAYER_WORK *w, Float mx, Float my, const char *text, int sel )
{
	int i ;
	Float cx ;

	host_glass( mx, my, 351.0f, 157.0f, 1.0f, 1.0f, 1.0f, 0 ) ;
	zbase = 0.7f ;
	host_word( mx - 53.0f, my - 75.0f, 0xffdeff, 0x000000, 1, 12.0f, 110.0f, "CONFIRM" ) ;	/* in the rail's gap */
	host_word( mx, my - 27.0f, YELLOW, 0x000000, 2, 17.0f, 300.0f, text ) ;
	host_capsule( mx - 101.5f, mx + 101.5f, my + 26.0f, 30.0f, 1.0f ) ;
	for( i = 0 ; i < 2 ; i ++ ){
		cx = mx + ( i ? 40.0f : -40.0f ) ;
		if( i == sel ) host_piece_at( 117, cx, my + 26.0f, 60.0f, 15.0f, 0.02f, 1.0f, host_blink( w ) * 0.4f + 0.6f ) ;
		host_word( cx, my + 26.0f, i == sel ? WHITE : GREY_ALT, 0x000000, 1, 14.0f, 60.0f, i ? "NO" : "YES" ) ;
	}
	host_word( mx, my + 26.0f, SLASH_COL, 0x000000, 1, 14.0f, 20.0f, "/" ) ;
	zbase = 0.0f ;
}

/* the code or address: a field of cells in a glass window */
static int host_field_draw( PLAYER_WORK *w )
{
	char text[64], msg[64], one[2] ;
	int cursor, i, len ;
	Float cx ;

	if( !host_opt_field( text, sizeof( text ), &cursor, msg, sizeof( msg ) ) ) return 0 ;
	host_glass( AT( 421.0f ), 267.0f, 440.0f, 177.0f, 1.0f, 1.0f, 1.0f, 0 ) ;
	zbase = 0.7f ;
	host_word( AT( 349.0f ), 186.0f, 0xffdeff, 0x000000, 1, 12.0f, 150.0f, "CODE OR IP:PORT" ) ;	/* in the rail's gap, as PLAYER 1 sits in the key page's */
	host_capsule( AT( 237.0f ), AT( 605.0f ), 255.0f, 36.0f, 1.0f ) ;
	len = strlen( text ) ;
	one[1] = 0 ;
	for( i = 0 ; i < len && i < 18 ; i ++ ){
		one[0] = text[i] ;
		host_word( AT( 276.0f ) + 17.0f * i, 254.0f, 0x00eaff, 0x000000, 1, 15.0f, 16.0f, one ) ;
	}
	i = cursor >= 0 ? cursor : len ;
	if( i > 17 ) i = 17 ;
	cx = AT( 276.0f ) + 17.0f * i ;
	host_piece( 96, cx - 8.0f, 264.5f, cx + 8.0f, 267.5f, 0.03f, 1.0f, 0.9f, 0.0f, host_blink( w ) * 0.5f + 0.5f ) ;
	if( msg[0] ) host_word( AT( 421.0f ), 302.0f, 0xff3050, 0x000000, 1, 12.0f, 400.0f, msg ) ;
	zbase = 0.0f ;
	return 1 ;
}

/* ONLINE MODE: what starts a game in large pills on the left with EXIT under them, the connection's settings in the keys
   page's glass on the right. The code's window takes the place of it all. */
static void host_online_draw( PLAYER_WORK *w )
{
	int i, n = host_opt_rows( HOST_PAGE_NETWORK ), cur = Sys->cnt_0, off ;
	char buf[96] ;
	const char *note, *hint ;

	if( host_opt_capkind() == 2 ){
		host_pill( w, AT( 421.0f ), 146.0f, 360.0f, 1, hue_tbl[2], host_opt_label( HOST_PAGE_NETWORK, 2 ) ) ;
		host_field_draw( w ) ;
		host_help( 419.0f, "", WHITE, OPT_KEYS_FIELD ) ;
		return ;
	}
	for( i = 0 ; i < 4 ; i ++ ){
		int row = i < 3 ? i : n, exit = i == 3 ;

		host_pill( w, WIDE( 240.0f, 162.0f ) + ( i & 1 ? 12.0f : -12.0f ), 170.0f + 60.0f * i, WIDE( 376.0f, 270.0f ), cur == row || ( exit && cur >= n ),
		           exit ? 0xff5050 : host_opt_off( HOST_PAGE_NETWORK, i ) ? 0x8a8f98 : hue_tbl[i],
		           exit ? "EXIT" : host_opt_label( HOST_PAGE_NETWORK, i ) ) ;
	}
	host_glass( WIDE( 633.0f, 472.0f ), 240.0f, WIDE( 364.0f, 316.0f ), 214.0f, 1.0f, 0.75f, 1.0f, 0 ) ;
	zbase = 0.7f ;
	host_word( WIDE( 580.0f, 426.0f ), 138.0f, 0xffcaff, 0x947996, 1, 13.0f, 110.0f, "CONNECTION" ) ;	/* in the rail's gap */
	for( i = 3 ; i < n ; i ++ ){
		Float y = 171.0f + 65.0f * ( i - 3 ) ;
		const char *value = host_opt_value( HOST_PAGE_NETWORK, i, buf, sizeof( buf ) ) ;

		off = host_opt_off( HOST_PAGE_NETWORK, i ) ;
		host_heading( w, WIDE( 633.0f, 472.0f ), y, cur == i, off, hue_tbl[i + 1], host_opt_label( HOST_PAGE_NETWORK, i ), 232.0f ) ;
		if( value ) host_value( w, HOST_PAGE_NETWORK, i, 1, WIDE( 1.12f, 1.0f ), WIDE( 633.0f, 472.0f ), y + 32.0f, cur == i, off, value ) ;
	}
	zbase = 0.0f ;
	hint = cur < n ? host_opt_hint( HOST_PAGE_NETWORK, cur ) : "BACK TO THE MENU." ;
	note = cur < n ? host_opt_note( HOST_PAGE_NETWORK, cur ) : NULL ;
	host_help( 419.0f, note ? note : hint, note ? 0xff9fb0 : WHITE, host_keys( HOST_PAGE_NETWORK, cur, n ) ) ;
}

static void host_rows_draw( PLAYER_WORK *w, int page )
{
	int n = host_opt_rows( page ), i, sel, off, hue ;
	int exit_sel = Sys->cnt_0 >= n ;
	Float x, y, hw, ex, ey ;
	char buf[96] ;
	const char *val, *hint, *note ;

	for( i = 0 ; i < n ; i ++ ){
		sel = i == Sys->cnt_0 ;
		off = host_opt_off( page, i ) ;
		host_row_at( page, i, n, &x, &y, &hue ) ;
#ifdef __linux__
		if( page == HOST_PAGE_SOUND && !i ){
			host_pill( w, MID, y, 310.0f, sel, sel ? 0x3c175a : hue_tbl[2], host_opt_label( page, i ) ) ;
			continue ;
		}
#endif
		val = host_opt_value( page, i, buf, sizeof( buf ) ) ;
		hw = layout[page].plate ;
		{	/* a long label gets a wider plate, grown to the left so the values keep their column */
			Float lw = strlen( host_opt_label( page, i ) ) * 17.0f, pw = lw > hw ? lw : hw ;

			if( pw > WIDE( pw, 190.0f ) ) pw = 190.0f ;	/* 4:3: the picture's edge is near */

			host_heading( w, x - ( pw - hw ) * 0.5f, y, sel, off, hue_tbl[hue % 7], host_opt_label( page, i ), pw ) ;
		}
		if( val ) host_value( w, page, i, 0, 1.0f, x + hw * 0.5f + 9.0f, y, sel, off, val ) ;
	}
	host_exit_at( page, n, &ex, &ey ) ;
	host_exit( w, ex, ey, exit_sel ) ;
	i = Sys->cnt_0 ;
	hint = exit_sel ? "BACK TO THE MENU." : host_opt_hint( page, i ) ;
	note = exit_sel ? NULL : host_opt_note( page, i ) ;
	host_help( 419.0f, note ? note : hint, note ? 0xff9fb0 : WHITE, host_keys( page, i, n ) ) ;
}

/****************************************************************/
/*			CONTROLS: three pills and EXIT						*/
/****************************************************************/

static void host_controls_draw( PLAYER_WORK *w )
{
	int i, n = host_opt_rows( 0 ) ;
	Float t ;
	const char *name ;
	const char *hint ;

	for( i = 0 ; i <= n ; i ++ ){
		name = i < n ? host_opt_label( 0, i ) : "EXIT" ;
		t = ( i - n * 0.5f ) / ( n * 0.5f ) ;	/* on the same gentle arc as the rows of the other pages */
		host_pill( w, MID - 117.0f + 40.0f * t * t, 168.0f + 62.0f * i, 272.0f, i == Sys->cnt_0, hue_tbl[i < n ? i * 2 : 5], name ) ;
	}
	hint = Sys->cnt_0 < n ? host_opt_hint( 0, Sys->cnt_0 ) : "BACK TO THE MENU." ;
	host_help( 419.0f, hint, WHITE, OPT_KEYS_OK ) ;
}

/****************************************************************/
/*			A player's keys: two glass panels					*/
/****************************************************************/
/* a small arrow, as flat strips make it, pointing left (dir -1) or right (1), middle at (cx, cy) in the 854 picture */
static void host_arrow( Float cx, Float cy, int dir, Uint32 col )
{
	NLVERTEX00 v[3] ;
	int i ;

	for( i = 0 ; i < 3 ; i ++ ){
		v[i].z = 12.3f ;
		v[i].col = col ;
	}
	v[0].x = cx - OX + dir * 4.5f ;	v[0].y = cy ;
	v[1].x = cx - OX - dir * 4.5f ;	v[1].y = cy - 7.0f ;
	v[2].x = cx - OX - dir * 4.5f ;	v[2].y = cy + 7.0f ;
	nlDispStripTrnsl( 3, v ) ;
}

/* a field of the key page: the BUTTON CONFIG. blue field (163 to 165, the middle stretched) with its two arrows (166, 168) outside */
static void host_bind_value( PLAYER_WORK *w, Float cx, Float cy, Float cw, int focus, int arrows, int pressing, const char *text )
{
	Float h = 19.0f, e = 9.5f, sh = focus ? 1.0f : 0.7f ;

	host_piece( 164, cx - cw * 0.5f + e, cy - h * 0.5f, cx + cw * 0.5f - e, cy + h * 0.5f, 0.0f, sh, sh, sh, 1.0f ) ;
	host_piece( 163, cx - cw * 0.5f, cy - h * 0.5f, cx - cw * 0.5f + e, cy + h * 0.5f, 0.01f, sh, sh, sh, 1.0f ) ;
	host_piece( 165, cx + cw * 0.5f - e, cy - h * 0.5f, cx + cw * 0.5f, cy + h * 0.5f, 0.01f, sh, sh, sh, 1.0f ) ;
	host_piece( 167, cx - cw * 0.5f + e, cy - h * 0.5f - 0.5f, cx + cw * 0.5f - e, cy + h * 0.5f + 0.5f, 0.02f, sh, sh, sh, 1.0f ) ;
	host_piece( 166, cx - cw * 0.5f - 0.5f, cy - h * 0.5f - 0.5f, cx - cw * 0.5f + e + 0.5f, cy + h * 0.5f + 0.5f, 0.03f, sh, sh, sh, 1.0f ) ;
	host_piece( 168, cx + cw * 0.5f - e - 0.5f, cy - h * 0.5f - 0.5f, cx + cw * 0.5f + 0.5f, cy + h * 0.5f + 0.5f, 0.03f, sh, sh, sh, 1.0f ) ;
	host_arrow( cx - cw * 0.5f - 8.0f, cy, -1, focus ? 0xff3f8cff : 0xff2a4f9a ) ;
	host_arrow( cx + cw * 0.5f + 8.0f, cy, 1, focus ? 0xff3f8cff : 0xff2a4f9a ) ;
	host_word( cx, cy, focus ? WHITE : BIND_IDLE, 0x000000, 1, 13.0f, cw - 16.0f, pressing ? "?" : text ) ;
	( void )arrows ;
	( void )w ;
}

static void host_bind_draw( PLAYER_WORK *w, int page )
{
	int pl = page - HOST_PAGE_BIND1, i, sel, k, at, first, slot, press, n = host_opt_rows( page ), cur = Sys->cnt_0 ;
	int acts = n - 2 ;	/* the actions; FAMILY and DEFAULT SETTINGS follow */
	Float x, y, tr, tg, tb ;
	char buf[96], dev[96] ;
	const char *val, *name ;
	Uint32 face, edge ;

	zbase = 0.7f ;
	tr = pl ? 0.0f : 1.0f ;
	tg = pl ? 1.0f : 0.75f ;
	tb = 1.0f ;
	host_glass( AT( 273.0f ), 282.0f, 300.0f, 282.0f, tr, tg, tb, pl ) ;
	host_glass( AT( 581.0f ), 231.0f, 294.0f, 262.0f, tr, tg, tb, pl ) ;
	sprintf( buf, "PLAYER %d", pl + 1 ) ;
	host_word( AT( 225.0f ), 159.0f, pl ? 0x9ff8ff : 0xffcaff, 0x947996, 1, 14.0f, 120.0f, buf ) ;
	host_word( AT( 542.0f ), 112.0f, pl ? 0x9ff8ff : 0xffcaff, 0x947996, 1, 14.0f, 120.0f, buf ) ;
	slot = host_opt_slot() ;
	press = host_opt_capkind() == 1 ;
	/* twelve actions at a time, the cursor's; past the actions, the last of them */
	first = ( cur < acts ? cur : acts - 1 ) / 12 * 12 ;
	for( i = first ; i < first + 12 && i < acts ; i ++ ){
		sel = i == cur ;
		at = i - first ;
		if( at < 6 ){ x = AT( 212.0f ) ; y = 182.0f + 23.0f * at ; }
		else { x = AT( 523.0f ) ; y = 135.0f + 23.0f * ( at - 6 ) ; }
		name = host_opt_label( page, i ) ;
		face = sel ? 0x00bfff : glass_hue[( at % 6 ) + 1] ;
		edge = sel ? WHITE : EDGE_BIND ;
		host_word( x, y, face, edge, sel ? 2 : 1, 13.0f, 100.0f, name ) ;
		val = host_opt_value( page, i, buf, sizeof( buf ) ) ;
		host_bind_value( w, x + 124.0f, y, 87.0f, sel && slot == 0, sel && slot == 0, sel && slot == 0 && press, val ? val : "-" ) ;
	}
	for( k = 0 ; k < 3 ; k ++ ){
		y = 326.0f + 23.0f * k ;
		sprintf( buf, "PAD %d", k + 1 ) ;
		host_word( AT( 202.0f ), y, ( slot == k + 1 ? 0x00bfff : glass_hue[5 + k] ), EDGE_BIND, 1, 13.0f, 70.0f, buf ) ;
		val = cur < acts ? host_opt_bindslot( page, cur, k + 1, dev, sizeof( dev ) ) : "-" ;
		host_bind_value( w, AT( 329.0f ), y, 104.0f, slot == k + 1 && cur < acts, slot == k + 1 && cur < acts, slot == k + 1 && press, val ) ;
	}
	/* FAMILY, DEFAULT SETTINGS and EXIT */
	sel = cur == acts ;
	host_word( AT( 493.0f ), 275.0f, sel ? 0x00bfff : glass_hue[1], sel ? WHITE : EDGE_BIND, sel ? 2 : 1, 13.0f, 70.0f, host_opt_label( page, acts ) ) ;
	val = host_opt_value( page, acts, buf, sizeof( buf ) ) ;
	host_bind_value( w, AT( 625.0f ), 275.0f, 150.0f, sel, sel, 0, val ? val : "-" ) ;
	sel = cur == acts + 1 ;
	if( sel ) host_piece_at( 205, AT( 582.0f ), 300.0f, 180.0f, 14.0f, 0.0f, 1.0f, host_blink( w ) ) ;
	host_word( AT( 582.0f ), 300.0f, sel ? WHITE : BIND_IDLE, 0x000000, 1, 13.0f, 170.0f, host_opt_label( page, acts + 1 ) ) ;
	host_exit( w, AT( 581.0f ), 328.0f, cur >= n ) ;
	zbase = 0.0f ;
	/* the help */
	if( press ){
		sprintf( buf, "PRESS A KEY OR PLAYER %d'S PAD FOR %s.", pl + 1, host_opt_pressing() ) ;
		host_help( 434.0f, buf, WHITE, OPT_KEYS_CAPTURE ) ;
	} else {
		host_opt_device( page, dev, sizeof( dev ) ) ;
		sprintf( buf, "%s", cur < n ? host_opt_hint( page, cur ) : "BACK TO THE MENU." ) ;
		host_help( 434.0f, buf, WHITE, host_keys( page, cur, n ) ) ;
	}
}

/****************************************************************/
/*			The local mode menu: its help and submenus			*/
/****************************************************************/
#define PINK		0xff9fb0
#define TWO_PADS	"VERSUS MODE REQUIRES TWO CONTROLLERS."

/* The Secret Factor points in a small glass box. Only the settled balance is available for a purchase in the shop. */
static void host_points( Float cx, Float cy )
{
	char buf[16] ;
	int pts = secret_total( &CS_Secret_Work, secret_bank ) ;
	if( pts < 1000 ) sprintf( buf, "%d", pts ) ;
	else sprintf( buf, "%d,%03d", pts / 1000, pts % 1000 ) ;
	host_glass( cx, cy, 132.0f, 92.0f, 1.0f, 1.0f, 1.0f, 0 ) ;
	zbase = 0.7f ;
	host_word( cx, cy - 23.0f, WHITE, 0x000000, 2, 10.0f, 102.0f, "SECRET FACTOR" ) ;
	host_word( cx, cy - 8.0f, WHITE, 0x000000, 2, 10.0f, 102.0f, "POINTS" ) ;
	host_word( cx, cy + 16.0f, YELLOW, 0x000000, 2, 18.0f, 92.0f, buf ) ;
	zbase = 0.0f ;
}

/* the ovals of the main menu whose words the disc doesn't have: its empty one, lettered from its sheets texel for texel
   and colored from left to right as the others are. Dim under a question */
static void host_oval_letters( int dim )
{
	static const struct { int entry ; Uint32 left, right ; const char *line[2] ; } words[] = {
		{ HOME_ARCADE, 0x8cff10, 0x34ff90, { "SINGLE", "PLAYER" } },
		{ HOME_NETWORK, 0xc08cff, 0x7a4cff, { "ONLINE", "MODE" } },
		{ HOME_EXIT_GAME, 0xff6474, 0xff1838, { "EXIT", "GAME" } }
	} ;
	Float x, y ;
	int i, k ;

	for( i = 0 ; i < 3 ; i ++ ){
		host_oval_at( words[i].entry, &x, &y ) ;
		for( k = 0 ; k < 2 ; k ++ ){
			const char *s = words[i].line[k] ;
			disc_type_put( DISC_CAPS, x + option_w.adjust_x - disc_type_width( DISC_CAPS, s ) * 0.5f, y + option_w.adjust_y - 4.0f + 24.0f * k,
			               TZ, 1.0f, words[i].left, words[i].right, dim ? 0.35f : 1.0f, s ) ;
		}
	}
}

/* the center oval's description, as the disc sets its own: the block in the middle, its lines from the same left edge */
static void host_description( Float cy, const char *first, const char *second )
{
	Float scale = 1.115f, x, w = disc_type_width( DISC_TEXT, first ) ;

	if( second && disc_type_width( DISC_TEXT, second ) > w ) w = disc_type_width( DISC_TEXT, second ) ;
	x = MID + option_w.adjust_x - w * scale * 0.5f ;
	cy += option_w.adjust_y + 7.0f ;
	disc_type_put( DISC_TEXT, x, second ? cy - 15.75f : cy, TZ, scale, WHITE, WHITE, 1.0f, first ) ;
	if( second ) disc_type_put( DISC_TEXT, x, cy + 15.75f, TZ, scale, WHITE, WHITE, 1.0f, second ) ;
}

/* A mode's page, the same for the three modes but for the shop, which only SINGLE PLAYER has: the main menu's own ovals
   and cursor, and what the highlighted one is in the center oval. MVC2 ORIGINAL is first and what the cursor starts on. */
static const struct { Uint32 left, right ; const char *line[2], *text[2] ; } choice[3] = {
	{ 0x00d8ff, 0x2a6cff, { "MVC2", "ORIGINAL" }, { "The original game", "and its team rules." } },
	{ 0xffd400, 0xff7a10, { "ULTIMATE", NULL }, { "Rebalanced Gameplay", "and New Characters" } },
	{ 0xff8cf0, 0xe02cff, { "SECRET", "FACTOR" }, { "Spend your points on", "fighters and stages." } }
} ;

static void host_choices_draw( PLAYER_WORK *w, const MenuNav *nav )
{
	int i, k, n = nav_choices( nav->mode ) ;
	const char *title = nav->mode == HOME_ARCADE ? "SINGLE PLAYER" : nav->mode == HOME_VERSUS ? "VERSUS MODE" : "TRAINING MODE" ;

	host_word( MID, 40.0f, YELLOW, 0x000000, 2, 22.0f, 420.0f, title ) ;
	for( i = 0 ; i < n ; i ++ ){
		int sel = i == nav->choice ;
		Float s = 1.2f, x, y, shade = 1.0f ;

		x = MID + 212.0f * ( i - ( n - 1 ) * 0.5f ) ;
		y = n == 3 && i != 1 ? 148.0f : 132.0f ;
		host_plate( 13, x - OX, y, s, s, 0.1f, shade, shade, shade, 1.0f ) ;
		host_plate( 6, x - OX, y, s, s, 0.0f, shade, shade, shade, 1.0f ) ;
		if( !sel ) host_plate( 7, x - OX, y, s, s, -0.02f, shade, shade, shade, 1.0f ) ;
		else host_plate( 17 + w->timer1 / 9 / 7 % 6, x - OX, y, s, s, -0.01f, 1.0f, 1.0f, 1.0f, 1.0f ) ;
		for( k = 0 ; k < 2 && choice[i].line[k] ; k ++ ){
			const char *str = choice[i].line[k] ;
			Float t = 1.15f ;

			disc_type_put( DISC_CAPS, x + option_w.adjust_x - disc_type_width( DISC_CAPS, str ) * 0.5f * t,
			               y + option_w.adjust_y + ( choice[i].line[1] ? -4.5f + 27.0f * k : 9.0f ), TZ, t,
			               choice[i].left, choice[i].right, 1.0f, str ) ;
		}
	}
	host_description( 320.0f, choice[nav->choice].text[0], choice[nav->choice].text[1] ) ;
	if( nav->mode == HOME_ARCADE ) host_points( WIDE( 96.0f, 78.0f ), 412.0f ) ;
}

/* The disc's ovals and title are the root's (dm0c_menu.c). This adds the help, the question and a mode's page. */
static void host_mode_draw( PLAYER_WORK *w )
{
	const MenuNav *nav = host_navigation() ;
	int pads = nav->mode == HOME_VERSUS && !host_two_controllers() ;

	if( nav->page == NAV_ROOT || nav->page == NAV_EXIT ){
		int asking = nav->page == NAV_EXIT ;

		/* the two entries the disc doesn't describe */
		if( !asking && nav->mode == HOME_NETWORK ) host_description( 240.0f, "Play a friend online", "or on this network." ) ;
		if( !asking && nav->mode == HOME_EXIT_GAME ) host_description( 240.0f, "Leave the game and", "return to your desktop." ) ;
		host_oval_letters( asking ) ;
		if( asking ){
			host_question_draw( w, MID, 240.0f, "EXIT THE GAME?", nav->choice ) ;
			host_help_at( MID, 440.0f, "", PINK, OPT_KEYS_ASK ) ;
		} else host_help_at( MID, 440.0f, pads ? TWO_PADS : "", PINK, OPT_KEYS_OK ) ;
		return ;
	}
	host_choices_draw( w, nav ) ;
	host_help_at( MID, 440.0f, pads ? TWO_PADS : "", PINK, OPT_KEYS_OK ) ;
}

/****************************************************************/
/*			The work that draws it all							*/
/****************************************************************/
/* the template of the netplay pages (lobby_kit.c, which keeps the frame for them): the page's title and an empty window, and the
   two fields in it for kit 2; no rows, no text */
static void host_kit_draw( int kit )
{
	host_glass( AT( 421.0f ), 267.0f, 440.0f, 177.0f, 1.0f, 1.0f, 1.0f, 0 ) ;
	if( kit >= 2 ){
		zbase = 0.7f ;
		host_capsule( AT( 237.0f ), AT( 605.0f ), 218.0f, 36.0f, 1.0f ) ;
		host_capsule( AT( 237.0f ), AT( 605.0f ), 298.0f, 30.0f, 1.0f ) ;
		zbase = 0.0f ;
	}
}

/* GAME OPTION's one row of the host's: UNLOCK ALL, on the disc's plate, in the disc's row rhythm */
extern void host_game_row_at( int row, Float *x, Float *y ) ;
extern int host_opt_unlock( void ) ;

static void host_game_row_draw( PLAYER_WORK *w )
{
	static const char *const alt[2] = { "ON", "OFF" } ;
	Float x, y, cx, tw[2], span, mk ;
	int sel = Sys->cnt_0 == 5, on = host_opt_unlock(), i ;

	host_game_row_at( 5, &x, &y ) ;
	mk = sel ? host_blink( w ) * 0.4f + 0.6f : 1.0f ;
	if( sel ) host_piece( 205, x - 55.0f, y - 7.0f, x + 55.0f, y + 7.0f, 0.005f, 0.2f, 0.85f, 1.0f, host_blink( w ) * 0.6f ) ;
	host_word( x, y, sel ? WHITE : 0xc0006a, sel ? 0xc0006a : EDGE_ROW, sel ? 2 : 1, 11.0f, 108.0f, "UNLOCK ALL" ) ;
	tw[0] = word_w( 14.0f, alt[0] ) ;
	tw[1] = word_w( 14.0f, alt[1] ) ;
	span = tw[0] + tw[1] + 6.5f + 28.0f ;
	cx = x + 77.0f ;
	host_capsule( cx, cx + span + 76.0f, y, 26.0f, sel ? 1.0f : 0.7f ) ;
	for( i = 0 ; i < 2 ; i ++ ){
		Float mx = cx + 38.0f + ( i ? tw[0] + 6.5f + 28.0f : 0.0f ) + tw[i] * 0.5f ;
		int cur = ( i == 0 ) == ( on != 0 ) ;

		if( cur ) host_piece_at( 117, mx, y, tw[i] + 40.0f, 15.0f, 0.02f, 1.0f, mk ) ;
		host_word( mx, y, cur ? ( sel ? WHITE : CYAN_ON ) : 0x4a4850, 0x000000, 1, 14.0f, 60.0f, alt[i] ) ;
	}
	host_word( cx + 38.0f + tw[0] + 17.25f, y, SLASH_COL, 0x000000, 1, 14.0f, 20.0f, "/" ) ;
	if( sel ) host_help( 419.0f, "OPEN EVERY FIGHTER AND STAGE. NOT IN ARCADE ORIGINAL.", WHITE, OPT_KEYS_CHANGE ) ;
}

/* Secret Factor uses the captured lettering after the root menu's textures are gone. */
static void secret_line( Float x, Float y, const char *text )
{
	disc_type_put( DISC_TEXT, x + option_w.adjust_x, y + option_w.adjust_y, TZ, 1.0f,
		WHITE, WHITE, 1.0f, text ) ;
}

static void host_secret_menu( void )
{
	int sel = Sys->r_no_4 == 2 ;
	host_word( AT( 210.0f ), 287.0f, sel ? WHITE : 0x74e8ff, 0x2727a8, 2, 13.0f, 110.0f, "RESET" ) ;
	if( sel ){
		int confirm = Sys->r_no_3 == 8 ;
		Float cx = confirm ? AT( 428.0f ) : AT( 500.0f ) ;
		host_word( cx, 318.0f, YELLOW, 0, 2, 15.0f, confirm ? 223.0f : 375.0f,
			confirm ? "Reset Secret Factor?" : "Reset Secret Factor" ) ;
		secret_line( cx - 104.0f, 359.0f, "Relock all purchases and" ) ;
		secret_line( cx - 104.0f, 389.0f, "set your points to zero." ) ;
		if( host_unlock ) host_word( cx, 414.0f, YELLOW, 0, 1, 11.0f, 220.0f, "Unlock All stays on." ) ;
	}
}

static void host_secret_help( PLAYER_WORK *msg )
{
	if( msg->id == SECRET_HELP_FIGHTER ){
		secret_line( AT( 443.0f ), 381.0f, "Unlock this fighter for" ) ;
		secret_line( AT( 443.0f ), 409.0f, "Ultimate mode." ) ;
	} else if( msg->id == SECRET_HELP_COLOR ){
		secret_line( AT( 443.0f ), 381.0f, "Unlock extra colors for" ) ;
		secret_line( AT( 443.0f ), 409.0f, "this fighter." ) ;
	}
}

static void host_secret_fighter( PLAYER_WORK *w )
{
	int id = w->sub_type ;
	const FighterDef *f = host_fighter_def( id ) ;
	Float cx = MID + 186.0f * ( w->id - 1 ), cy = 173.0f ;
	if( !f ) return ;
	if( w->type == SECRET_COLLECTION_DRAW ){
		Float unit = PERSP / -w->pos.z ;
		if( f->art->icon ) f->art->icon( id, MID + unit * w->pos.x + option_w.adjust_x,
				240.0f - unit * w->pos.y + option_w.adjust_y, -w->pos.z, 1.5f * unit * w->scale.x ) ;
		if( !w->routine_0 ) return ;
		cx = AT( 576.0f ) ;
		cy = vms_work.stage_ex_cnt ? 128.0f : 203.0f ;
		host_word( cx, cy + 82.0f, WHITE, 0x3030b8, 1, 10.0f, 118.0f, "ULTIMATE" ) ;
	}
	if( f->art->icon ) f->art->icon( id, cx - 34.0f + option_w.adjust_x, cy + option_w.adjust_y, 12.85f, 38.0f ) ;
	host_word( cx, cy + 30.0f, YELLOW, 0x3030b8, 2, 16.0f, 122.0f, f->name ) ;
}

void host_page_draw( PLAYER_WORK *w )
{
	int page = w->sub_type, kit ;

	if( w->type == SECRET_MENU_DRAW ){
		host_secret_menu() ;
		return ;
	}
	if( w->type == SECRET_SHOP_DRAW || w->type == SECRET_COLLECTION_DRAW ){
		host_secret_fighter( w ) ;
		return ;
	}
	if( w->type == SECRET_HELP_DRAW ){
		host_secret_help( ( PLAYER_WORK * )w->work2 ) ;
		return ;
	}
	if( w->type == 2 ){
		host_mode_draw( w ) ;
		return ;
	}
	if( w->type == 3 ){
		host_game_row_draw( w ) ;
		return ;
	}
	if( w->type != 0 && ( kit = host_kit_mode() ) != 0 ){
		host_title( page ) ;
		host_kit_draw( kit ) ;
		return ;
	}
	if( w->type == 0 ) host_root_draw( w ) ;
	else {
#ifdef __linux__
		if( page == HOST_PAGE_SOUND && Sys->r_no_5 == MUSIC_BROWSE ){
			host_word_turn( AT( 198.0f ), 67.0f, 16.0f, 15.0f, "CUSTOMIZE" ) ;
			host_word_turn( AT( 205.0f ), 92.0f, 16.0f, 15.0f, "MUSIC" ) ;
			host_glass( MID, 252.0f, WIDE( 796.0f, 620.0f ), 231.0f, 1.0f, 0.86f, 1.0f, 0 ) ;
			host_music_draw( Sys->r_no_6, Sys->r_no_7, option_w.adjust_x, option_w.adjust_y ) ;
			host_help( 419.0f, "", WHITE, OPT_KEYS_MUSIC ) ;
			return ;
		}
#endif
		if( page >= HOST_PAGE_BIND1 ) host_bind_draw( w, page ) ;	/* the stock BUTTON CONFIG. title is drawn by the headline */
		else {
			host_title( page ) ;
			if( page == 0 ) host_controls_draw( w ) ;
			else if( page == HOST_PAGE_NETWORK ) host_online_draw( w ) ;
			else host_rows_draw( w, page ) ;
		}
	}
}

void host_page_move( PLAYER_WORK *w )
{
	/* A sold card stays hidden until the shop is rebuilt. */
	if( w->type == SECRET_SHOP_DRAW ) return ;
	if( w->type == SECRET_COLLECTION_DRAW ){
		extern void dm0f_page1_icon_zoom( PLAYER_WORK *w ) ;
		dm0f_page1_icon_zoom( w ) ;
		return ;
	}
	w->disp_flag = 1 ;
	w->timer1 += 9 ;
	if( w->timer1 >= 360 ) w->timer1 = 0 ;
}

PLAYER_WORK *host_draw_set( int type, int page )
{
	PLAYER_WORK *w ;

	if( ( w = work_get( 0, CHAIN_FRONT, LIST_TOP ) ) ){
		w->disp_flag = 1 ;
		w->jmp_addr = host_page_move ;
		w->type = type ;
		w->sub_type = page ;
		w->timer1 = 0 ;
		w->scale.x = w->scale.y = w->scale.z = 1.0f ;
	}
	return w ;
}

/* the host's row of GAME OPTION */
void host_game_draw_set( void )
{
	host_draw_set( 3, 0 ) ;
}

/* the menu's pills: in place of option_menu_set's four */
void host_menu_set( void )
{
	host_draw_set( 0, 0 ) ;
}

/* the headline of a page: the menu's own oval and bands; the title is drawn here, except on a player's page, which has the
   stock BUTTON CONFIG. one */
void host_header_set( int stock )
{
	PLAYER_WORK *w ;

	if( stock ){
		headline_set( 2 ) ;
		headline_sub_set( 2 ) ;
		return ;
	}
	w = headline_set( 1 ) ;
	if( w ) w->sub_type = 3 ;	/* this piece, the title of OPTION MODE, has none to show and frees itself */
	headline_sub_set( 1 ) ;
}
#endif
