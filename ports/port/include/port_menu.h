/* Local mode selection, kept outside the simulation and saved profile. */
#ifndef PORT_MENU_H
#define PORT_MENU_H

#include "port_session.h"

/* The main menu's two rows of four have one entry the disc has no mode for. It is only a place on the menu: it never
   becomes Sys->home_mode. */
enum { HOME_EXIT_GAME = 9 };
/* The picture's middle, and where the game's own 640 starts in it: 16:9, or the original 4:3 (cmake -DMVC2_PICTURE_43=ON) */
#ifdef MVC2_PICTURE_43
#define PICTURE_MID 320.0f
#define PICTURE_X0 0.0f
#else
#define PICTURE_MID 427.0f
#define PICTURE_X0 107.0f
#endif
/* OPTION MODE's pills, three columns by two rows (4:3: two by three): GAME OPTION, CONTROLS, VIDEO / SOUND, COLOR EDIT, EXIT */
#ifdef MVC2_PICTURE_43
enum { HOST_OPTION_PILLS = 6, HOST_OPTION_COLUMNS = 2 };
#else
enum { HOST_OPTION_PILLS = 6, HOST_OPTION_COLUMNS = 3 };
#endif
/* the game's OPTION state (Sys->r_no_4) of the host's first page, then of each page after it: OPT_CONTROLS, VIDEO,
   SOUND, NETWORK and the two players' keys (options_host.h), and then COLOR EDIT's */
enum { HOST_PAGE_FIRST = 5, HOST_PAGE_SOUND = 2, HOST_PAGE_NETWORK = 3, HOST_PAGE_BIND1 = 4, HOST_COLOR_PAGE = 11 };
enum { NAV_ROOT, NAV_RULES, NAV_EXIT };   /* NAV_RULES: a mode's own page. NAV_EXIT: EXIT THE GAME? over the root */
/* The choices of a mode's page. Only HOME_ARCADE's has the shop. */
enum { CHOICE_ORIGINAL, CHOICE_ULTIMATE, CHOICE_SECRET };
enum { NAV_LEFT, NAV_RIGHT, NAV_UP, NAV_DOWN, NAV_ACCEPT, NAV_BACK };
enum { NAV_STAY, NAV_CHANGED, NAV_OPEN, NAV_TITLE, NAV_NEED_PADS, NAV_QUIT };

typedef struct {
    int mode;       /* highlighted HOME_* root entry, or HOME_EXIT_GAME */
    int page;
    int choice;     /* CHOICE_* from left to right; on NAV_EXIT 0 YES, 1 NO */
    int target;     /* HOME_* destination on NAV_OPEN; HOME_NETWORK opens the network page */
    int rules;      /* RULE_* destination on NAV_OPEN: RULE_ULTIMATE only from Arcade, Versus and Training. Original otherwise */
} MenuNav;

/* Return HOME_* at the given row and column, or -1. Columns increase rightward. */
int nav_entry(int row, int column);
int nav_nearest(int x, const int *centers, int count);
int nav_choices(int mode);      /* how many choices the mode's page has */
void nav_init(MenuNav *nav, int returning_from);
int nav_step(MenuNav *nav, int action, int two_pads);
/* The mode's page with the cursor on `rules`' choice, for the way back from team selection. Original is the fallback. */
void nav_return(MenuNav *nav, int rules);
/* The pill OPTION MODE's cursor goes to from `pill` for NAV_LEFT/RIGHT/UP/DOWN: left and right turn within the row, up
   and down change the row in the same column, both wrapping. Anything else keeps the pill. */
int nav_pill(int pill, int action);

/* Integration with the local Dreamcast menu. */
const MenuNav *host_navigation(void);
int host_two_controllers(void);
unsigned host_vote_pads(void);
void host_return_rules(void);
void host_menu_return_rules(int rules);   /* the menu's next opening: the mode's page, on that rule set */
void host_navigation_set(void);
void host_navigation_move(int action);

#endif
