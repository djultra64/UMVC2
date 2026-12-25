#ifndef TEST_ULTIMATE_POWERS_FIXTURE_H
#define TEST_ULTIMATE_POWERS_FIXTURE_H

#include "ultimate_combat.h"
#include "ultimate_powers.h"

#define CHECK(expr) do { if (!(expr)) fixture_fail(__func__, __LINE__, #expr); } while (0)

extern Sint8 fixture_meter[2];
extern int fixture_animation_end;
extern int fixture_flash_cost;

void fixture_fail(const char *function, int line, const char *condition);
void fixture_reset(int rules, int abyss_form);
void fixture_input(PLAYER_WORK *fighter, Uint16 switches);
void fixture_steps(int count);

void test_rogue(int side, int rules, int abyss_form);
void test_sakura(int side, int rules, int abyss_form);
void test_hayato(int side, int rules, int abyss_form);
void test_thanos(int side, int rules, int abyss_form);

#endif
