/*
 * osc.h  The fight's state sent over UDP as OSC (osc.c, OSC.md), with -DMVC2_OSC=ON.
 */
#ifndef MVC2_OSC_H
#define MVC2_OSC_H

void osc_init(void);    /* the socket, when umvc2.cfg's osc or MVC2_OSC names a host (after the start) */
void osc_update(void);  /* after each frame of the game */
int osc_on(void);       /* sending */
void osc_close(void);

#endif
