#ifndef STAGE_AUDIO_H
#define STAGE_AUDIO_H
/* Audio of the Capcom vs. SNK 2 stages entered as MvC2's Training stage (host_stage_kind() 1..11):
   their own music (ADX) and stage sound effects (one DTPK pack each), both read from the player's own CvS2 files.
   Nothing here touches game state: music goes to the local music worker, effects to the sound driver's requests
   (which the port already keeps apart from rollback). Everything is silent and harmless when a file is missing. */
#include <stddef.h>
#include <stdint.h>

/* ---- the single swappable file function ------------------------------------------------------------------------
   Every file is read by (game, disc file name) through these two. The default (stage_audio_vfs.c, weak) reads the
   player's CvS2 disc image (or, for tests, the folder $MVC2_CVS2_FILES); an extracted-files layer replaces them by
   defining them strongly. game: "cvs2" (the only one used here). Size is -1 when the file is not there. read returns
   the size or -1. Safe on any thread. */
long stage_audio_vfs_size(const char *game, const char *name);
long stage_audio_vfs_read(const char *game, const char *name, void *buf, long max);
/* where the default looks for the disc image (mods/stages; unset, the one beside the executable) */
void stage_audio_vfs_dir(const char *stages_dir);

/* ---- music ---------------------------------------------------------------------------------------------------- */
enum { STAGE_AUDIO_KINDS = 11, STAGE_AUDIO_MUSIC = 12 };   /* music slots 0..11, see stage_audio_music_stem */

/* The music slot of a stage kind (1..11 = host_stage_kind()). pick chooses the fire stage's track (any counter that the
   caller keeps outside the game state: 0 and 1 give the two tracks); other kinds ignore it. -1 for a bad kind. */
int stage_audio_music_slot(int kind, unsigned pick);
/* Legacy replacement stems for existing installs. The current names live in stage_music.c. */
const char *stage_audio_music_stem(int slot);
/* The disc file that holds it (ADX_ST00.BIN ...), and the slot an alternate falls back to (-1 for none). */
const char *stage_audio_music_file(int slot);
int stage_audio_music_base(int slot);
/* 1 when that slot's ADX is readable through the file function */
int stage_audio_music_present(int slot);

/* An ADX held whole in memory, decoded to 16-bit interleaved PCM at its own rate (the worker resamples).
   It loops inside its own loop points when it has them, else it ends. open takes ownership of buf (malloc'ed). */
typedef struct StageAdx StageAdx;
StageAdx *stage_adx_open(uint8_t *buf, size_t size);
void stage_adx_close(StageAdx *adx);
unsigned stage_adx_rate(const StageAdx *adx);
unsigned stage_adx_channels(const StageAdx *adx);
size_t stage_adx_read(StageAdx *adx, int16_t *out, size_t frames);   /* frames made, fewer only at an end */
void stage_adx_rewind(StageAdx *adx);
/* The music slot's file read and opened, or NULL. Called on the music worker's thread. */
StageAdx *stage_audio_music_open(int slot);

/* ---- stage sound effects --------------------------------------------------------------------------------------
   The stage code calls these with CvS2's own numbers: the 'no' of CpSnd_st_vo_Req / CpSnd_sw_vo_Req /
   CpSnd_st_pan_Req / CpSnd_st_vol_Req, pan 0..15 and vol 0..127 as the original passes them. */
void stage_audio_se_begin(int kind);                         /* at the stage's start: loads SND_STxx into a free port */
void stage_audio_se_end(void);                               /* at its end: stops and frees it */
void host_stage_se(int kind, int no, int pan);               /* CpSnd_st_vo_Req (pan 0) / CpSnd_sw_vo_Req */
void host_stage_se_pan(int kind, int no, int pan);           /* CpSnd_st_pan_Req: a running sound moved */
void host_stage_se_vol(int kind, int no, int vol);           /* CpSnd_st_vol_Req: a running sound's volume */
void host_stage_se_off(int kind);                            /* stg_se_off: the stage's channels silenced */
void stage_audio_set_se_enabled(int on);                     /* a switch (default on): MvC2 itself has no SE option */

/* What it asks of the sound driver, replaceable so a test can listen. The default calls nlsnd* unless the file is built
   with STAGE_AUDIO_NO_NLSND. */
typedef struct {
    int32_t (*seq)(uint32_t request);
    int32_t (*ctl)(uint32_t port, uint32_t midich, uint32_t command, int32_t param);
    int32_t (*pack_load)(const void *pack, int32_t port);
    int32_t (*pack_free)(int32_t port);
} StageAudioSink;
void stage_audio_set_sink(const StageAudioSink *sink);       /* NULL restores the default */

/* pieces exposed for tests */
enum { STAGE_AUDIO_SE_PORT = 0, STAGE_AUDIO_SE_KEY_BASE = 0x50 };
int stage_audio_pack_prepare(uint8_t *pack, size_t size, int stage_type);   /* checks DTPK, remaps its key; 1 if good */
int stage_audio_se_rows(int kind, int no, uint8_t rows[8][8]);              /* the chain of table rows of a sound */
#endif
