/*
 * options_host.h  The port's options inside the game's OPTION MODE (options_host.c): CONTROLS, VIDEO and SOUND as rows,
 * and the NETWORK page that the main menu opens. The game side (src/dc/dm0c_host.c) draws them with its own plates and font and asks for them with
 * these functions; it holds only the cursor. No SDL here, so src/ can declare them. A change is queued and made in the
 * main loop (options_apply), never in the game's frame.
 */

#ifndef OPTIONS_HOST_H
#define OPTIONS_HOST_H

/* the pages: the first three are OPTION MODE's pills after GAME OPTION, then the main menu's NETWORK, and CONTROLS'
   players' keys (port_menu.h counts them for the game) */
enum { OPT_CONTROLS, OPT_VIDEO, OPT_SOUND, OPT_NETWORK, OPT_BIND1, OPT_BIND2, OPT_PAGES };

/* what host_opt_press gives back: the sound to make (the game's na_req, 0 for none) in the low byte, and where to go */
enum { OPT_GO_KEY = 0x100,      /* the game's own BUTTON CONFIG. */
       OPT_GO_PAGE = 0x200 };   /* a page of these, its number in bits 16 to 23 */

void host_opt_mode(void);                                     /* the game, each frame OPTION MODE runs: Enter and Escape are its confirm and cancel */
int host_opt_on(void);                                       /* 1 when the pages can be used (no netplay game running) */
const char* host_opt_title(int page);
int host_opt_rows(int page);
const char* host_opt_label(int page, int row);
const char* host_opt_value(int page, int row, char* buf, int size);   /* NULL: no value on this row */
int host_opt_arrows(int page, int row);                      /* 1: left and right change the value */
int host_opt_off(int page, int row);                         /* 1: it can't be chosen now */
const char* host_opt_hint(int page, int row);                /* a line or two under the page, split by \n; may be "" */
int host_opt_press(int page, int row, int way);              /* -1 left, 1 right, 0 enter: see above */
void host_opt_cursor(int page, int row);                     /* the game's cursor, for the keys the host reads (Delete) */
int host_opt_capture(void);                                  /* 1 when the host reads the keys and pads (a key to bind, a
                                                           code, a question): the game does nothing with its own */
/* what the look needs (src/dc/dm0c_host_draw.c): */
int host_opt_alts(int page, int row, char names[][24], int max, int* cur);   /* the choices a row shows all of; 0 when it shows its value alone */
int host_opt_meter(int page, int row);                       /* 1 for a meter (VOLUME): its value is 0 to 100 */
const char* host_opt_note(int page, int row);                /* why a row is off, what was refused; NULL for none */
int host_opt_slot(void);                                     /* a player's page: 0 the keys' slot, 1 to 3 the pad's */
const char* host_opt_bindslot(int page, int row, int slot, char* buf, int size);
int host_opt_capkind(void);                                  /* 0 none, 1 a key or button being read, 2 the code field */
const char* host_opt_pressing(void);                         /* the action being read */
int host_opt_field(char* text, int size, int* cursor, char* msg, int msize);
const char* host_opt_device(int page, char* buf, int size);
void host_opt_exit_game(void);                               /* the main menu's EXIT GAME, answered YES: queues the quit */
int host_opt_unlock(void);                                   /* GAME OPTION's UNLOCK ALL: 1 when on */
void host_opt_unlock_toggle(void);                           /* ...turned over, and in force at once */

#endif
