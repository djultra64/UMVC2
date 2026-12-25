#ifndef VEGA_MOVES_H
#define VEGA_MOVES_H

#include "vega_charge.h"

#define PL_VEGA 65

/* Shared by the profile, the converter and the DC routines. The low two
   equipment bits index the four consecutive pictures of a pose. */
enum { VEGA_NO_CLAW = 1, VEGA_NO_MASK = 2, VEGA_VARIANTS = 4, VEGA_FIRST_POSE = 1474 };
enum {
    VG_AT_LAUNCH = 8, VG_AT_THROW_P = 19, VG_AT_THROW_K, VG_AT_AIR_P,
    VG_AT_TAG, VG_AT_SNAP, VG_AT_AIR_K, VG_AT_IZUNA, VG_AT_ROLL_FIRST,
    VG_AT_ROLL_LAST = VG_AT_ROLL_FIRST + 5, VG_AT_BLOODY, VG_AT_BLOODY_END,
    VG_AT_FORWARD_MK, VG_AT_FORWARD_HK, VG_AT_JUMP_LK,
    VG_AT_MIRAGE_LIFT, VG_AT_MIRAGE_END, VG_AT_DROP, VG_AT_DYNAMIC
};
/* The specials are charge commands. The hypers are the host's own two-button
   motions. The three on the ground keep their PL08 numbers. The air Izuna Drop
   is the port's, numbered past the 16 moves the computer can ask for. */
enum {
    VG_SP_ROLL = VEGA_CHARGE_ROLL, VG_SP_BARCELONA = VEGA_CHARGE_BARCELONA,
    VG_SP_SKY = VEGA_CHARGE_SKY, VG_SP_SCARLET = VEGA_CHARGE_SCARLET,
    VG_SP_IZUNA = 6, VG_SP_MIRAGE = 8, VG_SP_BLOODY = 9, VG_SP_BACK = 10, VG_SP_SHORT,
    VG_SP_TAUNT, VG_SP_SNAP, VG_SP_WALL, VG_SP_COUNTER, VG_SP_TEAM_ROLL,
    VG_SP_DROP
};
/* Every hyper uses one bar, as in the host's own cast. */
enum { VG_BLOODY_COST = 1 };
static inline int vega_hyper_cost(int move) {
    return move == VG_SP_BLOODY ? VG_BLOODY_COST : 1;
}

/* PL08 holds each picture of the slide's recovery for 6 ticks. At 3, the whole
   slide lasts 35 ticks against Jill's 36, in time to pick the rival up. */
enum { VG_SLIDE_RECOVERY = 3 };
/* Scarlet Mirage's last kick stops both fighters for 8 ticks, and for these
   more when it lands clean. */
enum { VG_MIRAGE_PAUSE = 10 };
/* A kick that lands clean knocks the rival farther than Vega moves. He
   follows, at most 12 units a tick, until 8 units separate them. */
enum { VG_MIRAGE_STEP = 12, VG_MIRAGE_NEAR = 8 };

/* After the air Izuna Drop's flash, Vega closes on the reeling rival at most
   12 source units a tick on each axis, for 10 ticks. Then the grab has missed.
   Outside a combo he doesn't home in: he glides 4 units forward a tick at the
   same height for those 10 ticks and takes only a rival within reach. That reach
   is the picture's grab box and these units more: on either side, above, below.
   Against a rival on his feet he also drops 4 units a tick. */
enum { VG_DROP_STEP = 12, VG_DROP_TICKS = 10, VG_DROP_GLIDE = 4, VG_DROP_DIVE = 4,
       VG_DROP_WIDER = 10, VG_DROP_HIGHER = 12, VG_DROP_LOWER = 44 };
/* The air Izuna Drop's quarter circle may be made on the floor, just before the
   jump: at most this long between directions, and from its end to the punches. */
enum { VG_QUARTER_GAP = 12, VG_QUARTER_KEEP = 18 };
/* Bloody High Claw holds the rival on the claw this long, shaking at first. */
enum { VG_PIERCE_TICKS = 32, VG_PIERCE_SHAKE = 12 };

/* Crouching HP near the rival uses group 25's last pose, Bloody High Claw's
   final stroke. Near means CvS2's heavy punch rule: less than 58 source units
   from the rival's push box. The stroke follows a wind-up of 5 ticks, each
   stepping at most 12 units toward the rival. */
enum { VG_LAUNCH_POSE = 37, VG_LAUNCH_NEAR = 58, VG_LAUNCH_WINDUP = 5, VG_LAUNCH_STEP = 12 };

#endif
