/* PC Secret Factor progress. Keep the four low digits where the disc expects
   them. Only the system file's three reserved bytes carry the extension. */
#ifndef PORT_SECRET_H
#define PORT_SECRET_H

#include "player.h"
#include "fighter_roster.h"

enum {
    SECRET_PER_SECOND = 14, SECRET_TEAM_WIN = 300, SECRET_FIGHTER_PRICE = 2000,
    SECRET_PAGE = 10000, SECRET_LIMIT = 999999, SECRET_BANK_TAG = 0xd3
};
_Static_assert(FIGHTER_EXTRA_CAPACITY <= 8, "extend the saved purchase mask before enlarging the roster");

typedef struct {
    Uint8 pages, fighters;
} SecretBank;
extern SecretBank secret_bank;
enum { SECRET_MENU_DRAW = 4, SECRET_SHOP_DRAW, SECRET_COLLECTION_DRAW, SECRET_HELP_DRAW };
enum { SECRET_HELP_COLOR = 1, SECRET_HELP_FIGHTER = 8 };
PLAYER_WORK *host_draw_set(int type, int page);

static inline SecretBank secret_read(unsigned tag, unsigned pages, unsigned fighters) {
    SecretBank bank = {0, 0};
    if (tag == SECRET_BANK_TAG && pages <= SECRET_LIMIT / SECRET_PAGE) {
        bank.pages = pages;
        bank.fighters = fighters;
    }
    return bank;
}

static inline int secret_total(const SECRET_WORK *work, SecretBank bank) {
    return bank.pages * SECRET_PAGE + work->d_pts;
}

static inline void secret_set(SECRET_WORK *work, SecretBank *bank, int points) {
    bank->pages = points / SECRET_PAGE;
    work->d_pts = points % SECRET_PAGE;
}

static inline void secret_credit(SECRET_WORK *work, SecretBank *bank, int points) {
    int balance = secret_total(work, *bank), xp;
    if (points <= 0) return;
    secret_set(work, bank, points >= SECRET_LIMIT - balance ? SECRET_LIMIT : balance + points);
    /* Same progression as the disc: each ten points give one experience. */
    xp = work->vm_exp + points / 10;
    if (work->vm_level + xp / 100 > 99) {
        work->vm_level = work->vm_exp = 99;
    } else {
        work->vm_level += xp / 100;
        work->vm_exp = xp % 100;
    }
}

static inline int secret_spend(SECRET_WORK *work, SecretBank *bank, int price) {
    int total = secret_total(work, *bank);
    if (price < 0 || price > total) return 0;
    secret_set(work, bank, total - price);
    return 1;
}

#endif
