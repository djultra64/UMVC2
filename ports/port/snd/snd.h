/*
 * snd.h  The sound, as the front ends see it
 */

#ifndef SND_H
#define SND_H

#include <stdint.h>
#include <stdio.h>

#define SND_RATE 44100
#define SND_FRAME_US 16683          /* the game's frame at 59.94 Hz, as the board's timer counts it */

int snd_enabled(void);                      /* MVC2_SOUND=0 turns it off */
int snd_frame(const int16_t** out);         /* a frame's stereo samples (about 736), made once a frame */
void snd_close(void);                       /* at the end: MVC2_SNDDBG's timing */
void snd_free(void);                        /* at a restart: the sound RAM given back */
int snd_volume(void);                       /* the player's volume, 0 to 100: umvc2.cfg's volume, else 100 */
void snd_set_volume(int percent);           /* at once, not saved */
void snd_save_volume(int percent);          /* at once, and saved in umvc2.cfg */

/* a frame made on another thread: snd_prepare after the game's frame, then snd_frame there; every sound call
   first calls snd_sync, and fn waits for that frame */
void snd_prepare(void);
void snd_set_frame_us(uint32_t us);         /* before snd_prepare: a longer frame, when the game falls behind */
void snd_set_rate(double fps);              /* the game's frames a second: each frame's sound 1/fps s long */
uint32_t snd_base_us(void);                 /* that frame, in us */
int snd_frame_extra(const int16_t** out);   /* a frame between the game's (no mixer); 0 if it can't be made */
void snd_set_sync(void (*fn)(void));
void snd_sync(void);

/* a call from the game into the sound, from snd_sync at its start to its end at the block's end, so that a front
   end can make frames between the game's while none is under way */
#define SND_CALL() int snd_call_ __attribute__((cleanup(snd_call_end), unused)) = snd_call_begin()
void snd_set_calls(void (*begin)(void), void (*end)(void));
int snd_call_begin(void);
void snd_call_end(int* call);

/* the game's calls at a frame's start (the music player's), run on that thread after the frame it is making;
   fn gives 0 when the caller must run them */
typedef void (*SND_WORK)(int a, int b);
void snd_set_defer(int (*fn)(SND_WORK work, int a, int b));
int snd_defer(SND_WORK work, int a, int b);
int32_t snd_stream_request(uint32_t request);   /* a stream's request to the driver, whatever frame the game is in */

/* Music from snd_prepare on the game's thread. Return the number of leading stereo
   frames from user tracks so the output can catch peaks when mixed with the AICA. */
typedef int (*SND_MIXER)(int16_t* buf, int n);
void snd_set_mixer(SND_MIXER fn);
/* Sum up to 2048 stereo frames with peak protection. Zero frames resets the envelope. */
void snd_mix_local(int16_t* effects, const int16_t* music, int frames);

/* The chip and driver support both 2 MiB (DC) and 8 MiB (NAOMI). Local
   additions need the latter to play complete banks on both teams. Keep
   the original budget for stock teams and the game's memory log. */
int host_snd_large(void);
int32_t host_snd_room(void);
void host_snd_additions(int on);
int32_t host_snd_port_size(int32_t port);
int host_snd_port_matches(int32_t port, uint32_t id, uint32_t size);

uint8_t* snd_sh4_ptr(uint32_t sh4_addr);
void snd_sh4_written(uint32_t sh4_addr, uint32_t size);     /* after a write through snd_sh4_ptr */

#endif
