#ifndef TEST_ULTIMATE_TIMING_H
#define TEST_ULTIMATE_TIMING_H

#include <stddef.h>

#include "ultimate_combat.h"

#define CHECK(expr) do { if (!(expr)) timing_fail(__func__, __LINE__, #expr); } while (0)

typedef struct {
    unsigned char *data;
    size_t size;
} PlayerData;

typedef struct {
    int first_active;
    int active_steps;
    int first_active_steps;
    int second_active;
    int total_steps;
    int action_steps;
} Timing;

PlayerData timing_load(const char *disc, const char *file);
void timing_fail(const char *function, int line, const char *condition);
PLAYER_WORK *timing_fighter(const PlayerData *data, int rules, int side, int fighter);
void timing_confirm(PLAYER_WORK *fighter, int hits);
void timing_input(PLAYER_WORK *fighter, Uint16 switches);
void timing_record(Timing *timing, const PLAYER_WORK *fighter, int step);
void timing_compare(const char *move, Timing original, Timing original_confirmed,
                    Timing ultimate, Timing ultimate_confirmed);

void *timing_part(const PlayerData *data, int index);
void test_boxes(const char *disc);
void test_trajectories(const char *disc);
void test_venom(const char *disc);
void test_megaman(const char *disc);
void test_charging_star(const PlayerData *data);
void test_senretsu(const PlayerData *data);

#endif
