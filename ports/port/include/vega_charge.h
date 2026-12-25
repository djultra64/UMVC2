#ifndef VEGA_CHARGE_H
#define VEGA_CHARGE_H

#include <stdint.h>

enum {
    VEGA_CHARGE_UP = 1,
    VEGA_CHARGE_DOWN = 2,
    VEGA_CHARGE_BACK = 4,
    VEGA_CHARGE_FORWARD = 8
};

enum {
    VEGA_CHARGE_LP = 1,
    VEGA_CHARGE_MP = 2,
    VEGA_CHARGE_HP = 4,
    VEGA_CHARGE_LK = 8,
    VEGA_CHARGE_MK = 16,
    VEGA_CHARGE_HK = 32,
    VEGA_CHARGE_PUNCH = VEGA_CHARGE_LP | VEGA_CHARGE_MP | VEGA_CHARGE_HP,
    VEGA_CHARGE_KICK = VEGA_CHARGE_LK | VEGA_CHARGE_MK | VEGA_CHARGE_HK
};

/* The specials keep their PL08 numbers. The hypers are motions (vega_moves.h). */
enum {
    VEGA_CHARGE_NONE = 0,
    VEGA_CHARGE_ROLL = 1,
    VEGA_CHARGE_BARCELONA = 2,
    VEGA_CHARGE_SKY = 4,
    VEGA_CHARGE_SCARLET = 5
};

#define VEGA_CHARGE_BIT(move) ((uint16_t)(UINT16_C(1) << (move)))

/* The hold matches the 40 frames of the host's charge specials (com_tame_ck).
   The release direction and the button each have 14 ticks, as there with the
   default command time: 15 on the step's own tick, counted down to 1. */
enum {
    VEGA_CHARGE_HOLD_TICKS = 40,
    VEGA_CHARGE_DIRECTION_TICKS = 14,
    VEGA_CHARGE_BUTTON_TICKS = 14,
    VEGA_CHARGE_READY_TICKS = 2,
    VEGA_CHARGE_COUNT = 4
};

typedef struct {
    uint8_t phase;
    uint8_t ticks;
    uint8_t ready;
    uint8_t strength;
} VegaChargeMotion;

/* Zero-initializable and self-contained for the player work and rollback. */
typedef struct {
    VegaChargeMotion motions[VEGA_CHARGE_COUNT];
} VegaCharge;

typedef struct {
    uint8_t move;
    uint8_t strength; /* 0 light, 1 medium, 2 heavy */
} VegaChargeCommand;

enum {
    VEGA_CHARGE_HOLD,
    VEGA_CHARGE_RELEASE,
    VEGA_CHARGE_DIRECTION,
    VEGA_CHARGE_BUTTON
};

enum {
    VEGA_CHARGE_COMPONENT = 16,
    VEGA_CHARGE_DOWN_BACK = VEGA_CHARGE_DOWN | VEGA_CHARGE_BACK,
    VEGA_CHARGE_ANY_BACK = VEGA_CHARGE_COMPONENT | VEGA_CHARGE_BACK,
    VEGA_CHARGE_ANY_UP = VEGA_CHARGE_COMPONENT | VEGA_CHARGE_UP,
    VEGA_CHARGE_ANY_DOWN = VEGA_CHARGE_COMPONENT | VEGA_CHARGE_DOWN
};

typedef struct {
    uint8_t move;
    uint8_t buttons;
    uint8_t hold;    /* the charged direction */
    uint8_t release; /* the direction after it */
} VegaChargeRule;

/* The order is also the dispatch priority. */
static const VegaChargeRule vega_charge_rules[VEGA_CHARGE_COUNT] = {
    {VEGA_CHARGE_BARCELONA, VEGA_CHARGE_KICK, VEGA_CHARGE_ANY_DOWN, VEGA_CHARGE_ANY_UP},
    {VEGA_CHARGE_SKY, VEGA_CHARGE_PUNCH, VEGA_CHARGE_ANY_DOWN, VEGA_CHARGE_ANY_UP},
    {VEGA_CHARGE_ROLL, VEGA_CHARGE_PUNCH, VEGA_CHARGE_ANY_BACK, VEGA_CHARGE_FORWARD},
    {VEGA_CHARGE_SCARLET, VEGA_CHARGE_KICK, VEGA_CHARGE_DOWN_BACK, VEGA_CHARGE_FORWARD}
};

static inline void vega_charge_clear(VegaCharge *state)
{
    *state = (VegaCharge){0};
}

static inline int vega_charge_direction_matches(uint8_t rule, uint8_t lever)
{
    if (rule & VEGA_CHARGE_COMPONENT) {
        return (lever & rule) != 0;
    }
    return lever == rule;
}

static inline int vega_charge_motion_step(VegaChargeMotion *motion, const VegaChargeRule *rule,
                                          uint8_t lever)
{
    if (motion->phase == VEGA_CHARGE_HOLD) {
        if (!vega_charge_direction_matches(rule->hold, lever)) {
            motion->ticks = 0;
        } else if (++motion->ticks == VEGA_CHARGE_HOLD_TICKS) {
            motion->phase = VEGA_CHARGE_RELEASE;
        }
        return 0;
    }

    if (motion->phase == VEGA_CHARGE_RELEASE) {
        if (vega_charge_direction_matches(rule->hold, lever)) return 0;
        motion->phase = VEGA_CHARGE_DIRECTION;
        motion->ticks = VEGA_CHARGE_DIRECTION_TICKS + 1;
    }

    if (--motion->ticks == 0) {
        motion->phase = VEGA_CHARGE_HOLD;
        return 0;
    }
    if (motion->phase == VEGA_CHARGE_BUTTON) return 1;
    if (!vega_charge_direction_matches(rule->release, lever)) return 0;

    motion->phase = VEGA_CHARGE_BUTTON;
    motion->ticks = VEGA_CHARGE_BUTTON_TICKS;
    return 1;
}

static inline uint8_t vega_charge_strength(uint8_t buttons)
{
    if (buttons & (VEGA_CHARGE_HP | VEGA_CHARGE_HK)) return 2;
    if (buttons & (VEGA_CHARGE_MP | VEGA_CHARGE_MK)) return 1;
    return 0;
}

/* Feed once per input tick. Lever bits are relative to the opponent's side.
   Pass logical attack edges: a press or a release of an attack counts. */
static inline void vega_charge_step(VegaCharge *state, uint8_t lever, uint8_t attacks)
{
    const uint8_t horizontal = VEGA_CHARGE_BACK | VEGA_CHARGE_FORWARD;
    const uint8_t vertical = VEGA_CHARGE_DOWN | VEGA_CHARGE_UP;
    lever &= horizontal | vertical;
    if ((lever & horizontal) == horizontal) lever &= vertical;
    if ((lever & vertical) == vertical) lever &= horizontal;

    unsigned i;
    for (i = 0; i < VEGA_CHARGE_COUNT; ++i) {
        VegaChargeMotion *motion = &state->motions[i];
        const VegaChargeRule *rule = &vega_charge_rules[i];
        if (motion->ready && --motion->ready) continue;
        if (!vega_charge_motion_step(motion, rule, lever)) continue;

        uint8_t buttons = attacks & rule->buttons;
        if (!buttons) continue;
        motion->ready = VEGA_CHARGE_READY_TICKS;
        motion->strength = vega_charge_strength(buttons);
    }
}

/* Intersect the ready moves with the host's legal moves. Clear the whole state
   when a move actually starts. Reading a result never consumes it. */
static inline VegaChargeCommand vega_charge_peek(const VegaCharge *state, uint16_t allowed)
{
    unsigned i;
    for (i = 0; i < VEGA_CHARGE_COUNT; ++i) {
        const VegaChargeMotion *motion = &state->motions[i];
        uint8_t move = vega_charge_rules[i].move;
        if (motion->ready && (allowed & VEGA_CHARGE_BIT(move))) {
            return (VegaChargeCommand){move, motion->strength};
        }
    }
    return (VegaChargeCommand){VEGA_CHARGE_NONE, 0};
}

/* The up direction has already matched for these moves. The host can use
   this window to arbitrate a jump already requested by that direction. */
static inline uint16_t vega_charge_up_window(const VegaCharge *state)
{
    const uint16_t vertical_moves = VEGA_CHARGE_BIT(VEGA_CHARGE_BARCELONA) |
                                    VEGA_CHARGE_BIT(VEGA_CHARGE_SKY);
    uint16_t moves = 0;
    unsigned i;
    for (i = 0; i < VEGA_CHARGE_COUNT; ++i) {
        if (state->motions[i].phase == VEGA_CHARGE_BUTTON) {
            moves |= VEGA_CHARGE_BIT(vega_charge_rules[i].move);
        }
    }
    return moves & vertical_moves;
}

#endif
