/* Drive the actual shop with synthetic local profiles and a private card. */
#include <stdio.h>
#include "dc/secret.c"

SYSTEM_WORK SystemWork, *Sys = &SystemWork;
PLAYER_WORK pl_work[6];
VMS_WORK vms_work;
SECRET_WORK CS_Secret_Work;
SecretBank secret_bank;
int host_unlock;
static unsigned installed, random_state, saves;

unsigned host_fighter_available(void) { return installed; }
int vms_profile_save(int deferred) { ++saves; return !deferred; }
Sint32 nlRand(void) {
    random_state = random_state * 0x41c64e6du + 0x3039u;
    return (random_state >> 16) & 0x7fff;
}

#define CHECK(s) do { if (!(s)) { fprintf(stderr, "%d: %s\n", __LINE__, #s); return 1; } } while (0)

static int sweep(unsigned set, int unlock, unsigned seed) {
    VS_SHOP_W shop;
    int i, slot, count = 0;
    int budget = 6 * 3600 * SECRET_PER_SECOND;
    unsigned wanted = unlock ? 0 : set;
    installed = set;
    host_unlock = unlock;
    random_state = seed;
    CS_Secret_Work.play_hour = 19;
    Sys->arcade_clear = 1;
    saves = 0;
    secret_reset();
    CHECK(saves == 1 && !Sys->arcade_clear && !vms_work.stage_ex_cnt);
    CHECK(CS_Secret_Work.vm_level == 1 && !CS_Secret_Work.vm_exp && CS_Secret_Work.play_hour == 19);
    CHECK(!secret_total(&CS_Secret_Work, secret_bank) && !secret_bank.fighters);
    CHECK(Sys->char_open0 == SECRET_START_LO && Sys->char_open1 == SECRET_START_HI);
    CHECK(!Sys->char_open_all0 && !Sys->char_open_all1);
    memset(&shop, 0, sizeof shop);
    shop_goods_select(&shop);
    CHECK(fighter_extra(shop.shop_goods[2]) == !!wanted);
    CHECK(!shop_purchase(&shop, 2) && !secret_bank.fighters);
    secret_credit(&CS_Secret_Work, &secret_bank, budget);
    for (i = 0; i < 110; ++i) {
        memset(&shop, 0, sizeof shop);
        shop_goods_select(&shop);
        if (shop.empty == 3) break;
        for (slot = 0; slot < 3; ++slot) {
            int item = shop.shop_goods[slot];
            if (item < 0) continue;
            CHECK(shop.shop_pts[slot][0] > 0);
            if (fighter_extra(item)) {
                CHECK(wanted & fighter_bit(item));
                CHECK(shop.shop_pts[slot][0] == SECRET_FIGHTER_PRICE);
            }
            budget -= shop.shop_pts[slot][0];
            CHECK(shop_purchase(&shop, slot));
            CHECK(!shop_purchase(&shop, slot));
            CHECK(secret_total(&CS_Secret_Work, secret_bank) == budget && budget >= 0);
            ++count;
        }
    }
    CHECK(i < 110 && count == 32 + 56 + 7 + __builtin_popcount(wanted));
    CHECK(Sys->char_open0 == 0xf8ffffff && Sys->char_open1 == 0x07ffffff);
    CHECK(Sys->char_open_all0 == Sys->char_open0 && Sys->char_open_all1 == Sys->char_open1);
    CHECK(vms_work.stage_ex_cnt == 7 && secret_bank.fighters == wanted);
    return 0;
}

int main(void) {
    unsigned i;
    for (i = 0; i < 100; ++i) {
        if (sweep(0, 0, i) || sweep(1, 0, i) || sweep(0xff, 0, i)
            || sweep(0x81, 0, i) || sweep(0xff, 1, i)) return 1;
    }
    puts("secret_shop ok");
    return 0;
}
