#ifndef TRAINING_TOOLS_H
#define TRAINING_TOOLS_H

#include <stdint.h>
#include "training_damage.h"

enum { TRAINING_TOOLS_PAGE = 6, TRAINING_WATCH = 3, TRAINING_MOVE_ROWS = 9 };
enum {
    TOOL_DAMAGE, TOOL_BOXES, TOOL_INPUTS, TOOL_LIFE, TOOL_REPLAY, TOOL_GAUGE, TOOL_DELAY,
    TOOL_MOVES, TOOL_WATCH, TOOL_CLEAR, TOOL_RESUME, TOOL_COUNT
};

/* A single frame, copied to the front end. No host pointers in the simulation. */
typedef struct {
    int menu, cursor, player, damage_sides, boxes, inputs, life, gauge, delay;
    int mode, position, length, ready;
    int move_slot, move_page, move_side, fighter, ultimate, watch, team[3], team_size, team_pick;
    TrainingDamage attack[2];
} TrainingView;

void training_tools_init(void);
void training_tools_start(void);
int training_tools_quick_reset(void);
void training_moves_change(int fighter_step, int page_step);
int host_training_move_pages(int fighter, int ultimate);
void training_tools_change(int option, int step);
void training_tools_frame(int menu);

/* MOVE LIST in the pause of any mode: only the team of the side that paused. */
void host_pause_moves_open(void);
int host_pause_moves_step(int side, int fighter_step, int page_step);   /* 1 when something changed */
void host_pause_moves_show(int side);

void host_training_publish(const TrainingView *frame);
const uint32_t *host_training_layer(void);

#endif
