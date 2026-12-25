#ifndef TRAINING_REPLAY_H
#define TRAINING_REPLAY_H

/* The training mode's recording of the dummy, and its input delay (game/training_replay.c).
   Both work on the buttons the fighters read (pad_sw), after the button config, and count only frames the fight
   has run: a pause holds them where they are. */

enum {
    TRAINING_REPLAY_OFF,        /* the dummy does as the menu's stance says; what was recorded is kept */
    TRAINING_REPLAY_RECORD,     /* the player's pad moves the dummy, from its first input to the next pause */
    TRAINING_REPLAY_PLAY,       /* the dummy does it once, then OFF */
    TRAINING_REPLAY_LOOP
};

#define TRAINING_REPLAY_FRAMES 3600     /* the longest recording: a minute */
#define TRAINING_DELAY_MAX 8

/* Nothing recorded, OFF and no delay: as the training mode is entered (training_init). */
void host_training_replay_reset(void);

/* May be called at each step of a menu's line: nothing is erased or played until the fight goes on. A mode that can't
   be had now is OFF instead, so show what host_training_replay_mode then says. */
void host_training_replay_set(int mode);
int host_training_replay_mode(void);
int host_training_replay_length(void);      /* frames recorded */
int host_training_replay_position(void);    /* RECORD: 0 until the first input; PLAY and LOOP: the frame reached */
int host_training_replay_ready(void);       /* the other side is the dummy, not the computer or a second player */
int host_training_replay_active(void);      /* the recording has the dummy's buttons this frame, not its stance */

/* Frames between the players' pads and their fighters; the menus and the pause don't wait. */
void host_training_delay_set(int frames);
int host_training_delay(void);
int host_training_pad(int side);            /* the fighters' buttons as the pad has them now, for the pause */

/* pl_sw_copy, once the buttons are read: 1 when it gave the dummy its own. */
int host_training_input_step(void);

#endif
