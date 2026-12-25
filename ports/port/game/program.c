/*
 * program.c  The one name a program's relocatable keeps (PROGRAM: arc_program or dc_program): what the host
 * takes from it, the game's main(), the relocations of its data and the fight's state (PROGRAM_FIGHT)
 */

#include "naomi_host.h"

extern void naomi_main(void);       /* the game's main(), renamed */
extern char span_data_begin[], span_data_end[], span_bss_begin[], span_bss_end[];

#ifdef PROGRAM_FIGHT
extern void PROGRAM_FIGHT(HOST_FIGHT* f);
#define FIGHT PROGRAM_FIGHT
#else
#define FIGHT NULL
#endif

const HOST_PROGRAM PROGRAM = { naomi_main, host_reloc,
                               { span_data_begin, span_data_end, span_bss_begin, span_bss_end }, FIGHT };
