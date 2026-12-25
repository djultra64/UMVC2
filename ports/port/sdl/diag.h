/*
 * diag.h  The log's notes for when something goes wrong (diag.c): a crash's place, frames that stop coming, frames
 * that come late
 */

#ifndef DIAG_H
#define DIAG_H

enum { DIAG_START, DIAG_EVENTS, DIAG_GAME, DIAG_SOUND, DIAG_PRESENT, DIAG_MENU, DIAG_NETPLAY, DIAG_EXIT, DIAG_SAVE,
       DIAG_WAIT, DIAG_SHOW, DIAG_PARTS };

extern volatile int diag_stage;         /* the part of a turn the game's thread is in */
extern volatile unsigned diag_turns;    /* the main loop's turns */

/* set before diag_start, for the watchdog's thread: called as it starts (the MiSTer puts it on CPU1), and once a
   second (the MiSTer reads Pinedra's counters) */
extern void (*diag_watch_begin)(void);
extern void (*diag_each_second)(void);

/* the crash handler, and the watchdog's thread; from the game's (main) thread. diag_stop logs the run's frames */
void diag_start(void);
void diag_stop(void);
#ifndef _WIN32
void diag_fatal(int sig);               /* a fault's signal, from its handler: its place and stack to the log */
#endif

/* a game frame shown, at hz a second (0: a run without pacing), the drawing and the present taking so many ms */
void diag_shown(double hz, double draw_ms, double show_ms);
/* Each frame of a fight, from the game (src/disp.c): its state (VS_*), the clock, and the stage (stage_no, stage_mod_id).
   With it umvc2-frames.log tells a fight's late frames from a loading's */
void host_fight_frame(int state, int clock, int stage, int mod);
/* a pause, a menu or a restart: the time until the next frame isn't a late frame */
void diag_idle(void);

/* the game's thread goes on to another part of the turn: the time since the last is the last part's */
void diag_at(int stage);

static inline void diag_turn(void) {
    diag_turns++;
}

#endif
