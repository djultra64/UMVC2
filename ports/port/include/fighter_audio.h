#ifndef FIGHTER_AUDIO_H
#define FIGHTER_AUDIO_H

/* Sounds of the Capcom vs. SNK 2 fighters (fighter_mods.h), from the player's own files: each one's pack (SND_PL25.BIN,
   SND_PL08.BIN, SND_PL2C.BIN, SND_PL24.BIN) in the sound port of his work, asked for by CvS2's own numbers. His profile's
   FighterSound says which file, table and lines (see vega_audio.h, yun_audio.h and maki_audio.h). Silent and harmless when a file is missing. Sounds never change the
   game's state. work is the index in pl_work. */

/* CpSnd_pl_vo_Req / CpSnd_wk_vo_Req: a number of his CvS2 sound table, effects and voice alike (a frame's code too) */
void host_fighter_se(int work, int no, int pan);
/* An animation frame's sound (the code CvS2 keeps in a frame's se, pl_chr_tbl_sd): 0x3000|n his row n, 0x1000|n a common
   sound, 0xf000|n his speech n. His voice is played here; the result is the MvC2 common sound that goes with it
   (for pl_se_req), -1 for none. */
int host_fighter_frame_se(int work, unsigned code, int pan);
/* What MvC2's shared code does with no frame to say it: his voice for it */
enum { FIGHTER_VOICE_ENTRANCE, FIGHTER_VOICE_WIN, FIGHTER_VOICE_TAUNT, FIGHTER_VOICE_TAG_IN, FIGHTER_VOICE_CALL,
       FIGHTER_VOICE_TAG_OUT, FIGHTER_VOICE_THROWN };
void host_fighter_voice(int work, int what, int pan);
/* 1 when the work's own pack is in the sound RAM, so his requests are heard */
int host_fighter_audio_ready(int work);

/* ---- loading, while a fight loads (src/dc/am_load.c, src/sound.c) ---- */
/* The work's own sound pack, ready to load into a port: his key (FIGHTER_AUDIO_KEY) in place of CvS2's own. Whole with the
   8 MB of sound RAM a game with added fighters starts with (snd.h's host_snd_large), cut down when room (bytes of sound RAM
   the pack may take) is less than that. NULL when there is none: a work that is not
   his, no file, a file that is no sound pack, no room. *size is its length. The memory stays the module's. */
const void* host_fighter_audio_pack(int work, long room, long* size);
/* The room a work's pack may take, in bytes of sound RAM, for the fight being loaded: pack_name[i] is the file of work i's
   MvC2 sound pack and same[i] the first work with that pack (as pack_set takes it) */
long host_fighter_audio_room(int work, const char* const pack_name[6], const unsigned char same[6], int stage_id);
void host_fighter_audio_attach(int work, int port);   /* the pack went to this sound port (-1: none) */
/* MvC2's voice_req for a work that is his: 1 when it was his (so the caller plays nothing of its own), whatever it
   asked; the numbers of his table that answer MvC2's shared requests (knock-out, damage) are played */
int host_fighter_audio_voice(int work, int mvc2_no, int pan, int air);   /* air: he is in the air, a hit's cry is the air one */
void host_fighter_audio_test(unsigned frame);         /* MVC2_FIGHTER_SE, a test run's own requests */
int host_fighter_common_test(void);                   /* MVC2_COMMON_SE: the common sound due this frame, -1 none */

/* ---- pieces, for tests ---- */
/* DOWN: CvS2 packs are about 10 dB louder than MvC2's; 53 steps of 3/16 dB (as the stage packs) brings his voices to the cast's level */
enum { FIGHTER_AUDIO_KEY = 0x70, FIGHTER_AUDIO_DOWN = 53 };
#include <stddef.h>
#include <stdint.h>
int fighter_audio_pack_check(const uint8_t* pack, size_t size);                 /* 1 when it is a pack whose tables hold together */
int fighter_audio_pack_prepare(uint8_t* pack, size_t size, int key, int down);  /* 1 when done */
/* the same for a pack whose own key is source (a profile's source_key); the other calls below that take no profile
   speak of Kyosuke's tables */
int fighter_audio_pack_prepare_from(uint8_t* pack, size_t size, int source, int key, int down);
size_t fighter_audio_pack_reduce(uint8_t* pack, size_t size, size_t room);      /* the new size, 0 when it cannot be made to fit */
size_t fighter_audio_pack_fit(uint8_t* pack, size_t size, size_t room, unsigned (*rank)(unsigned));
/* Sounds of CvS2's common pack (SND_COMN.BIN as it is on the disc) added to a prepared pack: own[i] becomes the sequence
   first + i, on both sides. What the pack had keeps its number, program, wave and level. The new size, 0 (out untouched) when
   anything is not as expected or room (out's bytes) is short. */
enum { FIGHTER_AUDIO_ADD_MAX = 16 };
struct FighterCommon;    /* fighter_roster.h */
size_t fighter_audio_pack_add(const uint8_t* pack, size_t size, const uint8_t* common, size_t common_size,
                              const struct FighterCommon* own, int count, uint8_t* out, size_t room, int* first);
int fighter_audio_row(int no, uint8_t* seq);                                    /* 1 when his number is a sound; its sequence */
int fighter_audio_mvc2_voice(int mvc2_no, int air);                                      /* his number for MvC2's, -1 none */
unsigned fighter_audio_request(int no, int side);                               /* the driver's request word, 0 none */
int fighter_audio_common(int no);                                               /* CvS2 common sound -> MvC2's, -1 none */
int fighter_audio_speech_row(int no);                                           /* pl_speech n -> his row */
void fighter_audio_decode(unsigned code, unsigned r1, unsigned r2, int* common, int* row);   /* a frame's se code */
int fighter_audio_event_row(int what, unsigned r);                              /* FIGHTER_VOICE_* -> his row, r picks of a pair */

#endif
