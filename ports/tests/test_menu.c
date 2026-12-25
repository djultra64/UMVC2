/* Exercise local mode navigation without starting a game or opening a device. */
#include "player.h"
#include "naomi_host.h"
#include "port_menu.h"

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

static int root_navigation(void) {
    const int modes[2][4] = {
        { HOME_ARCADE, HOME_VERSUS, HOME_NETWORK, HOME_TRAINING },
        { HOME_SCORE, HOME_RECORDS, HOME_OPTION, HOME_EXIT_GAME }
    };
    const int centers[] = { -100, 0, 100 };
    const int reversed[] = { 100, 0, -100 };
    const int extremes[] = { -2147483647 - 1, 2147483647 };
    MenuNav nav;
    int row, column;

    CHECK(nav_entry(-1, 0) == -1 && nav_entry(2, 0) == -1);
    CHECK(nav_entry(0, -1) == -1 && nav_entry(0, 4) == -1 && nav_entry(1, 4) == -1);
    CHECK(nav_nearest(0, NULL, 0) == -1);
    CHECK(nav_nearest(0, NULL, -1) == -1);
    CHECK(nav_nearest(-500, centers, 3) == 0);
    CHECK(nav_nearest(-50, centers, 3) == 0);
    CHECK(nav_nearest(50, centers, 3) == 1);
    CHECK(nav_nearest(51, centers, 3) == 2);
    CHECK(nav_nearest(50, reversed, 3) == 1);
    CHECK(nav_nearest(-50, reversed, 3) == 2);
    CHECK(nav_nearest(extremes[1], extremes, 2) == 1);
    CHECK(nav_nearest(extremes[0], extremes, 2) == 0);
    CHECK(nav_nearest(0, extremes, 1) == 0);

    for (row = 0; row < 2; ++row) {
        for (column = 0; column < 4; ++column) {
            int mode = modes[row][column];
            CHECK(nav_entry(row, column) == mode);
            nav_init(&nav, mode);
            if (mode == HOME_EXIT_GAME) {   /* never a place to come back to: the menu starts on ARCADE */
                CHECK(nav.mode == HOME_ARCADE);
                nav.mode = mode;
            }
            CHECK(nav.mode == mode && nav.page == NAV_ROOT && nav.choice == 0);
            CHECK(nav.target == -1 && nav.rules == RULE_ORIGINAL);
            CHECK(nav_step(&nav, -1, 0) == NAV_STAY && nav.mode == mode);
            CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_TITLE);
            CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED);
            CHECK(nav.mode == modes[row][(column + 3) % 4]);
            CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED);
            CHECK(nav.mode == mode);
            CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED);
            CHECK(nav.mode == modes[row][(column + 1) % 4]);
            CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED);
            CHECK(nav.mode == mode);
            CHECK(nav_step(&nav, NAV_UP, 0) == NAV_CHANGED);
            CHECK(nav.mode == modes[1 - row][column]);
            CHECK(nav_step(&nav, NAV_DOWN, 0) == NAV_CHANGED);
            CHECK(nav.mode == mode);
            CHECK(nav_step(&nav, NAV_DOWN, 0) == NAV_CHANGED);
            CHECK(nav.mode == modes[1 - row][column]);
            CHECK(nav_step(&nav, NAV_UP, 0) == NAV_CHANGED);
            CHECK(nav.mode == mode && nav.page == NAV_ROOT && nav.choice == 0);
            if (mode == HOME_NETWORK || (row == 1 && mode != HOME_EXIT_GAME)) {
                CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_OPEN);
                CHECK(nav.mode == mode && nav.page == NAV_ROOT && nav.choice == 0);
                CHECK(nav.target == mode && nav.rules == RULE_ORIGINAL);
            }
        }
    }
    /* four steps in a row come back around, either way */
    nav_init(&nav, HOME_ARCADE);
    for (column = 0; column < 4; ++column)
        CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED);
    CHECK(nav.mode == HOME_ARCADE);
    nav_init(&nav, HOME_SCORE);
    for (column = 0; column < 4; ++column)
        CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED);
    CHECK(nav.mode == HOME_SCORE);

    nav_init(&nav, HOME_CARD);
    CHECK(nav.mode == HOME_ARCADE && nav.page == NAV_ROOT && nav.choice == 0);
    nav_init(&nav, HOME_NETWORK);   /* back from the network page: the cursor is on NETWORK */
    CHECK(nav.mode == HOME_NETWORK && nav.page == NAV_ROOT && nav.choice == 0 && nav.target == -1);
    nav_init(&nav, -1);
    CHECK(nav.mode == HOME_ARCADE && nav.page == NAV_ROOT && nav.choice == 0);
    return 0;
}

static int exit_navigation(void) {
    MenuNav nav;
    int action;

    nav_init(&nav, HOME_OPTION);
    CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED && nav.mode == HOME_EXIT_GAME);
    CHECK(nav_step(&nav, NAV_UP, 0) == NAV_CHANGED && nav.mode == HOME_TRAINING);
    CHECK(nav_step(&nav, NAV_DOWN, 0) == NAV_CHANGED && nav.mode == HOME_EXIT_GAME);
    /* the question starts on NO, even without two controllers */
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_CHANGED);
    CHECK(nav.mode == HOME_EXIT_GAME && nav.page == NAV_EXIT && nav.choice == 1);
    CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_STAY && nav.choice == 1);
    CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED && nav.choice == 0);
    CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_STAY && nav.choice == 0);
    CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED && nav.choice == 1);
    CHECK(nav_step(&nav, NAV_UP, 0) == NAV_CHANGED && nav.choice == 0);
    CHECK(nav_step(&nav, NAV_DOWN, 0) == NAV_CHANGED && nav.choice == 1);
    /* the cursor stays put under the question */
    for (action = NAV_LEFT; action <= NAV_DOWN; ++action) {
        nav_step(&nav, action, 0);
        CHECK(nav.mode == HOME_EXIT_GAME && nav.page == NAV_EXIT);
    }
    /* Back cancels, from either choice */
    nav.choice = 0;
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_CHANGED);
    CHECK(nav.mode == HOME_EXIT_GAME && nav.page == NAV_ROOT && nav.choice == 0);
    /* NO goes back to the menu */
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_CHANGED && nav.page == NAV_EXIT && nav.choice == 1);
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_CHANGED);
    CHECK(nav.mode == HOME_EXIT_GAME && nav.page == NAV_ROOT && nav.choice == 0);
    /* YES leaves the game */
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_CHANGED);
    CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED && nav.choice == 0);
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_QUIT);
    return 0;
}

static int pill_navigation(void) {
    /* GAME OPTION CONTROLS VIDEO / SOUND COLOR EDIT EXIT */
    const int right[6] = { 1, 2, 0, 4, 5, 3 };
    const int left[6] = { 2, 0, 1, 5, 3, 4 };
    int pill, again;

    CHECK(HOST_OPTION_PILLS == 6 && HOST_OPTION_COLUMNS == 3);
    for (pill = 0; pill < 6; ++pill) {
        CHECK(nav_pill(pill, NAV_RIGHT) == right[pill]);
        CHECK(nav_pill(pill, NAV_LEFT) == left[pill]);
        CHECK(nav_pill(pill, NAV_DOWN) == (pill + 3) % 6);     /* the other row, the same column */
        CHECK(nav_pill(pill, NAV_UP) == (pill + 3) % 6);
        CHECK(nav_pill(pill, NAV_ACCEPT) == pill && nav_pill(pill, NAV_BACK) == pill && nav_pill(pill, -1) == pill);
        again = nav_pill(nav_pill(nav_pill(pill, NAV_RIGHT), NAV_RIGHT), NAV_RIGHT);
        CHECK(again == pill);    /* three steps come around */
        again = nav_pill(nav_pill(pill, NAV_DOWN), NAV_DOWN);
        CHECK(again == pill);
    }
    CHECK(nav_pill(-1, NAV_RIGHT) == -1 && nav_pill(6, NAV_LEFT) == 6);
    CHECK(nav_pill(0, NAV_DOWN) == 3 && nav_pill(4, NAV_UP) == 1 && nav_pill(5, NAV_LEFT) == 4);
    return 0;
}

static int secret_navigation(void) {
    MenuNav nav;

    nav_init(&nav, HOME_ARCADE);
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_CHANGED && nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL);
    CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED && nav.choice == CHOICE_SECRET);
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_OPEN);
    CHECK(nav.mode == HOME_ARCADE && nav.page == NAV_RULES && nav.choice == CHOICE_SECRET);
    CHECK(nav.target == HOME_SECRET && nav.rules == RULE_ORIGINAL);

    nav_init(&nav, HOME_SECRET);
    CHECK(nav.mode == HOME_ARCADE && nav.page == NAV_RULES && nav.choice == CHOICE_SECRET);
    CHECK(nav.target == -1 && nav.rules == RULE_ORIGINAL);
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_CHANGED);
    CHECK(nav.mode == HOME_ARCADE && nav.page == NAV_ROOT && nav.choice == 0);
    return 0;
}

/* the three modes' pages are the same but for the shop */
static int rule_navigation(int mode) {
    MenuNav nav;
    int count = nav_choices(mode), action, i;

    CHECK(count == (mode == HOME_ARCADE ? 3 : 2));
    nav_init(&nav, mode);
    if (mode == HOME_VERSUS) {
        CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_NEED_PADS);
        CHECK(nav.page == NAV_ROOT && nav.choice == 0 && nav.target == -1);
    }
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_CHANGED);
    CHECK(nav.mode == mode && nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL);
    if (mode == HOME_VERSUS) {
        CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_NEED_PADS);
        CHECK(nav.page == NAV_RULES && nav.choice == 0 && nav.target == -1);
    }
    /* right and down go on, left and up go back, and both come around */
    for (action = NAV_LEFT; action <= NAV_DOWN; ++action) {
        int way = action == NAV_RIGHT || action == NAV_DOWN ? 1 : count - 1;
        for (i = 1; i <= count; ++i) {
            CHECK(nav_step(&nav, action, 0) == NAV_CHANGED && nav.choice == i * way % count);
            CHECK(nav.mode == mode && nav.page == NAV_RULES);
        }
    }
    /* ORIGINAL is where the page starts, and opens the mode on the original rules */
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_OPEN);
    CHECK(nav.mode == mode && nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL);
    CHECK(nav.target == mode && nav.rules == RULE_ORIGINAL);
    /* ULTIMATE opens the same mode on its rules, as many times as it is asked */
    CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED && nav.choice == CHOICE_ULTIMATE);
    CHECK(nav.rules == RULE_ORIGINAL);      /* looking at it chooses nothing */
    if (mode == HOME_VERSUS) {
        CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_NEED_PADS);
        CHECK(nav.page == NAV_RULES && nav.choice == CHOICE_ULTIMATE && nav.rules == RULE_ORIGINAL);
    }
    for (i = 0; i < 2; ++i) {
        nav.target = -1;
        CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_OPEN);
        CHECK(nav.mode == mode && nav.page == NAV_RULES && nav.choice == CHOICE_ULTIMATE);
        CHECK(nav.target == mode && nav.rules == RULE_ULTIMATE);
    }
    /* back leaves the page, forgets the choice and shows the mode again */
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_CHANGED);
    CHECK(nav.mode == mode && nav.page == NAV_ROOT && nav.choice == 0 && nav.rules == RULE_ORIGINAL);
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_CHANGED);
    CHECK(nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL && nav.rules == RULE_ORIGINAL);
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_OPEN && nav.rules == RULE_ORIGINAL);    /* not the last game's rules */
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_CHANGED);
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_TITLE);
    /* a new menu is on ORIGINAL again, whatever the last game used */
    nav_init(&nav, mode);
    CHECK(nav.rules == RULE_ORIGINAL && nav.page == NAV_ROOT);
    CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_CHANGED && nav.choice == CHOICE_ORIGINAL);
    /* backing out of team selection: the page, on the rule set that was left */
    nav_return(&nav, RULE_ULTIMATE);
    CHECK(nav.mode == mode && nav.page == NAV_RULES && nav.choice == CHOICE_ULTIMATE);
    CHECK(nav.rules == RULE_ORIGINAL && nav.target == -1);
    nav_return(&nav, RULE_ORIGINAL);
    CHECK(nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL);
    nav_return(&nav, RULE_JWONG);       /* no menu entry: the default */
    CHECK(nav.page == NAV_RULES && nav.choice == CHOICE_ORIGINAL);
    nav_return(&nav, RULE_ULTIMATE);
    CHECK(nav_step(&nav, NAV_BACK, 0) == NAV_CHANGED);
    CHECK(nav.mode == mode && nav.page == NAV_ROOT && nav.choice == 0);
    return 0;
}

/* only the three modes with a page can start Ultimate: nothing else opens with it */
static int other_modes_original(void) {
    static const int modes[] = { HOME_NETWORK, HOME_SCORE, HOME_RECORDS, HOME_OPTION };
    MenuNav nav;
    int i;

    for (i = 0; i < 4; ++i) {
        nav_init(&nav, modes[i]);
        CHECK(nav_step(&nav, NAV_ACCEPT, 1) == NAV_OPEN);
        CHECK(nav.page == NAV_ROOT && nav.target == modes[i] && nav.rules == RULE_ORIGINAL);
    }
    nav_init(&nav, HOME_ARCADE);
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_CHANGED && nav.page == NAV_RULES);
    CHECK(nav_step(&nav, NAV_LEFT, 0) == NAV_CHANGED && nav.choice == CHOICE_SECRET);
    CHECK(nav_step(&nav, NAV_ACCEPT, 0) == NAV_OPEN && nav.target == HOME_SECRET && nav.rules == RULE_ORIGINAL);
    /* SECRET FACTOR comes after ULTIMATE: right from it wraps to ORIGINAL, never past the page */
    CHECK(nav_step(&nav, NAV_RIGHT, 0) == NAV_CHANGED && nav.choice == CHOICE_ORIGINAL);
    return 0;
}

int main(void) {
    return root_navigation() || exit_navigation() || pill_navigation() || secret_navigation() ||
           rule_navigation(HOME_ARCADE) || rule_navigation(HOME_VERSUS) ||
           rule_navigation(HOME_TRAINING) || other_modes_original();
}
