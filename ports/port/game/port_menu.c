/* Navigation for the local mode menu. */
#include "player.h"
#include "port_menu.h"

enum { ROW_COUNT = 2, COLUMN_COUNT = 4 };

static const int entries[ROW_COUNT][COLUMN_COUNT] = {
    { HOME_ARCADE, HOME_VERSUS, HOME_NETWORK, HOME_TRAINING },
    { HOME_SCORE, HOME_RECORDS, HOME_OPTION, HOME_EXIT_GAME }
};

/* Both rows use the same centers, so vertical movement preserves the column. */
static const int centers[COLUMN_COUNT] = { -3, -1, 1, 3 };

int nav_entry(int row, int column) {
    if (row < 0 || row >= ROW_COUNT || column < 0 || column >= COLUMN_COUNT)
        return -1;
    return entries[row][column];
}

int nav_nearest(int x, const int *centers, int count) {
    int nearest = -1;
    long long best_distance = 0;
    int i;
    for (i = 0; i < count; ++i) {
        long long distance = (long long)x - centers[i];
        if (distance < 0)
            distance = -distance;
        if (nearest < 0 || distance < best_distance ||
            (distance == best_distance && centers[i] < centers[nearest])) {
            nearest = i;
            best_distance = distance;
        }
    }
    return nearest;
}

int nav_choices(int mode) {
    return mode == HOME_ARCADE ? 3 : 2;
}

void nav_init(MenuNav *nav, int returning_from) {
    *nav = (MenuNav){ .mode = HOME_ARCADE, .page = NAV_ROOT,
                      .target = -1, .rules = RULE_ORIGINAL };
    switch (returning_from) {
    case HOME_SECRET:
        nav->page = NAV_RULES;
        nav->choice = CHOICE_SECRET;
        break;
    case HOME_VERSUS:
    case HOME_TRAINING:
    case HOME_NETWORK:
    case HOME_SCORE:
    case HOME_RECORDS:
    case HOME_OPTION:
        nav->mode = returning_from;
        break;
    }
}

/* Backing out of team selection: the mode's own page again, on the rule set that was chosen. */
void nav_return(MenuNav *nav, int rules) {
    nav->page = NAV_RULES;
    nav->choice = rules == RULE_ULTIMATE ? CHOICE_ULTIMATE : CHOICE_ORIGINAL;
    nav->target = -1;
    nav->rules = RULE_ORIGINAL;
}

static int move_root(MenuNav *nav, int action) {
    int row, column;
    for (row = 0; row < ROW_COUNT; ++row) {
        for (column = 0; column < COLUMN_COUNT; ++column) {
            if (nav_entry(row, column) != nav->mode)
                continue;
            if (action == NAV_UP || action == NAV_DOWN) {
                row = 1 - row;
                column = nav_nearest(centers[column], centers, COLUMN_COUNT);
            } else {
                int offset = action == NAV_RIGHT ? 1 : -1;
                column = (column + offset + COLUMN_COUNT) % COLUMN_COUNT;
            }
            nav->mode = nav_entry(row, column);
            return NAV_CHANGED;
        }
    }
    return NAV_STAY;
}

static int open_mode(MenuNav *nav, int target, int rules) {
    nav->target = target;
    nav->rules = rules;
    return NAV_OPEN;
}

int nav_step(MenuNav *nav, int action, int two_pads) {
    if (action >= NAV_LEFT && action <= NAV_DOWN) {
        if (nav->page == NAV_ROOT)
            return move_root(nav, action);
        if (nav->page == NAV_EXIT) {    /* YES and NO side by side */
            int choice = action == NAV_LEFT ? 0 : action == NAV_RIGHT ? 1 : 1 - nav->choice;
            if (choice == nav->choice)
                return NAV_STAY;
            nav->choice = choice;
            return NAV_CHANGED;
        }
        int count = nav_choices(nav->mode), step = action == NAV_RIGHT || action == NAV_DOWN ? 1 : count - 1;
        nav->choice = (nav->choice + step) % count;
        return NAV_CHANGED;
    }
    if (action == NAV_BACK) {
        if (nav->page == NAV_ROOT)
            return NAV_TITLE;
        nav->page = NAV_ROOT;
        nav->choice = 0;
        nav->rules = RULE_ORIGINAL;     /* nothing chosen on a page stays after leaving it */
        return NAV_CHANGED;
    }
    if (action != NAV_ACCEPT)
        return NAV_STAY;
    if (nav->mode == HOME_VERSUS && !two_pads)
        return NAV_NEED_PADS;

    switch (nav->page) {
    case NAV_ROOT:
        switch (nav->mode) {
        case HOME_ARCADE:
        case HOME_VERSUS:
        case HOME_TRAINING:
            nav->page = NAV_RULES;
            break;
        case HOME_NETWORK:
        case HOME_SCORE:
        case HOME_RECORDS:
        case HOME_OPTION:
            return open_mode(nav, nav->mode, RULE_ORIGINAL);
        case HOME_EXIT_GAME:    /* NO is where it starts */
            nav->page = NAV_EXIT;
            nav->choice = 1;
            return NAV_CHANGED;
        default:
            return NAV_STAY;
        }
        break;
    case NAV_RULES:
        if (nav->choice == CHOICE_SECRET)   /* the shop has no rule set of its own */
            return open_mode(nav, HOME_SECRET, RULE_ORIGINAL);
        return open_mode(nav, nav->mode, nav->choice == CHOICE_ULTIMATE ? RULE_ULTIMATE : RULE_ORIGINAL);
    case NAV_EXIT:
        if (nav->choice == 0)
            return NAV_QUIT;
        nav->page = NAV_ROOT;
        break;
    }
    nav->choice = 0;
    return NAV_CHANGED;
}

/* OPTION MODE's pills in three columns, in rows of three. */
int nav_pill(int pill, int action) {
    int columns = HOST_OPTION_COLUMNS, rows = HOST_OPTION_PILLS / HOST_OPTION_COLUMNS;
    int row = pill / columns, column = pill % columns;
    if (pill < 0 || pill >= HOST_OPTION_PILLS)
        return pill;
    switch (action) {
    case NAV_LEFT:
        column = (column + columns - 1) % columns;
        break;
    case NAV_RIGHT:
        column = (column + 1) % columns;
        break;
    case NAV_UP:
        row = (row + rows - 1) % rows;
        break;
    case NAV_DOWN:
        row = (row + 1) % rows;
        break;
    }
    return row * columns + column;
}
