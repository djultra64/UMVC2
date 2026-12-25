#ifndef MVC2_STAGE_MUSIC_H
#define MVC2_STAGE_MUSIC_H

#include <stdint.h>

enum {
    STAGE_MUSIC_TITLE = 19,
    STAGE_MUSIC_MENU,
    STAGE_MUSIC_SELECT,
    STAGE_MUSIC_RESULTS,
    STAGE_MUSIC_RANKING,
    STAGE_MUSIC_CREDITS,
    STAGE_MUSIC_CVS2,      /* the Capcom vs. SNK 2 stages' 12 slots, stage_audio_music_slot() */
    STAGE_MUSIC_TARGETS = STAGE_MUSIC_CVS2 + 12,
    STAGE_MUSIC_FORMATS = 3
};

/* The options screen reads the exact same lowercase names and formats as the loader. */
const char* stage_music_stem(int target);
const char* stage_music_extension(int format);

/* The consumer calls these on one thread. Init takes the absolute path to mods/music; the folder beside it,
   mods/stages, is where the CvS2 stages' own music is looked for (stage_audio_vfs.c). */
void stage_music_init(const char* music_dir);
void stage_music_start(int target);
void stage_music_stop(void);
void stage_music_finish(void);

/* True while this command has a local candidate, including initial buffering
   and silence after the title track finishes.
   A missing or exhausted list of files leaves the running disc audible. */
int stage_music_expected(void);
int stage_music_has(int target);

/* Read up to frames interleaved stereo frames at 44.1 kHz without waiting for the worker.
   local_frames counts the leading frames from user files. Any remaining frames are CvS2 disc audio. */
int stage_music_read(int16_t* stereo, int frames, int* local_frames);

#endif
