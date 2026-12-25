/*
 * dc_board.c  The Dreamcast as the game sees it: its program from the disc, and the NAOMI library's
 * Dreamcast entries
 *
 * The console's boot ROM reads 1ST_READ.BIN to 8C010000. The program is linked there, in the P1
 * mirror of main RAM, and the port maps main RAM at NAOMI_RAM_BASE, so the image goes 0x10000 into it,
 * and gen_host moves the addresses in its data the same way. The rest of the board (the frame, the
 * interrupts, the timer) is the NAOMI's, which is the same chip set.
 */

#include <stdio.h>
#include <stdlib.h>

#include "naomi_host.h"
#include "naomi_state.h"

void gdFsFinish(void);

#define DC_PROGRAM_ADDRESS 0x0C010000u     /* in main RAM, as the SH-4 sees it */
#define DC_PROGRAM_MAX 0x00400000

/* the disc's files closed, and an image read in place let go of: a restart clears its handle, which would stay open.
   The music's read ahead finished first, as it reads on the reader */
static void dc_stop(void) {
#if defined(__PSP__) || defined(MVC2_MISTER)
    host_music_wait();
#endif
    gdFsFinish();
    dc_image_unmount();
}

int dc_init(const HOST_PROGRAM* program, const char* disc_path) {
    long size;
    if (!dc_gd_open(disc_path)) {
        return 0;
    }
    HOST_CRUMB("reading 1ST_READ.BIN");
    size = dc_gd_read_file("1ST_READ.BIN", HOST_RAM(DC_PROGRAM_ADDRESS), DC_PROGRAM_MAX);
    HOST_CRUMB("1ST_READ.BIN read");
    if (size <= 0) {
        host_log("no 1ST_READ.BIN in %s", disc_path);
        return 0;
    }
    board_at_stop(dc_stop);
    state_program = dc_state;
    state_loaded = dc_state_loaded;
    state_settle = dc_adx_settle;
    board_start(program);
    return 1;
}

/* ---- the NAOMI library's Dreamcast entries ---- */

void nlInitLibrary(void);
void nlInitInterrupt(void);

/* the library's start for a video mode (VGA, NTSC or PAL): the port's screen is VGA's */
void nlInitLibraryDC(int tvmode, int fbmode, int vwait) {
    (void)tvmode;
    (void)fbmode;
    (void)vwait;
    HOST_CRUMB("nlInitLibraryDC");
    nlInitLibrary();
}

void nlInitInterruptDC(void) {
    nlInitInterrupt();
}

/* the interrupts' own stack: the host's interrupts run on the game's */
void nlSetIntrStack(void* stack) {
    (void)stack;
}

/* the way out of the game, back to the console's menu */
void nlExitSystem(void) {
}
