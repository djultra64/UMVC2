#ifndef TRAINING_MENU_H
#define TRAINING_MENU_H

/* The Training Menu's models, and what is added to them (game/training_menu.c).
   On the disc they are in the training stage's file: the fight may be on any other, so the menu has its own copy of it. */
#define TRAINING_STAGE_FILE 11      /* the training stage */
#define TRAINING_TEX 0xf00          /* the menu's common textures: the file's, then the added lettering's */
#define TRAINING_MODELS 83          /* the file's models; then: */
#define TRAINING_PAGE TRAINING_MODELS               /* the first page, with STAGE CHANGE and TRAINING TOOLS */
#define TRAINING_STAGE_PAGE (TRAINING_MODELS + 1)   /* the stage's */
#define TRAINING_NAMES (TRAINING_MODELS + 2)        /* and the stages' names, in their order */

/* The pages laid out for 16:9, in pixels of the 854 by 480 picture. src/dc/pause_*.c puts the cursor on the same places. */
#ifdef MVC2_PICTURE_43  /* the original 4:3: the same rows, the two columns closer together */
#define TRAINING_MID 320
#define TRAINING_WIDE( wide, narrow ) ( narrow )
#else
#define TRAINING_MID 427
#define TRAINING_WIDE( wide, narrow ) ( wide )
#endif
#define TRAINING_GRID_X( n ) ( ( n ) == 6 ? TRAINING_MID : ( n ) < 3 ? TRAINING_WIDE( 250, 164 ) : TRAINING_WIDE( 604, 476 ) )   /* the first page: three lines, two columns, EXIT */
#define TRAINING_GRID_Y( n ) ( ( n ) == 6 ? 400 : 180 + ( n ) % 3 * 69 )
#define TRAINING_GRID_W TRAINING_WIDE( 326, 296 )
#define TRAINING_LIST_Y( n ) ( ( n ) == 3 ? 400 : 178 + ( n ) * 66 )        /* DUMMY SELECT and STAGE SELECT */
#define TRAINING_LIST_W 300
#define TRAINING_EXIT_W 238
#define TRAINING_LABEL_X ( TRAINING_MID - 152 )        /* the settings: every label in one column and every value in another */
#define TRAINING_LABEL_W 240
#define TRAINING_VALUE_X ( TRAINING_MID + 124 )
#define TRAINING_VALUE_W 295
#define TRAINING_OPTION_Y( n ) ( ( n ) == 7 ? 410 : ( n ) == 6 ? 370 : 162 + ( n ) * 34 )
#define TRAINING_DUMMY_Y( n ) ( ( n ) == 5 ? 410 : ( n ) == 4 ? 355 : 172 + ( n ) * 43 )
/* a place in the menu's units at depth z */
#define TRAINING_UX( px, z ) ( ( ( px ) - TRAINING_MID ) * ( z ) / 320.0f )
#define TRAINING_UY( py, z ) ( ( 240 - ( py ) ) * ( z ) / 320.0f )

/* Where the file's models are to be read. */
void *host_training_room(void);
/* The file is there, its pointers native and its textures loaded (pixels: their data): adds the models. Returns the table
   of them all, or NULL when the file is not the one expected; textures(no, w, h, pixels) loads one. */
int **host_training_make(int **models, int count, const void *pixels, int names, const char *(*name)(int),
                         void (*textures)(int no, int w, int h, void *pixels));

#endif
