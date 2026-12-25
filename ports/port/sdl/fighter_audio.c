/* Sounds of the Capcom vs. SNK 2 fighters (see fighter_audio.h). A fighter's own sound pack (a DTPK pack, the format of
   MvC2's character packs and of CvS2's stage packs) is read from the player's files while the fight loads, made safe
   to share the sound RAM with MvC2's packs, and kept in the sound port of his work. Where any of these fighters is
   installed the sound RAM is the NAOMI's 8 MB (host_snd_large), which holds six whole packs. Requests are CvS2's own
   numbers, turned into the driver's request the way CvS2's sound_req does. No game data here: only the numbers of the table. */
#include "fighter_audio.h"
#include "fighter_mods.h"
#include "maki_audio.h"
#include "vega_audio.h"
#include "yun_audio.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef FIGHTER_AUDIO_NO_NLSND
#include "dc_vfs.h"
#include "snd.h"
#include "stage_mods.h"
int32_t nlsndSeqRequest(uint32_t request);
int32_t nlsndControlChange(uint32_t pack, uint32_t midich, uint32_t command, int32_t param);
void host_log(const char* fmt, ...);
#endif

#define PACK_MAX (1024L * 1024)
enum { RAW_BASE = 0x4000, SE_ROWS = 72, NONE = 0xff, KEY_FROM = 0x25, SIDE_BASE = 0xa9, MIDICH = 16, CC_PAN = 0x2ab0 };
/* a wave entry's first word: the address in the low 23 bits; the format (16-bit, 8-bit, ADPCM) and the loop bit above */
enum { WAVE_AT = 0x7fffff };

/* CvS2's table for fighter 37 (pl37_se_tbl): the sequence each number asks of the pack. The key, port, channel (16),
   volume (the pack's own) and pan (the one asked for) are the same in every row, and no row chains to another. */
static const uint8_t se_seq[SE_ROWS] = {
    0x00, 0x01, 0x02, 0x03, 0x19, 0x0a, 0x04, 0x05, 0x04, 0x05, 0x06, 0x07, 0x08, 0x07, 0x09, 0x0d, 0x11, 0x12,
    0x0f, 0x10, 0x19, 0x19, 0x23, 0x18, 0x13, 0x14, 0x15, 0x0b, 0x0c, 0x16, 0x17, 0x22, 0x24, 0x25, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x2b, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x2c, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x1a, 0x1b,
    0x1c, NONE, 0x0e, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x23, 0x04, 0x07, 0x0d, 0x0b, 0x0c, 0x19, 0x2d,
};

/* What MvC2's shared code asks of a fighter's own bank (voice_req), as his CvS2 number: his knock-out cry, the two
   damage cries, and the stop MvC2 sends after a hit. Every other number is the character's own move voice and is
   left to the move. */
static int from_mvc2(int no) {
    switch (no) {
    case 0: return 0;       /* knock-out */
    case 1: return 1;       /* damage */
    case 2: return 2;
    case 42: return 54;     /* the stop after a hit: all of his voice and sound */
    }
    return -1;
}

/* ---- the pack ---- */

static uint32_t rd32(const uint8_t* p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

static void wr32(uint8_t* p, uint32_t v) {
    memcpy(p, &v, 4);
}

/* where things are in a DTPK pack: its sequence table (keys and commands), the velocity curves, the programs (64 bytes
   each, a wave's number at byte 2) and the wave table (a count less one, then 16 bytes each: address with flags above its
   23 bits, loop points, 0, length) */
typedef struct {
    uint32_t size, seq, curves, prog, wave, waves, progs, data;
} Pack;

static int parse(const uint8_t* p, size_t size, Pack* k) {
    uint32_t n, i, first = 0xffffffffu;
    memset(k, 0, sizeof *k);
    if (!p || size < 0x100 || size > 0x7fffffffu || memcmp(p, "DTPK", 4) != 0) return 0;
    k->size = rd32(p + 8);
    k->curves = rd32(p + 0x28);
    k->seq = rd32(p + 0x2c);
    k->prog = rd32(p + 0x30);
    k->wave = rd32(p + 0x3c);
    if (k->size < 0x100 || k->size > size || (k->size & 3)) return 0;
    if (k->seq < 0x40 || k->seq > k->size - 16) return 0;
    n = p[k->seq] + 1u;
    if (k->seq + 4 + 4 * n > k->size) return 0;
    for (i = 0; i < n; i++) {
        const uint8_t* e = p + k->seq + 4 + 4 * i;
        if (e[3] != SIDE_BASE && e[3] != SIDE_BASE + 1) return 0;
    }
    if (k->prog < 0x40 || k->prog > k->size || k->wave < k->prog + 0x50 || k->wave > k->size - 20) return 0;
    if ((k->wave - k->prog - 0x50) % 64 != 0) return 0;
    k->progs = (k->wave - k->prog - 0x50) / 64;
    k->waves = rd32(p + k->wave) + 1u;
    if (k->progs == 0 || k->progs > 512 || k->waves < 2 || k->waves > 255 || k->wave + 4 + 16ull * k->waves > k->size) return 0;
    for (i = 0; i < k->waves; i++) {
        const uint8_t* w = p + k->wave + 4 + 16 * i;
        uint32_t at = rd32(w) & WAVE_AT, len = rd32(w + 12);
        if (len == 0 || at < k->wave + 4 + 16 * k->waves || at > k->size || len > k->size - at) return 0;
        if (at < first) first = at;
    }
    k->data = first;
    return 1;
}

int fighter_audio_pack_check(const uint8_t* pack, size_t size) {
    Pack k;
    return parse(pack, size, &k);
}

/* the key moved off the one MvC2's own pack of that number answers to, and the level fitted to MvC2's cast */
int fighter_audio_pack_prepare_from(uint8_t* p, size_t size, int source, int key, int down) {
    Pack k;
    uint32_t i, n, count;
    if (!parse(p, size, &k) || key < 0x40 || key > 0xff) return 0;
    n = p[k.seq] + 1u;
    for (i = 0; i < n; i++)
        if (p[k.seq + 6 + 4 * i] != source) return 0;
    for (i = 0; i < n; i++) p[k.seq + 6 + 4 * i] = (uint8_t)key;
    /* the velocity curves (a count less one, 128 levels each): their steps are 3/16 dB */
    if (down > 0 && k.curves >= 0x40 && k.curves < k.size - 4) {
        count = rd32(p + k.curves);
        if (count < 16 && k.curves + 4 + 128ull * (count + 1) <= k.size)
            for (uint8_t *v = p + k.curves + 4, *end = v + 128 * (count + 1); v < end; v++) *v = *v > down ? (uint8_t)(*v - down) : 0;
    }
    return 1;
}

int fighter_audio_pack_prepare(uint8_t* p, size_t size, int key, int down) {
    return fighter_audio_pack_prepare_from(p, size, KEY_FROM, key, down);
}

typedef struct {
    uint32_t len;
    unsigned rank;
    uint8_t idx;
} WaveRef;

static int by_rank(const void* a, const void* b) {
    const WaveRef *x = a, *y = b;
    if (x->rank != y->rank) return x->rank < y->rank ? -1 : 1;
    return x->len != y->len ? (x->len < y->len ? -1 : 1) : (int)x->idx - (int)y->idx;
}

/* Keep shorter waves first within each rank. Programs whose wave does not fit play the
   pack's smallest wave (silence in the CvS2 packs) instead. The tables stay where they are, only the waves move up.
   Returns the new size (the pack is rewritten in place), or 0 when even the shortest waves do not fit. */
size_t fighter_audio_pack_fit(uint8_t* p, size_t size, size_t room, unsigned (*rank)(unsigned)) {
    Pack k;
    WaveRef w[256];
    uint8_t keep[256], *copy;
    uint32_t i, at, total, silent = 0;
    if (!parse(p, size, &k)) return 0;
    if (k.size <= room) return k.size;
    room &= ~(size_t)3;
    for (i = 0; i < k.waves; i++) {
        const uint8_t* e = p + k.wave + 4 + 16 * i;
        w[i].len = rd32(e + 12);
        w[i].rank = rank ? rank(i) : 0;
        if (w[i].len < w[silent].len) silent = i;
        w[i].idx = (uint8_t)i;
    }
    w[silent].rank = 0;
    qsort(w, k.waves, sizeof w[0], by_rank);
    memset(keep, 0, sizeof keep);
    total = k.data;
    if (total + w[0].len > room) return 0;
    for (i = 0; i < k.waves; i++)
        if (total + w[i].len <= room) {
            total += w[i].len;
            keep[w[i].idx] = 1;
        }
    copy = malloc(k.size);
    if (!copy) return 0;
    memcpy(copy, p, k.size);
    at = k.data;
    for (i = 0; i < k.waves; i++) {
        uint8_t* e = copy + k.wave + 4 + 16 * i;
        uint32_t src = rd32(p + k.wave + 4 + 16 * i) & WAVE_AT, flags = rd32(p + k.wave + 4 + 16 * i) & ~(uint32_t)WAVE_AT,
                 len = rd32(p + k.wave + 4 + 16 * i + 12);
        if (keep[i]) {
            memcpy(copy + at, p + src, len);
            wr32(e, flags | at);
            at += len;
        }
    }
    for (i = 0; i < k.waves; i++)
        if (!keep[i]) {   /* a dropped wave's entry is the silent one's, as is any program that plays it */
            uint8_t* e = copy + k.wave + 4 + 16 * i;
            memcpy(e, copy + k.wave + 4 + 16 * silent, 16);
        }
    for (i = 0; i < k.progs; i++) {
        uint8_t* b = copy + k.prog + 0x50 + 64 * i + 2;
        if (*b < k.waves && !keep[*b]) *b = (uint8_t)silent;
    }
    memset(copy + at, 0, (4 - (at & 3)) & 3);
    at = (at + 3) & ~3u;
    wr32(copy + 8, at);
    memcpy(p, copy, at);
    memset(p + at, 0, size - at);
    free(copy);
    return at;
}

size_t fighter_audio_pack_reduce(uint8_t* p, size_t size, size_t room) {
    return fighter_audio_pack_fit(p, size, room, NULL);
}

/* ---- sounds of CvS2's common pack, added to a fighter's ---- */

enum { COMMON_KEY = 0x32, HEAD = 0x60, PROG_HEAD = 0x50, PROG = 64, NOTE = 6, GROUP_UP = 0x60 };

/* A program record of the kind copied: a plain one-shot, one wave, no envelope or filter. 0 its own number, 2 the wave,
   10 and 11 the pitch, 34 and 35 the exclusive group; every other byte has to be this. */
static const uint8_t one_shot[PROG] = {
    0, 0x80, 0, 1, 0, 0, 0x80, 0x0f, 0xff, 0xff, 0, 0, 0x1f, 0, 0x1f, 0, 0, 0, 0xfd, 7, 0xfd, 7, 0xfd, 7, 0xfd, 0x27,
    [33] = 0x7f, [49] = 0x80,
};

typedef struct {
    uint8_t velocity, record[PROG], wave[16];
} Shot;

static uint32_t rd16(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8;
}

/* the tables lie in the file's order with nothing unknown to move: where the wave table ends */
static uint32_t plain_pack(const uint8_t* p, const Pack* k) {
    uint32_t end = k->wave + 4 + 16 * k->waves;
    if (k->seq < HEAD || k->prog <= k->seq || ((k->seq | k->prog | k->wave) & 3) || k->data < end) return 0;
    if (rd32(p + 0x20) >= k->seq || rd32(p + 0x24) >= k->seq || k->curves >= k->seq) return 0;
    for (uint32_t i = 0x34; i < HEAD; i += 4)
        if (i != 0x3c && rd32(p + i)) return 0;
    /* one table of programs, each a note */
    if (rd32(p + k->prog) != 2 || rd32(p + k->prog + 4) || rd32(p + k->prog + 8) != 0x10 || rd32(p + k->prog + 12)) return 0;
    return rd16(p + k->prog + 0x10) == k->progs - 1 ? end : 0;
}

/* the list of sounds (a count less one, then an offset each) behind a side's entry of a key: its place, 0 none */
static uint32_t sound_list(const uint8_t* p, const Pack* k, int key, int side) {
    for (uint32_t i = 0; i <= p[k->seq]; i++) {
        const uint8_t* e = p + k->seq + 4 + 4 * i;
        uint32_t at = k->seq + rd16(e);
        if (e[2] != key || e[3] != SIDE_BASE + side) continue;
        return at < k->prog - 4 && at + 4 + 4 * (p[at] + 1u) <= k->prog ? at : 0;
    }
    return 0;
}

/* one sound of the common pack, only when it is a single note of a plain one-shot program */
static int shot_get(const uint8_t* p, const Pack* k, int side, int no, Shot* s) {
    uint32_t list = sound_list(p, k, COMMON_KEY, side), at, prog, end;
    const uint8_t *e, *r;
    if (!list || no > p[list]) return 0;
    at = rd32(p + list + 4 + 4 * (uint32_t)no);
    if (at == 0 || at > k->prog - k->seq || k->prog - k->seq - at < NOTE) return 0;
    e = p + k->seq + at;
    if (e[0] != 0xc0 || e[1] != 0xdf || e[2] > 127 || e[3] == 0 || e[3] > 127 || (e[4] & 0xfe) != 0x80 || e[5] != 0xff) return 0;
    prog = e[2] | (uint32_t)(e[4] & 1) << 7;
    if (prog >= k->progs) return 0;
    r = p + k->prog + PROG_HEAD + PROG * prog;
    for (int i = 1; i < PROG; i++)
        if (i != 2 && i != 10 && i != 11 && i != 34 && i != 35 && r[i] != one_shot[i]) return 0;
    if (r[2] >= k->waves || (r[34] ? r[34] != 0x81 || !r[35] || r[35] >= 0x100 - GROUP_UP : r[35])) return 0;
    s->velocity = e[3];
    memcpy(s->record, r, PROG);
    memcpy(s->wave, p + k->wave + 4 + 16 * r[2], 16);
    /* 4-bit ADPCM, not looped, its last sample inside its data */
    end = rd16(s->wave + 6);
    return (rd32(s->wave) & ~(uint32_t)WAVE_AT) == 0x03000000 && rd32(s->wave + 8) == 0 && end && end <= 2 * rd32(s->wave + 12);
}

size_t fighter_audio_pack_add(const uint8_t* pack, size_t size, const uint8_t* common, size_t common_size,
                              const FighterCommon* own, int count, uint8_t* out, size_t room, int* first) {
    Pack k, c;
    Shot shot[2][FIGHTER_AUDIO_ADD_MAX];
    uint8_t wave_no[2 * FIGHTER_AUDIO_ADD_MAX];
    const uint8_t* wave_of[2 * FIGHTER_AUDIO_ADD_MAX];
    uint32_t old[2], list[2], end, waves = 0, notes, add, prog, wave, data, total, at;
    int side, i, w, key;
    if (!own || !out || count < 1 || count > FIGHTER_AUDIO_ADD_MAX || size > WAVE_AT || common_size > WAVE_AT) return 0;
    if (!parse(pack, size, &k) || !parse(common, common_size, &c) || !(end = plain_pack(pack, &k)) || !plain_pack(common, &c)) return 0;
    if (pack[k.seq] != 1 || k.progs + 2 * (uint32_t)count > 128) return 0;      /* a note's program number has 7 bits */
    key = pack[k.seq + 6];
    for (side = 0; side < 2; side++)
        if (!(old[side] = sound_list(pack, &k, key, side))) return 0;
    if (pack[old[0]] != pack[old[1]] || pack[old[0]] + 1 + count > 255) return 0;
    for (i = 0; i < (int)k.progs; i++)                                          /* the new groups are nobody's */
        if (pack[k.prog + PROG_HEAD + PROG * i + 35] >= GROUP_UP) return 0;
    for (side = 0; side < 2; side++)
        for (i = 0; i < count; i++) {
            Shot* s = &shot[side][i];
            if (own[i].velocity > 127 || !shot_get(common, &c, side, own[i].number, s)) return 0;
            if (own[i].velocity) s->velocity = own[i].velocity;
            for (w = 0; w < (int)waves && memcmp(wave_of[w], s->wave, 16); w++) {
            }
            if (w == (int)waves) wave_of[waves++] = s->wave;
            wave_no[side * count + i] = (uint8_t)(k.waves + (uint32_t)w);
        }
    if (k.waves + waves > 255) return 0;
    /* where each part goes: the sequences' part grows by two longer lists and the notes, the old ones stay where they are */
    list[0] = k.prog - k.seq;
    list[1] = list[0] + 4 + 4 * (pack[old[0]] + 1u + (uint32_t)count);
    notes = list[1] + (list[1] - list[0]);
    add = (notes + 2 * NOTE * (uint32_t)count + 3) & ~3u;
    if (list[1] > 0xffff) return 0;
    prog = k.seq + add;
    wave = prog + (k.wave - k.prog) + 2 * PROG * (uint32_t)count;
    data = wave + (end - k.wave) + 16 * waves;
    total = (data + (k.size - end) + 3) & ~3u;
    for (w = 0; w < (int)waves; w++) total += (rd32(wave_of[w] + 12) + 3) & ~3u;
    if (total > room || total > WAVE_AT) return 0;

    memset(out, 0, total);
    memcpy(out, pack, k.prog);
    memcpy(out + prog, pack + k.prog, k.wave - k.prog);
    memcpy(out + wave, pack + k.wave, end - k.wave);
    memcpy(out + data, pack + end, k.size - end);
    wr32(out + 8, total);
    wr32(out + 0x30, prog);
    wr32(out + 0x3c, wave);
    for (i = 0; i < (int)k.waves; i++) wr32(out + wave + 4 + 16 * i, rd32(out + wave + 4 + 16 * i) + (data - end));
    at = (data + (k.size - end) + 3) & ~3u;
    for (w = 0; w < (int)waves; w++) {
        uint8_t* e = out + wave + (end - k.wave) + 16 * w;
        uint32_t len = rd32(wave_of[w] + 12);
        memcpy(e, wave_of[w], 16);
        wr32(e, 0x03000000 | at);
        memcpy(out + at, common + (rd32(wave_of[w]) & WAVE_AT), len);
        at += (len + 3) & ~3u;
    }
    wr32(out + wave, k.waves + waves - 1);
    out[prog + 0x10] = (uint8_t)(k.progs + 2 * (uint32_t)count - 1);
    for (side = 0; side < 2; side++) {
        uint8_t* l = out + k.seq + list[side];
        int had = pack[old[side]] + 1;
        for (uint32_t e = 0; e < 2; e++)
            if (out[k.seq + 7 + 4 * e] == SIDE_BASE + side) {
                out[k.seq + 4 + 4 * e] = (uint8_t)list[side];
                out[k.seq + 5 + 4 * e] = (uint8_t)(list[side] >> 8);
            }
        memcpy(l, pack + old[side], 4 + 4 * (size_t)had);
        l[0] = (uint8_t)(had + count - 1);
        for (i = 0; i < count; i++) {
            const Shot* s = &shot[side][i];
            int n = side * count + i, p = (int)k.progs + n;
            uint8_t *note = out + k.seq + notes + NOTE * n, *r = out + wave - PROG * (2 * count - n);
            wr32(l + 4 + 4 * (had + i), notes + NOTE * (uint32_t)n);
            note[0] = 0xc0, note[1] = 0xdf, note[2] = (uint8_t)p, note[3] = s->velocity, note[4] = 0x80, note[5] = 0xff;
            memcpy(r, s->record, PROG);
            r[0] = (uint8_t)p;
            r[2] = wave_no[n];
            if (r[34]) r[35] = (uint8_t)(r[35] + GROUP_UP);
        }
    }
    if (first) *first = pack[old[0]] + 1;
    return total;
}

int fighter_audio_row(int no, uint8_t* seq) {
    if (no < 0 || no >= SE_ROWS || se_seq[no] == NONE) return 0;
    if (seq) *seq = se_seq[no];
    return 1;
}

int fighter_audio_mvc2_voice(int mvc2_no, int air) {
    int no = mvc2_no < 0 || mvc2_no >= 64 ? -1 : from_mvc2(mvc2_no);
    return air && (no == 1 || no == 2) ? 3 : no;
}

unsigned fighter_audio_request(int no, int side) {
    uint8_t seq;
    if (!fighter_audio_row(no, &seq)) return 0;
    return (unsigned)seq << 16 | (unsigned)FIGHTER_AUDIO_KEY << 8 | (unsigned)(SIDE_BASE + (side & 1));
}

/* ---- a frame's sound code and the fight's events ---- */

/* The common sounds (CvS2's SND_COMN) his animations ask for, as MvC2's own common sound: swings by strength, the leap's
   whoosh, an energy whoosh. -1: MvC2's own code already plays that kind of sound at that moment (a throw's catch, a
   landing, a fall on the floor) or his animations never reach it (a dash's step ends); see docs/mods/fighters/audio.md. */
int fighter_audio_common(int no) {
    switch (no) {
    case 0x20: case 0x23: return 20;    /* punch / kick, light: SE_SWING_L */
    case 0x21: case 0x24: return 21;    /* medium */
    case 0x22: case 0x25: return 22;    /* heavy */
    case 0x32: return 48;               /* a body hitting the floor */
    case 0x3c: return 50;               /* a leap: MvC2's super jump */
    case 0x50: return 23;               /* shared projectile sound (common bank) */
    case 0x54: return 25;
    }
    return -1;
}

/* a speech (pl_speech): his quote rows, and for how many frames CvS2 holds the pose for it */
static const uint8_t speech_row[3] = { 56, 18, 19 };

int fighter_audio_speech_row(int no) {
    return no >= 0 && no < 3 ? speech_row[no] : -1;
}

/* A frame's sound code the way CvS2's pl_chr_tbl_sd reads it: 0x3000|n his row n, 0x1000|n common sound n and, by the
   second hex digit, a chance of a shout (1: a quarter of the time, 8 or 9; 2: a quarter, 9 or 10; 3: half, 9 or 10),
   0xf000|n his speech n. r1 and r2 are two random numbers; the results are -1 for nothing. */
void fighter_audio_decode(unsigned code, unsigned r1, unsigned r2, int* common, int* row) {
    *common = *row = -1;
    switch (code & 0xf000) {
    case 0x1000:
        *common = fighter_audio_common((int)(code & 0xff));
        switch (code & 0x0f00) {
        case 0x100: if (!(r1 & 3)) *row = 8 + (int)(r2 & 1); break;
        case 0x200: if (!(r1 & 3)) *row = 9 + (int)(r2 & 1); break;
        case 0x300: if (!(r1 & 1)) *row = 9 + (int)(r2 & 1); break;
        }
        break;
    case 0x3000: *row = (int)(code & 0xff); break;
    case 0xf000: *row = fighter_audio_speech_row((int)(code & 0xff)); break;
    }
}

/* The voices MvC2's shared code has no frame for, as the row of his table: r picks one of a pair like CvS2's random lines */
int fighter_audio_event_row(int what, unsigned r) {
    switch (what) {
    case FIGHTER_VOICE_ENTRANCE: return 56;
    case FIGHTER_VOICE_WIN: return 18 + (int)(r & 1);
    case FIGHTER_VOICE_TAUNT: return 16 + (int)(r & 1);
    case FIGHTER_VOICE_TAG_IN: return 15;
    case FIGHTER_VOICE_TAG_OUT: return 9 + (int)(r & 1);
    case FIGHTER_VOICE_CALL: return 6 + (int)(r & 1);
    case FIGHTER_VOICE_THROWN: return 3;
    }
    return -1;
}

/* ---- Vega (CvS2's fighter 8, the claw) ---- */

/* CvS2's table for him (pl08_se_tbl), read like se_seq above. Rows 40 to 42, 45 and 46 play 8-bit waves of his pack. */
static const uint8_t vega_seq[SE_ROWS] = {
    0x00, 0x01, 0x03, 0x02, 0x13, 0x02, 0x09, 0x10, 0x04, 0x05, 0x06, 0x06,
    0x07, 0x06, 0x08, 0x0a, 0x12, 0x12, 0x0a, 0x12, 0x13, 0x13, 0x13, 0x1e,
    0x0b, 0x0c, 0x0d, 0x10, 0x0f, 0x11, 0x0e, 0x13, 0x13, 0x13, 0x13, 0x13,
    0x13, 0x13, 0x13, 0x13, 0x17, 0x18, 0x19, 0x13, 0x13, 0x1c, 0x1d, 0x1f,
    0x13, 0x13, 0x13, 0x13, 0x14, 0x15, 0x16, NONE, 0x13, 0x13, 0x13, 0x13,
    0x13, 0x13, 0x13, 0x13, 0x0c, 0x04, 0x0a, 0x12, 0x10, 0x13, 0x13, 0x20,
};

static int vega_row(int no, uint8_t* seq) {
    if (no < 0 || no >= SE_ROWS || vega_seq[no] == NONE) return 0;
    if (seq) *seq = vega_seq[no];
    return 1;
}

/* His entrance, win poses and taunt say their lines from their own frames (rows 18; 16, 47, 19; 16), and so does the
   win pose that the tag-out borrows: an event here would say a second line over it. */
static int vega_event(int what, unsigned r) {
    switch (what) {
    case FIGHTER_VOICE_TAG_IN: return 15;
    case FIGHTER_VOICE_CALL: return 6 + (int)(r & 1);
    case FIGHTER_VOICE_THROWN: return 3;
    }
    return -1;
}

/* What his frames ask of the common pack beyond the shared list. His claw's swings (CvS2 asks the fists' in their place
   once the claw is off, so both come out as MvC2's swing of that strength and nothing here has to know), his slide, and
   the two sounds of his leaps. */
static int vega_common(int no) {
    switch (no) {
    case 0x26: return 20;               /* claw: light */
    case 0x27: return 21;               /* medium */
    case 0x28: return 22;               /* heavy */
    case 0x30: return 22;               /* the slide (crouching HK) */
    case 0x3b: case 0x3d: return 50;    /* a leap, and the higher one */
    }
    return fighter_audio_common(no);
}

/* the shared reading of a frame's code, with his common sounds and his two speeches (pl08_voice_tbl) */
static void vega_decode(unsigned code, unsigned r1, unsigned r2, int* common, int* row) {
    fighter_audio_decode(code, r1, r2, common, row);
    if ((code & 0xf000) == 0x1000) *common = vega_common((int)(code & 0xff));
    else if ((code & 0xf000) == 0xf000) *row = (code & 0xff) < 2 ? 18 + (int)(code & 0xff) : -1;
}

/* 0 and 1 together make his KO cry. Drop unrequested effects before
   losing an entrance, the clang of the claw or a voice used by a move.
   Wave 22 has no row and wave 25 is only used by the unused row 46. */
static unsigned vega_wave_rank(unsigned wave) {
    switch (wave) {
    case 22: case 25: return 3;
    case 9: case 14: case 19: case 20: case 24: return 2;
    case 26: return 1;       /* alternate win pose */
    default: return 0;
    }
}

const FighterSound vega_sound = {
    "SND_PL08.BIN", 0x08, vega_row, fighter_audio_mvc2_voice, vega_event, vega_decode, vega_wave_rank, NULL, 0
};

/* ---- Yun (CvS2's fighter 44) ---- */

/* pl44_se_tbl. Yang's cues use these same sequences and the Yun owner's side. */
static const uint8_t yun_seq[SE_ROWS] = {
    0x00, 0x01, 0x02, 0x03, 0x18, 0x09, 0x0a, 0x05, 0x04, 0x05, 0x06, 0x07,
    0x07, 0x05, 0x08, 0x0b, 0x13, 0x14, 0x0f, 0x10, 0x12, 0x25, 0x26, 0x17,
    0x15, 0x16, 0x11, 0x1c, 0x1e, 0x1d, 0x1f, 0x20, 0x21, 0x22, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x28, 0x27, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18, 0x18, 0x18, 0x18, 0x19, 0x1a, 0x1b, NONE, 0x0c, 0x0d, 0x0e, 0x23,
    0x24, 0x18, 0x18, 0x18, 0x15, 0x04, 0x06, 0x0b, 0x0a, 0x0a, 0x18, 0x29,
};

static int yun_row(int no, uint8_t* seq) {
    if (no < 0 || no >= SE_ROWS || yun_seq[no] == NONE) return 0;
    if (seq) *seq = yun_seq[no];
    return 1;
}

/* The entrance and win scripts cue their speech on the scene's frame markers. */
static int yun_event(int what, unsigned r) {
    if (what == FIGHTER_VOICE_ENTRANCE || what == FIGHTER_VOICE_WIN) return -1;
    return fighter_audio_event_row(what, r);
}

static void yun_decode(unsigned code, unsigned r1, unsigned r2, int* common, int* row) {
    static const uint8_t speech[] = { 56, 57, 58, 59, 60, 18, 19, 20, 21, 22 };   /* pl44_voice_tbl */
    unsigned no = code & 0xff;
    fighter_audio_decode(code, r1, r2, common, row);
    switch (code & 0xf000) {
    case 0x1000:
        if (no == 0x35) *common = 49;       /* heavy fall */
        if (no == 0x3a) *common = 50;      /* the drop-in against Chun-Li */
        break;
    case 0xf000:
        *row = no < sizeof speech ? speech[no] : -1;
        break;
    }
}

static unsigned yun_wave_rank(unsigned wave) {
    switch (wave) {
    case 0: return 0;                 /* KO */
    case 17: case 31: return 4;        /* row 26 and speech 3 */
    case 9: case 13: case 14: case 23: return 3;   /* optional cries and alternate entrances */
    case 12: case 15: case 16: case 18: case 19: case 20: case 35: return 2;   /* speech and taunt */
    default: return 1;                 /* combat cries, specials and Yang's cues */
    }
}

const FighterSound yun_sound = {
    "SND_PL2C.BIN", 0x2c, yun_row, fighter_audio_mvc2_voice, yun_event, yun_decode, yun_wave_rank, NULL, 0
};

/* ---- Maki (CvS2's fighter 36) ---- */

/* pl36_se_tbl, read like se_seq above. All of her waves are 4-bit ADPCM. */
static const uint8_t maki_seq[SE_ROWS] = {
    0x00, 0x01, 0x02, 0x03, 0x27, 0x09, 0x0a, 0x0b, 0x04, 0x05, 0x06, 0x06,
    0x07, 0x06, 0x08, 0x0c, 0x14, 0x15, 0x10, 0x11, 0x12, 0x13, 0x27, 0x26,
    0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21,
    0x22, 0x23, 0x24, 0x25, 0x2b, 0x2c, 0x2d, 0x27, 0x27, 0x27, 0x27, 0x27,
    0x27, 0x27, 0x2e, 0x2f, 0x28, 0x29, 0x2a, NONE, 0x0d, 0x0e, 0x0f, 0x27,
    0x27, 0x27, 0x27, 0x27, 0x04, 0x04, 0x05, 0x0c, 0x0b, 0x04, 0x27, 0x30,
};

static int maki_row(int no, uint8_t* seq) {
    if (no < 0 || no >= SE_ROWS || maki_seq[no] == NONE) return 0;
    if (seq) *seq = maki_seq[no];
    return 1;
}

/* Her scenes cue the entrance and win speeches, each with its own wait (pl24_appear1, pl24_win3). PL24's taunt always
   says row 17. Row 16 is the line of her entrance against Yamazaki, in that animation's own frame. s_maki.c says her
   tag lines itself, in turns by a count in her work: 15 or 12 coming in, 9 or 10 going out. */
static int maki_event(int what, unsigned r) {
    switch (what) {
    case FIGHTER_VOICE_ENTRANCE: case FIGHTER_VOICE_WIN: case FIGHTER_VOICE_TAG_IN: case FIGHTER_VOICE_TAG_OUT:
        return -1;
    case FIGHTER_VOICE_TAUNT: return 17;
    }
    return fighter_audio_event_row(what, r);
}

/* Her frames and her moves' own code (CpSnd_cm_vo_Req, as 0x1000 | number) ask these of the common pack. The choices
   with no counterpart in the shared list compare both packs as the driver plays them. */
static int maki_common(int no) {
    switch (no) {
    case 0x06: return 3;                /* a heavy blow on the captured opponent */
    case 0x26: return 20;               /* tonfa: light */
    case 0x27: return 21;               /* medium */
    case 0x28: return 22;               /* heavy */
    case 0x2b: return 35;               /* a catch, only ever asked by her own grabs */
    case 0x30: return 41;               /* the slide, the same sound in both games */
    case 0x31: case 0x3e: return 51;    /* off the wall, and a run's start: MvC2's dash */
    case 0x34: return 47;               /* against a wall or the floor */
    case 0x35: return 49;               /* a heavy fall */
    case 0x36: case 0x37: case 0x40: return 52;    /* her steps while she runs and in her scenes */
    case 0x4b: return 41;               /* braking: the slide's recording, which CvS2 plays an octave higher */
    }
    return fighter_audio_common(no);
}

static void maki_decode(unsigned code, unsigned r1, unsigned r2, int* common, int* row) {
    static const uint8_t speech[] = { 56, 57, 58, 18, 19, 20, 21 };    /* pl36_voice_tbl */
    unsigned no = code & 0xff;
    fighter_audio_decode(code, r1, r2, common, row);
    switch (code & 0xf000) {
    case 0x1000: *common = maki_common((int)no); break;
    case 0xf000: *row = no < sizeof speech ? speech[no] : -1; break;
    }
}

/* A crowded fight leaves room for about 40% of her bank. First to go are the waves nothing here asks for. */
static unsigned maki_wave_rank(unsigned wave) {
    switch (wave) {
    case 0: return 0;                                   /* KO */
    case 9: case 38: case 40: case 41: return 5;        /* rows 5, 23, 50 and 51, 40 to 42: no cue here */
    case 14: case 15: case 16: case 17: case 18: case 19: case 20: return 4;      /* entrances and wins */
    case 10: case 12: case 13: case 21: return 3;       /* a second assist call, tag in, the knees' line, taunt */
    case 24: case 25: case 26: case 27: case 28: case 29: case 30: case 31: case 36: return 2;  /* inside the grabs and hypers */
    default: return 1;                                  /* damage, shouts, specials, the hypers' flash */
    }
}

/* What she has of her own there, with no near sound in MvC2: the tonfa, her running steps, the steps of her scenes and the
   braking of a run. They play as they are when SND_COMN.BIN is there and her bank goes in whole; maki_common's
   answer is heard otherwise. In CvS2 the tonfa is as loud as the fists; MvC2's swings, which hers still are, are some 7 dB
   below those, and so are the tonfa and the scenes' step here. */
static const FighterCommon maki_own[] = { { 0x26, 65 }, { 0x27, 69 }, { 0x28, 76 }, { 0x36, 0 }, { 0x37, 0 }, { 0x40, 67 }, { 0x4b, 0 } };

const FighterSound maki_sound = {
    "SND_PL24.BIN", 0x24, maki_row, fighter_audio_mvc2_voice, maki_event, maki_decode, maki_wave_rank,
    maki_own, sizeof maki_own / sizeof maki_own[0]
};

/* ---- loading ---- */

#ifndef FIGHTER_AUDIO_NO_NLSND
typedef struct {
    uint8_t *full, *cut, *more;   /* more: full with the profile's own_common after its sounds */
    long size, more_size;
    int tried, first;             /* own_common's first sequence in more */
    uint32_t prepared_size;
} AudioBank;
static AudioBank banks[FIGHTER_EXTRA_CAPACITY];
static int port_of[FIGHTER_WORKS] = { -1, -1, -1, -1, -1, -1 };
static struct { uint32_t id, size; } expected[FIGHTER_WORKS];

static const FighterSound* sound_for(int work) {
    const FighterDef* def = host_fighter_def(host_fighter_id(work));
    return def ? def->sound : NULL;
}

static unsigned audio_key(int id) {
    return FIGHTER_AUDIO_KEY + (unsigned)(id - FIGHTER_FIRST);
}

/* Asked as the sound driver starts, once the installed fighters are known (a netplay session has none): 8 MB of sound RAM
   when one of them has his sounds here. */
int host_snd_large(void) {
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        const FighterDef* def = host_fighter_def(id);
        if (def && def->sound && host_fighter_file_size(id, def->sound->file) > 0) return 1;
    }
    return 0;
}

/* the bank with the profile's common sounds in it; without them (no file, not as expected) everything is as it was */
static void add_common(int id, const FighterSound* sound, AudioBank* bank) {
    static const char file[] = "SND_COMN.BIN";
    enum { MORE = 96 * 1024 };
    long size = host_fighter_file_size(id, file);
    uint8_t *common = NULL, *more = NULL;
    size_t n = 0;
    if (size >= 0x100 && size <= PACK_MAX && (common = malloc((size_t)size)) && (more = malloc((size_t)bank->size + MORE)) &&
        host_fighter_file_read(id, file, common, size) == size)
        n = fighter_audio_pack_add(bank->full, (size_t)bank->size, common, (size_t)size, sound->own_common, sound->own_commons,
                                   more, (size_t)bank->size + MORE, &bank->first);
    free(common);
    if (n && n <= PACK_MAX) {
        bank->more = more;
        bank->more_size = (long)n;
        return;
    }
    free(more);
    host_log("fighter audio: no sounds from %s (%ld), MvC2's play for them", file, size);
}

static AudioBank* fighter_pack_get(int work) {
    const FighterSound* sound = sound_for(work);
    if (!sound) return NULL;
    int id = host_fighter_id(work);
    AudioBank* bank = &banks[id - FIGHTER_FIRST];
    if (bank->tried) return bank->full ? bank : NULL;
    bank->tried = 1;
    long size = host_fighter_file_size(id, sound->file);
    if (size < 0x100 || size > PACK_MAX) {
        host_log("fighter audio: missing %s (%ld)", sound->file, size);
        return NULL;
    }
    bank->full = malloc((size_t)size);
    int down = getenv("MVC2_FIGHTER_DOWN") ? atoi(getenv("MVC2_FIGHTER_DOWN")) : FIGHTER_AUDIO_DOWN;
    if (bank->full && host_fighter_file_read(id, sound->file, bank->full, size) == size &&
        fighter_audio_pack_prepare_from(bank->full, (size_t)size, sound->source_key, (int)audio_key(id), down)) {
        bank->size = size;
        if (sound->own_common) add_common(id, sound, bank);
        return bank;
    }
    host_log("fighter audio: invalid %s", sound->file);
    free(bank->full);
    bank->full = NULL;
    return NULL;
}

/* Each queued load retains its own data until the audio driver consumes it. */
const void* host_fighter_audio_pack(int work, long room, long* size) {
    AudioBank* bank = fighter_pack_get(work);
    if (!bank) return NULL;
    if (bank->more && bank->more_size <= room) {
        bank->prepared_size = (uint32_t)bank->more_size;
        host_snd_additions(1);
        *size = bank->more_size;
        return bank->more;
    }
    if (bank->size <= room) {
        bank->prepared_size = rd32(bank->full + 8);
        host_snd_additions(1);
        *size = bank->size;
        return bank->full;
    }
    bank->prepared_size = 0;
    if (!bank->cut) bank->cut = malloc((size_t)bank->size);
    if (!bank->cut) return NULL;
    memcpy(bank->cut, bank->full, (size_t)bank->size);
    size_t n = fighter_audio_pack_fit(bank->cut, (size_t)bank->size, room > 0 ? (size_t)room : 0, sound_for(work)->wave_rank);
    host_log("fighter audio: room for %ld of %ld bytes: %s (%zu bytes)", room, bank->size, n ? "cut down" : "no pack", n);
    if (!n) return NULL;
    bank->prepared_size = rd32(bank->cut + 8);
    host_snd_additions(1);
    *size = (long)n;
    return bank->cut;
}

/* the sound RAM a pack of his may take: the ports of the players and the stage's (0) hold what they hold, and what is not
   MvC2's common pack's is theirs; the other characters of the fight take what their files are, and a Capcom vs. SNK 2
   stage keeps room for its own sounds. With 8 MB each of six additions gets more than PACK_MAX, so none is cut.
   pack_name: each work's MvC2 sound pack file; same: as the loader's, the first work with the pack */
enum { STAGE_ROOM = 133000, PACK_GUESS = 160000, MARGIN = 4096 };
long host_fighter_audio_room(int work, const char* const pack_name[FIGHTER_WORKS], const unsigned char same[FIGHTER_WORKS], int stage_id) {
    long room = host_snd_room(), others = 0, added = 1;
    int i;
    for (i = 0; i < 8; i++)
        if (i == 0 || i >= 2) room += host_snd_port_size(i);
    for (i = 0; i < FIGHTER_WORKS; i++)
        if (same[i] == i && i != work) {
            if (host_fighter_work(i)) {
                if (sound_for(i)) ++added;
                continue;
            }
            long s = pack_name[i] ? vfs_size(VFS_MVC2, pack_name[i]) : -1;
            others += s > 0 ? s : PACK_GUESS;
        }
    /* the stage is loaded after the characters' sounds: the one chosen (stage_id) counts as much as one already in */
    if (host_stage_kind() > 0 || host_stage_mod_kind(stage_id) > 0) room -= STAGE_ROOM;
    room = (room - others - MARGIN) / added;
    if (getenv("MVC2_FIGHTER_ROOM")) room = atol(getenv("MVC2_FIGHTER_ROOM"));   /* a test: the room of a crowded fight */
    return room;
}

void host_fighter_audio_attach(int work, int port) {
    if (work < 0 || work >= FIGHTER_WORKS) return;
    port_of[work] = port;
    if (port >= 0) {
        const AudioBank* bank = fighter_pack_get(work);
        expected[work].id = bank ? rd32(bank->full + 4) : 0;
        expected[work].size = bank ? bank->prepared_size : 0;
        return;
    }
    /* a new fight: until one of its fighters asks for his pack, the packs have the Dreamcast's limit */
    for (int i = 0; i < FIGHTER_WORKS; i++)
        if (port_of[i] >= 0) return;
    host_snd_additions(0);
}

/* his pack is in its port: the attach comes when the load is queued, and the driver may still turn the pack down */
int host_fighter_audio_ready(int work) {
    return work >= 0 && work < FIGHTER_WORKS && port_of[work] >= 0 && host_fighter_work(work) &&
           host_snd_port_matches(port_of[work], expected[work].id, expected[work].size);
}

/* his own random numbers: a sound never touches the game's (they are state, and rolled back) */
static unsigned rnd(void) {
    static uint32_t x = 0x2545f491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

static void play_seq(int work, unsigned seq, int pan) {
    unsigned request = seq << 16 | audio_key(host_fighter_id(work)) << 8 | (unsigned)(SIDE_BASE + (work & 1));
    nlsndControlChange((uint32_t)port_of[work], MIDICH, CC_PAN, pan < -64 ? -64 : pan > 63 ? 63 : pan);
    nlsndSeqRequest(request);
}

/* the voice or sound asked in the work's own table: panned like MvC2's own voices (-64 to 63) */
static void play_row(int work, int no, int pan) {
    const FighterSound* sound = sound_for(work);
    uint8_t seq;
    if (!host_fighter_audio_ready(work) || !sound || !sound->row(no, &seq)) return;
    play_seq(work, seq, pan);
}

/* a frame's common sound from his own bank: 1 when it has it and was asked, 0 leaves it to MvC2's */
static int play_own_common(int work, unsigned code, int pan) {
    const FighterSound* sound = sound_for(work);
    if ((code & 0xf000) != 0x1000 || !sound || !sound->own_common || !host_fighter_audio_ready(work)) return 0;
    const AudioBank* bank = &banks[host_fighter_id(work) - FIGHTER_FIRST];
    if (!bank->more || expected[work].size != (uint32_t)bank->more_size) return 0;
    for (int i = 0; i < sound->own_commons; ++i)
        if (sound->own_common[i].number == (code & 0xff)) {
            play_seq(work, (unsigned)(bank->first + i), pan);
            return 1;
        }
    return 0;
}

/* a row of his table; a frame's code (0x1000 and up) is read the same as for a frame, without its common sound */
void host_fighter_se(int work, int no, int pan) {
    int common, row = no;
    const FighterSound* sound = sound_for(work);
    if (!sound) return;
    if (no >= 0x1000) sound->decode((unsigned)no, rnd(), rnd(), &common, &row);
    if (row >= 0) play_row(work, row, pan);
}

int host_fighter_frame_se(int work, unsigned code, int pan) {
    int common, row;
    const FighterSound* sound = sound_for(work);
    if (!sound) return -1;
    sound->decode(code, rnd(), rnd(), &common, &row);
    if (row >= 0) play_row(work, row, pan);
    if (play_own_common(work, code, pan)) return -1;
    return common;
}

void host_fighter_voice(int work, int what, int pan) {
    const FighterSound* sound = sound_for(work);
    if (!sound) return;
    int row = sound->event(what, rnd());
    if (row >= 0) play_row(work, row, pan);
}

int host_fighter_audio_voice(int work, int mvc2_no, int pan, int air) {
    int no;
    if (!host_fighter_work(work)) return 0;
    const FighterSound* sound = sound_for(work);
    if (!sound) return 1;
    no = sound->voice(mvc2_no, air);
    if (no >= 0) play_row(work, no, pan);
    return 1;
}

static int common_due = -1;

/* the common sound a test asked for at this frame (sound_vsync plays it), -1 none */
int host_fighter_common_test(void) {
    int n = common_due;
    common_due = -1;
    return n;
}

/* MVC2_FIGHTER_SE=frame:work:no[:pan],...: a test run asks for sounds at frames, to hear his pack apart from his moves */
void host_fighter_audio_test(unsigned frame) {
    const char* p = getenv("MVC2_FIGHTER_SE");
    while (p && *p) {
        unsigned f;
        int work, no, pan = 0, n = sscanf(p, "%u:%d:%d:%d", &f, &work, &no, &pan);
        if (n >= 3 && f == frame) {
            if (no >= RAW_BASE && host_fighter_audio_ready(work)) {   /* a sequence of the pack itself, to study a pack */
                nlsndControlChange((uint32_t)port_of[work], MIDICH, CC_PAN, pan < -64 ? -64 : pan > 63 ? 63 : pan);
                nlsndSeqRequest((unsigned)(no - RAW_BASE) << 16 | audio_key(host_fighter_id(work)) << 8 | (unsigned)(SIDE_BASE + (work & 1)));
            } else host_fighter_se(work, no, pan);
        }
        p = strchr(p, ',');
        p = p ? p + 1 : NULL;
    }
    /* MVC2_COMMON_SE=frame:no,...: MvC2's own common sounds, from the middle, to measure them against his */
    p = getenv("MVC2_COMMON_SE");
    while (p && *p) {
        unsigned f;
        int no;
        if (sscanf(p, "%u:%d", &f, &no) == 2 && f == frame) common_due = no;
        p = strchr(p, ',');
        p = p ? p + 1 : NULL;
    }
}
#else
long host_fighter_audio_room(int work, const char* const pack_name[FIGHTER_WORKS], const unsigned char same[FIGHTER_WORKS], int stage_id) { (void)work; (void)pack_name; (void)same; (void)stage_id; return 0; }
const void* host_fighter_audio_pack(int work, long room, long* size) { (void)work; (void)room; (void)size; return NULL; }
void host_fighter_audio_attach(int work, int port) { (void)work; (void)port; }
int host_fighter_audio_ready(int work) { (void)work; return 0; }
void host_fighter_se(int work, int no, int pan) { (void)work; (void)no; (void)pan; }
int host_fighter_frame_se(int work, unsigned code, int pan) { (void)work; (void)code; (void)pan; return -1; }
void host_fighter_voice(int work, int what, int pan) { (void)work; (void)what; (void)pan; }
int host_fighter_audio_voice(int work, int mvc2_no, int pan, int air) { (void)work; (void)mvc2_no; (void)pan; (void)air; return 0; }
void host_fighter_audio_test(unsigned frame) { (void)frame; }
int host_fighter_common_test(void) { return -1; }
#endif
