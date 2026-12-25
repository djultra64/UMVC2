/*
 * wasapi_win32.h  The sound's output in WASAPI's exclusive mode (wasapi_win32.c): the game alone on the output, at
 * its smallest period
 */

#ifndef WASAPI_WIN32_H
#define WASAPI_WIN32_H

#include <SDL3/SDL.h>

typedef struct {
    char name[256];         /* the output's */
    int rate, bits;         /* its format: bits a sample, as the device takes them */
    int is_float;
    double period_ms;
} WX_INFO;

/* opens the output by its name (NULL: the system's default) in exclusive mode at a format it takes, 44.1 kHz first:
   1, the samples it wants in SPEC, else 0 with the reason in WHY */
int wx_open(const char* name, SDL_AudioSpec* spec, WX_INFO* info, char* why, int why_size);
/* plays FROM, converting to SPEC's format, from now on; TAP (if not NULL) is given each period's samples as played,
   stereo floats at SPEC's rate, on the output's thread */
void wx_start(SDL_AudioStream* from, void (*tap)(const float* s, int frames));
/* stops it and frees the output */
void wx_close(void);
/* 1 once the output has failed while playing (gone, taken or stopped answering), with the reason in WHY */
int wx_failed(char* why, int why_size);
/* the seconds of sound written to the output and not played yet, by its clock; -1 not known */
double wx_ahead(void);

#endif
