/*
 * training_inputs.h  The Training's input history: what each player is really giving the game, a line for each stretch
 *                    held the same, the newest at the top (game/training_inputs.c reads, sdl/training_inputs_hud.c draws)
 */

#ifndef TRAINING_INPUTS_H
#define TRAINING_INPUTS_H

#include <stdint.h>

/* The game's own actions, after the button config: never the pad's or the keyboard's names. Left and right are the
   screen's, not turned by the facing. The buttons' bits are in the order they are shown. */
enum {
    TRAINING_IN_UP = 1, TRAINING_IN_DOWN = 2, TRAINING_IN_LEFT = 4, TRAINING_IN_RIGHT = 8,
    TRAINING_IN_LP = 0x10, TRAINING_IN_HP = 0x20, TRAINING_IN_LK = 0x40, TRAINING_IN_HK = 0x80,
    TRAINING_IN_A1 = 0x100, TRAINING_IN_A2 = 0x200,
    TRAINING_IN_TAUNT = 0x400, TRAINING_IN_ALL = 0x7ff
};

/* A side's column, in lines of a 480 line picture: this wide from its edge of the canvas, under the life bars and over
   the gauge. Nothing is drawn outside, so only these two strips of a texture need refreshing. A side with the damage
   readout starts under it. */
enum { TRAINING_INPUTS_W = 172, TRAINING_INPUTS_TOP = 106, TRAINING_INPUTS_UNDER_DAMAGE = 187,
       TRAINING_INPUTS_BOTTOM = 424 };

/* Once for each frame of the fight, past the pause and before the turbo's second pass (play_move). It keeps nothing in the
   game's memory and leaves out every other mode, a held fight and a side the computer plays. */
void host_training_inputs_tick(void);

/* A new fight, or the display just turned on. */
void host_training_inputs_reset(void);

/* What a side holds in this frame (0 or 1, TRAINING_IN_ bits): from the tick. */
void host_training_inputs_add(int side, unsigned inputs);

/* Blended over a w by h picture of straight ARGB. sides: 1 the first player's, 2 the second's, 3 both. damage_sides: those
   that have the damage readout. */
void host_training_inputs_draw(uint32_t *pixels, int w, int h, int sides, int damage_sides);

/* Reuse the direction symbols for the move list, with numpad directions. */
/* A button of the move list, its middle at (x, y): the history's own symbols, and P or K for either strength. */
enum { TRAINING_KEY_LP, TRAINING_KEY_HP, TRAINING_KEY_LK, TRAINING_KEY_HK, TRAINING_KEY_TAUNT = 6, TRAINING_KEY_P, TRAINING_KEY_K };
void host_training_input_button(uint32_t *pixels, int w, int h, int key, int x, int y);
void host_training_input_arrow(uint32_t *pixels, int w, int h, int direction, int x, int y);

#endif
