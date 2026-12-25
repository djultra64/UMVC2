#include "vega_charge.h"

#include <stdio.h>
#include <stdlib.h>

static unsigned failures;

#define CHECK(expression) do { \
    if (!(expression)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #expression); \
        ++failures; \
    } \
} while (0)

enum { HOLD = VEGA_CHARGE_HOLD_TICKS, WINDOW = VEGA_CHARGE_DIRECTION_TICKS };

static const uint8_t directions[10] = {
    [1] = VEGA_CHARGE_DOWN | VEGA_CHARGE_BACK,
    [2] = VEGA_CHARGE_DOWN,
    [3] = VEGA_CHARGE_DOWN | VEGA_CHARGE_FORWARD,
    [4] = VEGA_CHARGE_BACK,
    [5] = 0,
    [6] = VEGA_CHARGE_FORWARD,
    [7] = VEGA_CHARGE_UP | VEGA_CHARGE_BACK,
    [8] = VEGA_CHARGE_UP,
    [9] = VEGA_CHARGE_UP | VEGA_CHARGE_FORWARD
};

static void input(VegaCharge *state, unsigned direction, uint8_t edges)
{
    vega_charge_step(state, directions[direction], edges);
}

static void hold(VegaCharge *state, unsigned direction, unsigned ticks)
{
    for (unsigned i = 0; i < ticks; ++i) input(state, direction, 0);
}

static VegaChargeCommand next(const VegaCharge *state)
{
    return vega_charge_peek(state, UINT16_MAX);
}

/* The host's own charge specials hold for 40 frames (com_tame_ck). */
static void all_moves(void)
{
    const struct {
        uint8_t charge;
        uint8_t release;
        uint8_t button;
        uint8_t move;
        uint8_t strength;
    } cases[] = {
        {4, 6, VEGA_CHARGE_LP, VEGA_CHARGE_ROLL, 0},
        {1, 6, VEGA_CHARGE_HP, VEGA_CHARGE_ROLL, 2},
        {2, 8, VEGA_CHARGE_MK, VEGA_CHARGE_BARCELONA, 1},
        {2, 9, VEGA_CHARGE_HP, VEGA_CHARGE_SKY, 2},
        {3, 7, VEGA_CHARGE_LP, VEGA_CHARGE_SKY, 0},
        {1, 6, VEGA_CHARGE_HK, VEGA_CHARGE_SCARLET, 2},
    };

    CHECK(HOLD == 40);
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        VegaCharge state = {0};
        hold(&state, cases[i].charge, HOLD);
        CHECK(next(&state).move == VEGA_CHARGE_NONE);
        input(&state, cases[i].release, cases[i].button);
        CHECK(next(&state).move == cases[i].move);
        CHECK(next(&state).strength == cases[i].strength);

        vega_charge_clear(&state);
        hold(&state, cases[i].charge, HOLD - 1);
        input(&state, cases[i].release, cases[i].button);
        CHECK(vega_charge_peek(&state, VEGA_CHARGE_BIT(cases[i].move)).move == VEGA_CHARGE_NONE);
    }
}

static void charge_directions(void)
{
    VegaCharge state = {0};
    hold(&state, 1, 20);
    hold(&state, 4, 20);
    hold(&state, 7, 20);
    hold(&state, 4, 195);
    input(&state, 9, VEGA_CHARGE_HP);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
    input(&state, 6, VEGA_CHARGE_HP);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);

    vega_charge_clear(&state);
    hold(&state, 1, 15);
    hold(&state, 2, 15);
    hold(&state, 3, 10);
    input(&state, 7, VEGA_CHARGE_HK);
    CHECK(next(&state).move == VEGA_CHARGE_BARCELONA);

    vega_charge_clear(&state);
    hold(&state, 1, 30);
    hold(&state, 2, 1);
    hold(&state, 1, HOLD - 1);
    input(&state, 6, VEGA_CHARGE_HK);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    vega_charge_clear(&state);
    hold(&state, 4, HOLD - 1);
    input(&state, 5, 0);
    hold(&state, 4, HOLD - 1);
    input(&state, 6, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    /* Down-back charges Scarlet Terror only when held exactly. */
    vega_charge_clear(&state);
    hold(&state, 4, HOLD);
    input(&state, 6, VEGA_CHARGE_HK);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
}

/* As com_tame_ck: the direction within 14 ticks of the release, counting
   the release tick, and the button within 14 ticks of that direction. */
static void release_and_button_windows(void)
{
    VegaCharge state = {0};
    hold(&state, 4, HOLD);
    hold(&state, 5, WINDOW - 1);
    input(&state, 6, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);

    vega_charge_clear(&state);
    hold(&state, 4, HOLD);
    hold(&state, 5, WINDOW);
    input(&state, 6, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    vega_charge_clear(&state);
    hold(&state, 4, HOLD);
    input(&state, 6, 0);
    hold(&state, 5, VEGA_CHARGE_BUTTON_TICKS - 2);
    input(&state, 5, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);

    vega_charge_clear(&state);
    hold(&state, 4, HOLD);
    input(&state, 6, 0);
    hold(&state, 5, VEGA_CHARGE_BUTTON_TICKS - 1);
    input(&state, 5, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    vega_charge_clear(&state);
    hold(&state, 2, HOLD);
    CHECK(vega_charge_up_window(&state) == 0);
    input(&state, 8, 0);
    CHECK(vega_charge_up_window(&state) ==
          (VEGA_CHARGE_BIT(VEGA_CHARGE_BARCELONA) | VEGA_CHARGE_BIT(VEGA_CHARGE_SKY)));
    hold(&state, 5, VEGA_CHARGE_BUTTON_TICKS - 2);
    input(&state, 6, VEGA_CHARGE_LK);
    CHECK(next(&state).move == VEGA_CHARGE_BARCELONA);

    vega_charge_clear(&state);
    hold(&state, 2, HOLD);
    input(&state, 8, 0);
    hold(&state, 5, VEGA_CHARGE_BUTTON_TICKS - 1);
    input(&state, 8, VEGA_CHARGE_LK);
    CHECK(vega_charge_up_window(&state) == 0);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    vega_charge_clear(&state);
    hold(&state, 2, HOLD);
    input(&state, 5, VEGA_CHARGE_LK);
    input(&state, 8, 0);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
}

static void priority_and_buffer(void)
{
    VegaCharge state = {0};
    const uint16_t bcn = VEGA_CHARGE_BIT(VEGA_CHARGE_BARCELONA);
    const uint16_t sky = VEGA_CHARGE_BIT(VEGA_CHARGE_SKY);
    hold(&state, 1, HOLD);
    input(&state, 8, VEGA_CHARGE_HK | VEGA_CHARGE_LK | VEGA_CHARGE_MP);
    CHECK(next(&state).move == VEGA_CHARGE_BARCELONA);
    CHECK(next(&state).strength == 2);
    CHECK(vega_charge_peek(&state, sky).move == VEGA_CHARGE_SKY);
    CHECK(vega_charge_peek(&state, sky).strength == 1);
    CHECK(vega_charge_peek(&state, bcn).move == VEGA_CHARGE_BARCELONA);
    CHECK(vega_charge_peek(&state, 0).move == VEGA_CHARGE_NONE);

    VegaCharge saved = state;
    input(&state, 5, 0);
    CHECK(next(&state).move == VEGA_CHARGE_BARCELONA);
    input(&state, 5, 0);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
    CHECK(next(&saved).move == VEGA_CHARGE_BARCELONA);

    state = saved;
    vega_charge_clear(&state);
    CHECK(vega_charge_up_window(&state) == 0);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
    input(&state, 8, VEGA_CHARGE_HK);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);

    /* Down-back charges both horizontal specials. Roll comes first. */
    hold(&state, 1, HOLD);
    input(&state, 6, VEGA_CHARGE_LP | VEGA_CHARGE_LK);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);
    CHECK(vega_charge_peek(&state, VEGA_CHARGE_BIT(VEGA_CHARGE_SCARLET)).move == VEGA_CHARGE_SCARLET);
    CHECK(vega_charge_peek(&state, bcn | sky).move == VEGA_CHARGE_NONE);
}

/* A press and a release are both edges. A button held throughout is not. */
static void trigger_edges(void)
{
    VegaCharge state = {0};
    uint8_t last = VEGA_CHARGE_LP;
    uint8_t held = 0;

    input(&state, 4, last);
    hold(&state, 4, HOLD - 1);
    vega_charge_step(&state, directions[6], held ^ last);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);

    vega_charge_clear(&state);
    input(&state, 4, last);
    hold(&state, 4, HOLD - 1);
    vega_charge_step(&state, directions[6], held & ~last);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
}

static uint8_t horizontal_input(uint8_t lever, int faces_right)
{
    /* This adapter has raw left and right in the back and forward bit positions. */
    if (faces_right || !(lever & (VEGA_CHARGE_BACK | VEGA_CHARGE_FORWARD))) return lever;
    return lever ^ (VEGA_CHARGE_BACK | VEGA_CHARGE_FORWARD);
}

static void opponent_side(void)
{
    for (int faces_right = 0; faces_right <= 1; ++faces_right) {
        VegaCharge state = {0};
        uint8_t away = faces_right ? directions[4] : directions[6];
        uint8_t toward = faces_right ? directions[6] : directions[4];
        for (unsigned i = 0; i < HOLD; ++i) {
            vega_charge_step(&state, horizontal_input(away, faces_right), 0);
        }
        vega_charge_step(&state, horizontal_input(toward, faces_right), VEGA_CHARGE_LP);
        CHECK(next(&state).move == VEGA_CHARGE_ROLL);

        vega_charge_clear(&state);
        for (unsigned i = 0; i < HOLD; ++i) {
            vega_charge_step(&state, horizontal_input(away, faces_right), 0);
        }
        vega_charge_step(&state, horizontal_input(away, !faces_right), VEGA_CHARGE_LP);
        CHECK(next(&state).move == VEGA_CHARGE_ROLL);
    }

    VegaCharge state = {0};
    hold(&state, 4, HOLD);
    vega_charge_step(&state, VEGA_CHARGE_BACK | VEGA_CHARGE_FORWARD, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_NONE);
    input(&state, 6, VEGA_CHARGE_LP);
    CHECK(next(&state).move == VEGA_CHARGE_ROLL);
}

int main(void)
{
    _Static_assert(sizeof(VegaCharge) == 16, "Vega charge work size changed");
    all_moves();
    charge_directions();
    release_and_button_windows();
    priority_and_buffer();
    trigger_edges();
    opponent_side();
    if (failures) return EXIT_FAILURE;
    puts("Vega charge tests passed");
    return EXIT_SUCCESS;
}
