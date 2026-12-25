/*
 * dc_adx.c  CRI's ADX player, the Dreamcast's music from the disc: one player, decoded a frame at a time on the
 * game's thread and mixed after the AICA. The game only waits on it, so what it reads back changes no frame.
 */

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "frame_log.h"
#include "adx.h"
#include "naomi_host.h"
#include "naomi_state.h"
#include "shinobi.h"
#include "snd.h"
#include "stage_audio.h"
#include "stage_mods.h"
#include "stage_music.h"

#ifndef __linux__
/* Other targets keep native music until their streaming back end is available. */
#define stage_music_start(target) ((void)(target))
#define stage_music_stop() ((void)0)
#define stage_music_read(buf, n, local) 0
#define stage_music_expected() 0
#define stage_music_has(target) 0
#endif

#define ADX_SECTORS 16
#define ADX_BUF (ADX_SECTORS * GDD_SCT_SIZE)
#define ADX_BLOCK 18            /* a channel's 32 samples: a 16-bit scale and 16 bytes of 4-bit deltas */

Sint32 gdFsSeek(GDFS gd, Sint32 offset, Sint32 origin);    /* dc_gd.c */
GDFS dc_gd_open_host(const char* fname);

struct _adx_talk {
    Sint32 vol;                 /* 0.1 dB steps, 0 the file's own level */
    Sint32 fade;                /* same scene volume without the native disc trim */
    Sint32 stat;
    Sint32 pause;
    GDFS gd;
    uint32_t size;
    int ch;
    uint32_t rate;
    uint32_t total;             /* samples a channel */
    int loop;
    uint32_t loop_start, loop_end;
    uint32_t data;              /* the first block */
    int32_t coef1, coef2;
    int32_t hist[2][2];
    int16_t dec[2][32];
    uint32_t sample;            /* the next sample to decode */
    int dec_left;
    uint32_t step, frac;        /* the file's rate against the output's, 16.16 */
    int16_t out[2];
    uint8_t buf[ADX_BUF];
    uint32_t buf_off, buf_len;  /* the file's bytes in buf */
    char name[32];
};

static struct _adx_talk player;

/* what the game asked of the player, in the rollback state. A frame run again asks it again: a start already heard
   isn't started again, and the player follows the rest at the next frame not run again (dc_adx_settle) */
static struct {
    Sint32 vol, fade, pause;
    uint32_t starts, frame;
    int on, pending, target;
    char name[32];
} want = { .pending = -1, .target = -1 };

/* Only the logical request above is restored. The decoder, files and
   playback cursor belong to this machine, including in direct play. */
static struct {
    uint32_t starts, frame;
    int on, target, ranking;
    char name[32];
} heard;
static int title_music;
/* Sample offsets relative to the start of the title announcement. ADX_OPEN
   contains the voice at 28.53 s. The first line ends just before the subtitle. */
enum { TITLE_CUE = 2853 * SND_RATE / 100, TITLE_NAME = 29 * SND_RATE / 10, TITLE_FADE = 6 * SND_RATE };
static int title_position;

/* The fire stage's two tracks take turns, a match each. Outside the game state: no random number of the game's, and
   frames run again keep the track in want. */
static unsigned host_pick;

/* The ranking browser shares the disc menu stream. Leave it running, switching the
   local track only when a replacement exists. Invalid files fall back to the menu. */
void host_ranking_music(int open) {
    if (board_resim || !heard.on || heard.target != STAGE_MUSIC_MENU || !snd_enabled()) return;
    int ranking = open && stage_music_has(STAGE_MUSIC_RANKING);
    if (ranking == heard.ranking) return;
    heard.ranking = ranking;
    stage_music_start(ranking ? STAGE_MUSIC_RANKING : STAGE_MUSIC_MENU);
}

/* Capture the request before alternate stages map to the same disc file. A CvS2 stage is fought as stage 11
   (Training), which asks for request 11: it gets its own track's slot. Netplay has no such stage (kind 0). */
void host_music_request(int request) {
    switch (request) {
    case 20: want.pending = STAGE_MUSIC_CREDITS; break;
    case 22: want.pending = STAGE_MUSIC_SELECT; break;
    case 26: want.pending = STAGE_MUSIC_RANKING; break;   /* table with the top team */
    case 27: want.pending = STAGE_MUSIC_RESULTS; break;   /* the player's place after a game */
    case 28: want.pending = STAGE_MUSIC_MENU; break;
    default: want.pending = request >= 0 && request < STAGE_MUSIC_TITLE ? request : -1; break;
    }
    int kind = request == STAGE_MOD_BASE ? host_stage_kind() : 0;
    if (kind <= 0) return;
    unsigned pick = host_pick;
    if (kind == 10) pick = board_resim ? host_pick - 1 : host_pick++;    /* run again: the track already picked */
    int slot = stage_audio_music_slot(kind, pick);
    if (slot >= 0) want.pending = STAGE_MUSIC_CVS2 + slot;
}

/* The opening and the animated title share one local track, over the disc's stream and voice cues. Start cuts both:
   the interactive title has only its announcement, as on the disc. */
void host_title_music(void) {
    if (board_resim || !snd_enabled() || title_music) return;
    stage_music_start(STAGE_MUSIC_TITLE);
    title_position = -TITLE_CUE;
    title_music = 1;
}

static uint32_t be16(const uint8_t* p) {
    return (uint32_t)p[0] << 8 | p[1];
}

static uint32_t be32(const uint8_t* p) {
    return be16(p) << 16 | be16(p + 2);
}

/* the file's bytes at off (n of them, n at most a sector), read in when they are not in the buffer */
static const uint8_t* bytes_at(ADXT p, uint32_t off, uint32_t n) {
    if (off < p->buf_off || off + n > p->buf_off + p->buf_len) {
        uint32_t sct = off / GDD_SCT_SIZE;
        gdFsSeek(p->gd, (Sint32)sct, 0);
        gdFsRead(p->gd, ADX_SECTORS, p->buf);
        p->buf_off = sct * GDD_SCT_SIZE;
        p->buf_len = ADX_BUF;
    }
    return p->buf + (off - p->buf_off);
}

static void close_files(ADXT p) {
    if (p->gd != NULL) {
        gdFsClose(p->gd);
        p->gd = NULL;
    }
}

static void stop(ADXT p) {
    close_files(p);
    p->stat = ADXT_STAT_STOP;
}

/* the game thread's stop: the sound thread off the player before its files are closed */
static void halt(ADXT p) {
    stop(p);
}

/* the file played to its end; with MVC2_ADX_FILL closed on the game's thread after */
static void end_file(ADXT p) {
    stop(p);
    p->stat = ADXT_STAT_PLAYEND;
}

/* decodes the 32 samples from sample on (a multiple of 32) */
static void decode_block(ADXT p) {
    uint32_t block = p->sample / 32;
    const uint8_t* b = bytes_at(p, p->data + block * ADX_BLOCK * (uint32_t)p->ch, ADX_BLOCK * (uint32_t)p->ch);
    int c, i;
    for (c = 0; c < p->ch; c++, b += ADX_BLOCK) {
        int32_t scale = (int32_t)(be16(b) & 0x1FFF) + 1;
        int32_t h1 = p->hist[c][0], h2 = p->hist[c][1];
        for (i = 0; i < 32; i++) {
            int n = b[2 + i / 2] >> (i & 1 ? 0 : 4) & 15;
            int32_t s = (n >= 8 ? n - 16 : n) * scale + (p->coef1 * h1 >> 12) + (p->coef2 * h2 >> 12);
            s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
            p->dec[c][i] = (int16_t)s;
            h2 = h1;
            h1 = s;
        }
        p->hist[c][0] = h1;
        p->hist[c][1] = h2;
    }
    p->dec_left = 32 - (int)(p->sample & 31);
}

/* the next sample of each channel; 0 when the file has ended */
static int next_sample(ADXT p) {
    int i;
    if (p->loop && p->sample >= p->loop_end) {
        p->sample = p->loop_start;
        p->dec_left = 0;
    }
    if (p->sample >= p->total) {
        end_file(p);
        return 0;
    }
    if (p->dec_left == 0) {
        uint32_t want = p->sample;
        p->sample &= ~31u;
        decode_block(p);
        p->sample = want;
    }
    i = (int)(p->sample & 31);
    p->out[0] = p->dec[0][i];
    p->out[1] = p->dec[p->ch - 1][i];
    p->sample++;
    p->dec_left--;
    return 1;
}

static void mix_disc(int16_t* buf, int n) {
    static Sint32 g_vol = 0;
    static int32_t g = 32768;
    ADXT p = &player;
    int i, c;
    if (p->stat != ADXT_STAT_PLAYING || p->pause) {
        return;
    }
    if (p->vol != g_vol) {
        g_vol = p->vol;
        g = (int32_t)(32768.0 * pow(10.0, g_vol / 200.0));
    }
    for (i = 0; i < n; i++) {
        p->frac += p->step;
        while (p->frac >= 0x10000) {
            p->frac -= 0x10000;
            if (!next_sample(p)) {
                return;
            }
        }
        for (c = 0; c < 2; c++) {
            int32_t s = p->out[c] * g >> 15;
            buf[i * 2 + c] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
        }
    }
}

/* Advance the disc player, including its status, loop and file reads.
   Leave the native mix available if the catalog has no playable candidates.
   While a replacement buffers, keep only the AICA voices and effects which
   snd_frame mixes separately. */
static int adx_mix(int16_t* buf, int n) {
    if (player.pause) return 0;
    int playing = player.stat == ADXT_STAT_PLAYING;
    mix_disc(buf, n);
    /* End of the disc stream changes its game-visible status. Only a
       scene stop or a new request ends a replacement that is still looping. */
    if (!title_music && (!heard.on || heard.target < 0 || (!playing && !stage_music_expected()))) return 0;
    int local = 0;
    int got = stage_music_read(buf, n, &local);
    int position = title_position;
    if (title_music) {
        /* The disc already includes the announcement. Restore the standalone
           Press Start cue only when a local track replaces that mix. */
        if (position < 0 && position + n >= 0 && stage_music_expected()) {
            snd_stream_request(0x07402abf); /* center pack 7, as in ex_se_req */
            snd_stream_request(0x00013ea9); /* SE_SYUK, sequence 1 */
        }
        title_position += n;
    }
    if (got < n && stage_music_expected())
        memset(buf + got * 2, 0, (size_t)(n - got) * 2 * sizeof *buf);
    if (got <= 0) return 0;
    /* All custom tracks use the same trim. A failed file may hand off to
       a CvS2 disc track in the same buffer, restoring the disc's own gain. */
    enum { CUSTOM_TRIM = 40 };  /* tenths of a decibel */
    int32_t gain = (int32_t)(32768.0 * pow(10.0, (player.fade - CUSTOM_TRIM) / 200.0));
    for (int i = 0; i < got; ++i) {
        if (i == local) gain = (int32_t)(32768.0 * pow(10.0, player.vol / 200.0));
        int32_t level = gain;
        if (title_music && position + i > TITLE_NAME) {
            int left = TITLE_NAME + TITLE_FADE - position - i;
            level = left > 0 ? (int32_t)((int64_t)gain * left / TITLE_FADE) : 0;
        }
        for (int c = 0; c < 2; ++c) {
            int32_t sample = (int32_t)(((int64_t)buf[2 * i + c] * level) >> 15);
            buf[2 * i + c] = (int16_t)(sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample);
        }
    }
    return local;
}

/* the header: the format, the predictor's coefficients from the cutoff, the loop */
static int parse_header(ADXT p, const uint8_t* h) {
    double z, a, b, c;
    if (be16(h) != 0x8000 || h[4] != 3 || h[5] != ADX_BLOCK || h[6] != 4 || h[7] < 1 || h[7] > 2) {
        return 0;
    }
    p->data = be16(h + 2) + 4;
    p->ch = h[7];
    p->rate = be32(h + 8);
    p->total = be32(h + 12);
    z = cos(2.0 * M_PI * be16(h + 16) / p->rate);
    a = M_SQRT2 - z;
    b = M_SQRT2 - 1.0;
    c = (a - sqrt((a + b) * (a - b))) / b;
    p->coef1 = (int32_t)floor(c * 8192.0);
    p->coef2 = (int32_t)floor(c * c * -4096.0);
    p->loop = h[0x12] == 3 && be32(h + 0x18) != 0;
    p->loop_start = be32(h + 0x1C);
    p->loop_end = be32(h + 0x24);
    if (p->loop && (p->loop_end > p->total || p->loop_start >= p->loop_end)) {
        p->loop = 0;
    }
    p->step = (uint32_t)(((uint64_t)p->rate << 16) / SND_RATE);
    return 1;
}

static int open_header(ADXT p) {
    return parse_header(p, bytes_at(p, 0, GDD_SCT_SIZE));
}

static void start_log(ADXT p) {
    if (getenv("MVC2_SNDLOG")) {
        host_log("adx: %s, %u Hz, %d channels, %u samples, loop %d %u-%u (frame %u)", p->name, p->rate, p->ch,
                 p->total, p->loop, p->loop_start, p->loop_end, host_frame());
    }
}

void ADXT_Init(void) {
    stage_music_stop();
    snd_set_mixer(adx_mix);
}

void ADXT_Finish(void) {
    stage_music_stop();
    heard.on = 0;
    title_music = 0;
    halt(&player);
}

ADXT ADXT_Create(Sint32 maxnch, void* work, Sint32 worksize) {
    (void)maxnch;
    (void)work;
    (void)worksize;
    return &player;
}

void ADXT_SetAutoRcvr(ADXT adxt, Sint32 rmode) {
    (void)adxt;
    (void)rmode;
}

void ADXT_ExecServer(void) {
}

Sint32 ADXT_GetStat(ADXT adxt) {
    return adxt != NULL ? adxt->stat : ADXT_STAT_STOP;
}

Sint32 ADXT_IsIbufSafety(ADXT adxt) {
    (void)adxt;
    return 1;
}

void ADXT_Pause(ADXT adxt, Sint32 sw) {
    if (adxt != NULL) {
        want.pause = sw;
        if (!board_resim) adxt->pause = sw;
    }
}

/* the file opened and its header read with the player stopped, so with the sound thread off it */
static void ADXT_StartFname_body(ADXT adxt, char* fname);
static void play_request(ADXT adxt) {
    title_music = 0;
    if (want.target >= 0 && snd_enabled()) stage_music_start(want.target);
    else stage_music_stop();
    ADXT_StartFname_body(adxt, want.name);
    heard.starts = want.starts;
    heard.frame = want.frame;
    heard.target = want.target;
    heard.ranking = 0;
    heard.on = 1;
    memcpy(heard.name, want.name, sizeof heard.name);
}

void ADXT_StartFname(ADXT adxt, char* fname) {
    uint64_t t = fl_now();
    if (adxt == NULL) {
        return;
    }
    want.starts++;
    want.on = 1;
    want.pause = 0;
    memset(want.name, 0, sizeof want.name);
    snprintf(want.name, sizeof want.name, "%s", fname);
    want.frame = host_frame();
    want.target = want.pending;
    want.pending = -1;
    if (!board_resim) play_request(adxt);
    fl.adx_ns += fl_now() - t;
}

static void ADXT_StartFname_body(ADXT adxt, char* fname) {
    if (adxt == NULL) {
        return;
    }
    halt(adxt);
    if (!snd_enabled()) {
        return;
    }
    snprintf(adxt->name, sizeof adxt->name, "%s", fname);
    adxt->buf_off = adxt->buf_len = 0;
    if ((adxt->gd = dc_gd_open_host(fname)) == NULL) {
        return;
    }
    if (!open_header(adxt)) {
        host_log("adx: %s is not a 4-bit ADX file", fname);
        halt(adxt);
        return;
    }
    memset(adxt->hist, 0, sizeof adxt->hist);
    adxt->sample = 0;
    adxt->dec_left = 0;
    adxt->frac = 0;
    adxt->out[0] = adxt->out[1] = 0;
    adxt->pause = 0;
    adxt->stat = ADXT_STAT_PLAYING;
    start_log(adxt);
}

void ADXT_Stop(ADXT adxt) {
    uint64_t t = fl_now();
    if (adxt != NULL) {
        want.on = 0;
        want.pending = want.target = -1;
        if (board_resim) return;
        heard.on = 0;
        title_music = 0;
        stage_music_stop();
        if (adxt->stat == ADXT_STAT_PLAYING && getenv("MVC2_SNDLOG")) {
            host_log("adx: stopped at sample %u (frame %u)", adxt->sample, host_frame());
        }
        halt(adxt);
    }
    fl.adx_ns += fl_now() - t;
}

void host_music_volume(ADXT adxt, Sint32 vol, Sint32 fade) {
    if (adxt != NULL) {
        want.vol = vol;
        want.fade = fade;
        if (!board_resim) {
            adxt->vol = vol;
            adxt->fade = fade;
        }
    }
}

void ADXT_SetOutVol(ADXT adxt, Sint32 vol) {
    host_music_volume(adxt, vol, vol);
}

Sint32 ADXT_GetOutVol(ADXT adxt) {
    return adxt != NULL ? want.vol : 0;
}

void dc_adx_state(STATE_ADD add) {
    add(&want, sizeof want, "adx");
}

/* after frames run again: the song they left playing (from its start), or none, and their volume */
void dc_adx_settle(void) {
    if (want.on) {
        if (!heard.on || heard.starts != want.starts || heard.frame != want.frame ||
            heard.target != want.target || strcmp(heard.name, want.name) != 0) {
            play_request(&player);
        }
    } else if (heard.on) {
        stage_music_stop();
        halt(&player);
        heard.on = 0;
    }
    player.vol = want.vol;
    player.fade = want.fade;
    player.pause = want.pause;
}
