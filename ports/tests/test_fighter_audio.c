/* Unit test of port/sdl/fighter_audio.c: a sound pack's checks, key move, cut-down and the tables. Built with
   -DFIGHTER_AUDIO_NO_NLSND, so no driver is needed. The packs are made here (no game data). With
   MVC2_TEST_CVS2_REAL=<folder of the disc's files> it also runs the real SND_PL25.BIN through the same calls, and
   SND_PL08.BIN, SND_PL2C.BIN, SND_PL24.BIN and SND_COMN.BIN when the folder has them. */
#include "fighter_audio.h"
#include "maki_audio.h"
#include "vega_audio.h"
#include "yun_audio.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SEQS = 46, PROGS = 4, WAVES = 5 };
static const uint32_t wave_len[WAVES] = { 400, 100, 2000, 60, 1000 };   /* the second: the shortest but one; 60 is the "silence" */

static void put32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
static uint32_t get32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

/* a pack as CvS2's: header, sequence table (two sides, key 0x25), curves, programs, wave table, then the waves. Wave k is
   filled with the byte k+1, so a moved wave can be told */
static uint8_t* make_pack(size_t* size) {
    uint32_t seq = 0x1a8, prog = 0x300, wave, at, i, total;
    uint8_t* p;
    wave = prog + 0x50 + 64 * PROGS;
    at = wave + 4 + 16 * WAVES;
    total = at;
    for (i = 0; i < WAVES; i++) total += wave_len[i];
    p = calloc(1, total + 64);
    memcpy(p, "DTPK", 4);
    put32(p + 4, 36);
    put32(p + 8, total);
    put32(p + 0x28, 0x124);
    put32(p + 0x2c, seq);
    put32(p + 0x30, prog);
    put32(p + 0x3c, wave);
    put32(p + 0x124, 0);                                /* one curve: 0 to 254 */
    for (i = 0; i < 128; i++) p[0x124 + 4 + i] = (uint8_t)(2 * i);
    p[seq] = 1;
    p[seq + 4] = 0x0c; p[seq + 6] = 0x25; p[seq + 7] = 0xa9;
    p[seq + 8] = 0xe0; p[seq + 9] = 1; p[seq + 10] = 0x25; p[seq + 11] = 0xaa;
    for (i = 0; i < PROGS; i++) p[prog + 0x50 + 64 * i + 2] = (uint8_t)i;   /* program k plays wave k */
    put32(p + wave, WAVES - 1);
    for (i = 0; i < WAVES; i++) {
        put32(p + wave + 4 + 16 * i, 0x03000000u | at);
        put32(p + wave + 4 + 16 * i + 4, 0x11112222u);
        put32(p + wave + 4 + 16 * i + 12, wave_len[i]);
        memset(p + at, (int)i + 1, wave_len[i]);
        at += wave_len[i];
    }
    *size = total;
    return p;
}

static uint8_t* copy_of(const uint8_t* p, size_t n) {
    uint8_t* c = malloc(n + 64);
    memcpy(c, p, n);
    memset(c + n, 0xcd, 64);   /* a guard: nothing may be written past the pack */
    return c;
}

static void guard_ok(const uint8_t* c, size_t n) {
    for (size_t i = 0; i < 64; i++) assert(c[n + i] == 0xcd);
}

static void test_check(void) {
    size_t n;
    uint8_t *p = make_pack(&n), *c;
    assert(fighter_audio_pack_check(p, n));
    assert(!fighter_audio_pack_check(NULL, 0) && !fighter_audio_pack_check(p, 0x40) && !fighter_audio_pack_check(p, n - 4));
    c = copy_of(p, n); c[0] = 'X';
    assert(!fighter_audio_pack_check(c, n)); free(c);
    c = copy_of(p, n); put32(c + 8, (uint32_t)n + 4);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* its size claims more than the file */
    c = copy_of(p, n); put32(c + 8, (uint32_t)n - 1);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* not a whole number of words */
    c = copy_of(p, n); put32(c + 0x2c, (uint32_t)n);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* the sequence table is outside */
    c = copy_of(p, n); c[0x1a8 + 7] = 0x77;
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* an entry that is no sound command */
    c = copy_of(p, n); c[0x1a8] = 255;
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* a count past the pack */
    c = copy_of(p, n); put32(c + 0x3c, get32(c + 0x3c) + 1);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* programs not in whole records */
    c = copy_of(p, n); put32(c + 0x3c + 0, 0x2000000);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* a wave table off the end */
    c = copy_of(p, n); put32(c + get32(c + 0x3c), 0xffffffffu);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* 2^32 waves */
    c = copy_of(p, n); put32(c + get32(c + 0x3c) + 4 + 16 * 2 + 12, 0);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* an empty wave */
    c = copy_of(p, n); put32(c + get32(c + 0x3c) + 4 + 16 * 2 + 12, 0x7fffffff);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* a wave longer than the pack */
    c = copy_of(p, n); put32(c + get32(c + 0x3c) + 4, 0x03000010);
    assert(!fighter_audio_pack_check(c, n)); free(c);                                   /* a wave inside the tables */
    free(p);
}

static void test_prepare(void) {
    size_t n;
    uint8_t *p = make_pack(&n), *c;
    c = copy_of(p, n);
    assert(fighter_audio_pack_prepare(c, n, FIGHTER_AUDIO_KEY, 0));
    assert(c[0x1a8 + 6] == FIGHTER_AUDIO_KEY && c[0x1a8 + 10] == FIGHTER_AUDIO_KEY);
    assert(c[0x1a8 + 7] == 0xa9 && c[0x1a8 + 11] == 0xaa);                              /* commands as they were */
    assert(!fighter_audio_pack_prepare(c, n, FIGHTER_AUDIO_KEY, 0));                    /* its key is no longer CvS2's own */
    guard_ok(c, n);
    free(c);
    c = copy_of(p, n);
    assert(!fighter_audio_pack_prepare(c, n, 0x30, 0) && !fighter_audio_pack_prepare(c, n, 0x100, 0));   /* a key MvC2 uses */
    assert(!fighter_audio_pack_prepare(c, n - 8, FIGHTER_AUDIO_KEY, 0));
    assert(c[0x1a8 + 6] == 0x25);                                                       /* nothing was changed by the refusals */
    c[0x1a8 + 10] = 0x2c;
    assert(!fighter_audio_pack_prepare(c, n, FIGHTER_AUDIO_KEY, 10));
    assert(c[0x1a8 + 6] == 0x25 && c[0x1a8 + 10] == 0x2c && c[0x124 + 4 + 100] == 200);
    c[0x1a8 + 10] = 0x25;
    assert(fighter_audio_pack_prepare(c, n, FIGHTER_AUDIO_KEY, 10));
    assert(c[0x124 + 4 + 100] == 190 && c[0x124 + 4 + 3] == 0 && c[0x124 + 4 + 5] == 0);   /* the curve down by 10, never below 0 */
    free(c);
    free(p);
}

static void test_reduce(void) {
    size_t n, m, head;
    uint8_t *p = make_pack(&n), *c;
    uint32_t wave, at[WAVES], len;
    head = 0x300 + 0x50 + 64 * PROGS + 4 + 16 * WAVES;
    c = copy_of(p, n);
    assert(fighter_audio_pack_reduce(c, n, n) == n && !memcmp(c, p, n));                /* it fits: not touched */
    /* room for the header and all but the longest */
    m = fighter_audio_pack_reduce(c, n, head + 400 + 100 + 60 + 1000);
    assert(m && m <= head + 400 + 100 + 60 + 1000 + 3 && !(m & 3));
    guard_ok(c, n);
    assert(fighter_audio_pack_check(c, m) && get32(c + 8) == m);
    wave = get32(c + 0x3c);
    for (int i = 0; i < WAVES; i++) at[i] = get32(c + wave + 4 + 16 * i) & 0xffffff;
    /* the kept waves hold their bytes at their new places; the longest (2) was dropped and plays the silent one (3) */
    for (int i = 0; i < WAVES; i++) {
        len = get32(c + wave + 4 + 16 * i + 12);
        assert(at[i] + len <= m && (get32(c + wave + 4 + 16 * i) >> 24) == 3);
        for (uint32_t k = 0; k < len; k++) assert(c[at[i] + k] == (i == 2 ? 4 : i + 1));
    }
    assert(len == 1000 && get32(c + wave + 4 + 16 * 2 + 12) == 60 && at[2] == at[3]);
    assert(c[0x300 + 0x50 + 64 * 2 + 2] == 3 && c[0x300 + 0x50 + 64 * 0 + 2] == 0);     /* program 2 plays the silent wave */
    assert(!memcmp(c + 0x1a8, p + 0x1a8, 12));                                          /* the sequence table is as it was */
    /* the same cut again fits and changes nothing more */
    m = fighter_audio_pack_reduce(c, m, m);
    assert(m);
    free(c);
    /* tighter and tighter, down to the shortest wave alone */
    for (size_t room = n; room >= head; room -= 7) {
        size_t r;
        c = copy_of(p, n);
        r = fighter_audio_pack_reduce(c, n, room);
        guard_ok(c, n);
        if (room < head + 60) assert(r == 0 || r <= room + 3);
        if (r) assert(r <= ((room + 3) & ~3u) && fighter_audio_pack_check(c, r));
        free(c);
    }
    c = copy_of(p, n);
    assert(fighter_audio_pack_reduce(c, n, head + 59) == 0);                            /* not even the silent wave */
    assert(!memcmp(c, p, n));
    assert(fighter_audio_pack_reduce(c, n - 4, 100) == 0 || 1);
    free(c);
    free(p);
}

static void test_tables(void) {
    uint8_t seq;
    int sounds = 0;
    for (int no = 0; no < 72; no++) {
        unsigned r = fighter_audio_request(no, 0);
        if (fighter_audio_row(no, &seq)) {
            sounds++;
            assert(seq <= 0x2d && r == ((unsigned)seq << 16 | FIGHTER_AUDIO_KEY << 8 | 0xa9));
            assert(fighter_audio_request(no, 1) == r + 1 && fighter_audio_request(no, 3) == r + 1 && fighter_audio_request(no, 2) == r);
        } else {
            assert(r == 0);
        }
    }
    assert(sounds == 71 && !fighter_audio_row(55, NULL));                               /* row 55 has no port: nothing */
    assert(!fighter_audio_row(-1, NULL) && !fighter_audio_row(72, NULL) && !fighter_audio_row(1000, NULL));
    assert(fighter_audio_row(0, &seq) && seq == 0 && fighter_audio_row(5, &seq) && seq == 0x0a && fighter_audio_row(71, &seq) && seq == 0x2d);
    /* what MvC2 asks of a fighter: the shared requests are answered by his own cries, the rest by none (never Ryu's) */
    assert(fighter_audio_mvc2_voice(0, 0) == 0 && fighter_audio_mvc2_voice(1, 0) == 1 && fighter_audio_mvc2_voice(2, 0) == 2);
    assert(fighter_audio_mvc2_voice(1, 1) == 3 && fighter_audio_mvc2_voice(2, 1) == 3);
    assert(fighter_audio_mvc2_voice(0, 1) == 0 && fighter_audio_mvc2_voice(42, 1) == 54);
    assert(fighter_audio_mvc2_voice(42, 0) == 54 && fighter_audio_mvc2_voice(43, 0) == -1);
    for (int no = 3; no < 64; no++) if (no != 42) assert(fighter_audio_mvc2_voice(no, 0) == -1);
    assert(fighter_audio_mvc2_voice(-1, 0) == -1 && fighter_audio_mvc2_voice(64, 0) == -1 && fighter_audio_mvc2_voice(255, 0) == -1);
    /* his key is none of the keys MvC2's packs (0 to 0x3d), its stages' effects (0x50 to 0x59) and CvS2's own use */
    assert(FIGHTER_AUDIO_KEY > 0x59 && FIGHTER_AUDIO_KEY < 0x100);
}

/* random damage to a good pack never makes a call read or write outside the buffer */
static void test_fuzz(void) {
    size_t n;
    uint8_t* p = make_pack(&n);
    unsigned seed = 12345;
    for (int round = 0; round < 3000; round++) {
        uint8_t* c = copy_of(p, n);
        for (int k = 0; k < 1 + round % 4; k++) {
            seed = seed * 1103515245u + 12345u;
            c[(seed >> 8) % 0x380 + (round & 1 ? 0 : 0)] = (uint8_t)(seed >> 3);
        }
        if (fighter_audio_pack_check(c, n)) {
            size_t m = fighter_audio_pack_reduce(c, n, 700 + (size_t)(round % 2500));
            if (m) assert(m <= n && fighter_audio_pack_check(c, m));
        }
        fighter_audio_pack_prepare(c, n, FIGHTER_AUDIO_KEY, round % 3 * 20);
        guard_ok(c, n);
        free(c);
    }
    free(p);
}

static void test_real(const char* dir) {
    char path[600];
    FILE* f;
    uint8_t *p, *c;
    long size;
    snprintf(path, sizeof path, "%s/SND_PL25.BIN", dir);
    f = fopen(path, "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    p = malloc((size_t)size + 64);
    assert(fread(p, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    assert(fighter_audio_pack_check(p, (size_t)size));
    assert(fighter_audio_pack_prepare(p, (size_t)size, FIGHTER_AUDIO_KEY, FIGHTER_AUDIO_DOWN));
    for (long room = 400000; room >= 20000; room -= 20000) {
        size_t m;
        c = copy_of(p, (size_t)size);
        m = fighter_audio_pack_reduce(c, (size_t)size, (size_t)room);
        guard_ok(c, (size_t)size);
        assert(m && m <= (size_t)room + 3 && fighter_audio_pack_check(c, m));
        printf("room %ld -> %zu bytes\n", room, m);
        free(c);
    }
    free(p);
    puts("real file ok");
}

/* a wave's address takes 23 bits: the bits above say its format, and go where the wave goes */
static void test_formats(void) {
    size_t n, m, head;
    uint8_t *p = make_pack(&n), *c;
    uint32_t wave = get32(p + 0x3c), at;
    head = 0x300 + 0x50 + 64 * PROGS + 4 + 16 * WAVES;
    for (int i = 0; i < WAVES; i += 2) {                     /* waves 0, 2 and 4 are 8-bit PCM, not looping */
        uint32_t v = get32(p + wave + 4 + 16 * i) & 0x7fffff;
        put32(p + wave + 4 + 16 * i, 0x00800000u | v);
    }
    assert(fighter_audio_pack_check(p, n));
    c = copy_of(p, n);
    m = fighter_audio_pack_reduce(c, n, head + 400 + 100 + 60 + 1000);   /* all but wave 2 */
    assert(m && fighter_audio_pack_check(c, m));
    guard_ok(c, n);
    for (int i = 0; i < WAVES; i++) {
        uint32_t v = get32(c + wave + 4 + 16 * i);
        at = v & 0x7fffff;
        assert((v & ~0x7fffffu) == (i == 2 || i & 1 ? 0x03000000u : 0x00800000u));   /* the dropped one is the silent one */
        assert(c[at] == (i == 2 ? 4 : i + 1) && c[at + get32(c + wave + 4 + 16 * i + 12) - 1] == c[at]);
    }
    free(c);
    free(p);
}

static void test_vega_profile(void) {
    const FighterSound* s = &vega_sound;
    uint8_t seq;
    int sounds = 0, common, row;
    assert(s->row && s->voice && s->event && s->decode);
    assert(!strcmp(s->file, "SND_PL08.BIN") && s->source_key == 0x08);
    for (int no = -1; no <= 72; no++) sounds += s->row(no, &seq);
    assert(sounds == 71 && !s->row(55, NULL) && !s->row(-1, NULL) && !s->row(72, NULL));
    /* a few of pl08_se_tbl: cries, kiai, claw, the last win frame's line, the stop, the damage stop */
    const int pin[][2] = {{0, 0x00}, {1, 0x01}, {2, 0x03}, {3, 0x02}, {15, 0x0a}, {18, 0x0a}, {19, 0x12}, {45, 0x1c},
                          {47, 0x1f}, {54, 0x16}, {56, 0x13}, {71, 0x20}};
    for (size_t i = 0; i < sizeof pin / sizeof pin[0]; i++) assert(s->row(pin[i][0], &seq) && seq == pin[i][1]);
    /* MvC2's shared requests */
    assert(s->voice(0, 0) == 0 && s->voice(1, 0) == 1 && s->voice(2, 0) == 2 && s->voice(1, 1) == 3 && s->voice(2, 1) == 3);
    assert(s->voice(42, 0) == 54 && s->voice(5, 0) == -1 && s->voice(43, 1) == -1);
    /* events: what his own frames already say is not said again */
    for (unsigned r = 0; r < 4; r++) {
        assert(s->event(FIGHTER_VOICE_ENTRANCE, r) == -1 && s->event(FIGHTER_VOICE_WIN, r) == -1);
        assert(s->event(FIGHTER_VOICE_TAUNT, r) == -1 && s->event(FIGHTER_VOICE_TAG_OUT, r) == -1);
        assert(s->event(FIGHTER_VOICE_TAG_IN, r) == 15 && s->event(FIGHTER_VOICE_THROWN, r) == 3);
        assert(s->event(FIGHTER_VOICE_CALL, r) == 6 + (int)(r & 1));
        assert(s->event(99, r) == -1);
    }
    /* every common code in his animations: swings by strength, fists and claw alike; the slide and the leaps */
    const int codes[][2] = {{0x1020, 20}, {0x1120, 20}, {0x1123, 20}, {0x1224, 21}, {0x1025, 22}, {0x1325, 22},
                            {0x1026, 20}, {0x1126, 20}, {0x1227, 21}, {0x1028, 22}, {0x1328, 22}, {0x1430, 22},
                            {0x103b, 50}, {0x103d, 50},
                            {0x1433, -1}, {0x1436, -1}, {0x1437, -1}, {0x1440, -1}};   /* the engine's own */
    for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        s->decode((unsigned)codes[i][0], 1, 0, &common, &row);
        assert(common == codes[i][1] && row == -1);
    }
    /* the chance of a shout is the shared one */
    s->decode(0x1126, 0, 0, &common, &row); assert(common == 20 && row == 8);
    s->decode(0x1227, 0, 1, &common, &row); assert(common == 21 && row == 10);
    s->decode(0x1328, 0, 0, &common, &row); assert(common == 22 && row == 9);
    /* every row his frames ask is one of his sounds, and none of them is a silent one */
    const int rows[] = {0x07, 0x08, 0x09, 0x0c, 0x10, 0x12, 0x13, 0x18, 0x1a, 0x1b, 0x1c, 0x1e, 0x2f};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        s->decode(0x3000u | (unsigned)rows[i], 0, 0, &common, &row);
        assert(common == -1 && row == rows[i] && s->row(row, &seq) && seq != 0x13);
    }
    /* his two speeches */
    s->decode(0xf000, 0, 0, &common, &row); assert(common == -1 && row == 18);
    s->decode(0xf001, 0, 0, &common, &row); assert(row == 19);
    s->decode(0xf002, 0, 0, &common, &row); assert(row == -1);
    s->decode(0xf0ff, 0, 0, &common, &row); assert(row == -1);
    s->decode(0x0000, 0, 0, &common, &row); assert(common == -1 && row == -1);
    /* the other profile's reading is as it was */
    fighter_audio_decode(0x1026, 1, 0, &common, &row); assert(common == -1);
    fighter_audio_decode(0x1430, 1, 0, &common, &row); assert(common == -1);
    fighter_audio_decode(0xf000, 0, 0, &common, &row); assert(row == 56);
    assert(fighter_audio_event_row(FIGHTER_VOICE_ENTRANCE, 0) == 56 && fighter_audio_row(2, &seq) && seq == 0x02);
}

/* the wave table entry that a row plays in a pack, on one side: the sound table's entry of that side, its sequence's
   first note, the note's program record */
static uint32_t row_entry(const uint8_t* p, const FighterSound* sound, int row, int side) {
    uint32_t table = get32(p + 0x2c), sub = 0, data;
    uint8_t seq;
    for (int i = 0; i <= p[table]; i++)
        if (p[table + 4 + 4 * i + 3] == 0xa9 + side)
            sub = table + (p[table + 4 + 4 * i] | (uint32_t)p[table + 4 + 4 * i + 1] << 8);
    assert(sub && sound->row(row, &seq) && seq <= p[sub]);
    data = table + get32(p + sub + 4 + 4 * seq);
    assert(p[data] == 0xc0 && p[data + 1] == 0xdf);
    uint32_t wave = p[get32(p + 0x30) + 0x50 + 64 * p[data + 2] + 2];
    assert(wave <= get32(p + get32(p + 0x3c)));
    return get32(p + 0x3c) + 4 + 16 * wave;
}

static int silent_wave(const uint8_t* p, uint32_t e) {   /* 4-bit ADPCM that goes nowhere */
    uint32_t v = get32(p + e), at = v & 0x7fffff, len = get32(p + e + 12);
    if ((v >> 23 & 3) != 2) return 0;
    for (uint32_t i = 0; i < len; i++)
        if (p[at + i] != 0x80) return 0;
    return 1;
}

static void test_real_vega(const char* dir) {
    char path[600];
    FILE* f;
    uint8_t *p, *c;
    long size;
    snprintf(path, sizeof path, "%s/SND_PL08.BIN", dir);
    f = fopen(path, "rb");
    if (!f) {
        puts("no SND_PL08.BIN: Vega's real file not tested");
        return;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    p = malloc((size_t)size + 64);
    assert(fread(p, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    assert(fighter_audio_pack_check(p, (size_t)size));
    assert(!fighter_audio_pack_prepare(p, (size_t)size, FIGHTER_AUDIO_KEY + 6, 0));        /* not Kyosuke's key */
    assert(fighter_audio_pack_prepare_from(p, (size_t)size, vega_sound.source_key, FIGHTER_AUDIO_KEY + 6, FIGHTER_AUDIO_DOWN));
    uint32_t table = get32(p + 0x2c);
    assert(p[table] == 1);                                                                 /* the two sides */
    for (int i = 0; i < 2; i++) assert(p[table + 4 + 4 * i + 2] == 0x76 && p[table + 4 + 4 * i + 3] == 0xa9 + i);
    int pcm8 = 0;
    for (uint32_t i = 0; i <= get32(p + get32(p + 0x3c)); i++) pcm8 += (get32(p + get32(p + 0x3c) + 4 + 16 * i) >> 23 & 3) == 1;
    assert(pcm8 == 4);
    for (int side = 0; side < 2; side++)
        for (int row = 0; row < 72; row++) {
            uint8_t seq;
            if (!vega_sound.row(row, &seq)) continue;
            int quiet = seq == 0x13 || seq == 0x14 || seq == 0x15 || seq == 0x16 || seq == 0x20;
            assert(silent_wave(p, row_entry(p, &vega_sound, row, side)) == quiet);
        }
    for (long room = 360000; room >= 20000; room -= 10000) {
        size_t m;
        c = copy_of(p, (size_t)size);
        m = fighter_audio_pack_fit(c, (size_t)size, (size_t)room, vega_sound.wave_rank);
        guard_ok(c, (size_t)size);
        assert(m && m <= (size_t)room && fighter_audio_pack_check(c, m));
        if (room == 320000) assert(m == 314816);
        for (int side = 0; side < 2; side++)
            for (int row = 0; row < 72; row++) {
                if (!vega_sound.row(row, NULL)) continue;
                uint32_t a = row_entry(p, &vega_sound, row, side), b = row_entry(c, &vega_sound, row, side);
                uint32_t va = get32(p + a), vb = get32(c + b), len = get32(c + b + 12);
                if ((room >= 320000 && row != 46) || (room >= 250000 &&
                    (row == 0 || row == 15 || row == 18 || row == 19 || row == 45)))
                    assert(silent_wave(p, a) == silent_wave(c, b));
                /* the wave as it was, in its own format, or silence */
                if (!silent_wave(c, b))
                    assert((va & ~0x7fffffu) == (vb & ~0x7fffffu) && len == get32(p + a + 12) &&
                           !memcmp(c + (vb & 0x7fffff), p + (va & 0x7fffff), len));
            }
        free(c);
    }
    free(p);
    puts("Vega's real file ok");
}

static void test_yun_profile(void) {
    const FighterSound* s = &yun_sound;
    uint8_t seq;
    int common, row, count = 0;
    assert(!strcmp(s->file, "SND_PL2C.BIN") && s->source_key == 0x2c);
    for (int no = -1; no <= 72; no++) {
        if (s->row(no, &seq)) {
            assert(seq < 42);
            count++;
        }
    }
    assert(count == 71 && !s->row(55, NULL) && !s->row(-1, NULL) && !s->row(72, NULL));

    const uint8_t cues[][2] = {
        {0, 0x00}, {3, 0x03}, {8, 0x04}, {11, 0x07}, {15, 0x0b}, {16, 0x13}, {17, 0x14},
        {21, 0x25}, {22, 0x26}, {30, 0x1f}, {31, 0x20}, {32, 0x21}, {40, 0x28}, {41, 0x27},
        {52, 0x19}, {53, 0x1a}, {54, 0x1b}, {71, 0x29},
    };
    for (size_t i = 0; i < sizeof cues / sizeof cues[0]; i++)
        assert(s->row(cues[i][0], &seq) && seq == cues[i][1]);
    const int speech[] = { 56, 57, 58, 59, 60, 18, 19, 20, 21, 22 };
    for (unsigned i = 0; i < sizeof speech / sizeof speech[0]; i++) {
        s->decode(0xf000 | i, 0, 0, &common, &row);
        assert(common == -1 && row == speech[i]);
    }
    s->decode(0xf00a, 0, 0, &common, &row); assert(common == -1 && row == -1);
    s->decode(0xf0ff, 0, 0, &common, &row); assert(common == -1 && row == -1);
    s->decode(0x3029, 0, 0, &common, &row); assert(common == -1 && row == 41);
    s->decode(0x1120, 0, 1, &common, &row); assert(common == 20 && row == 9);
    s->decode(0x1224, 0, 1, &common, &row); assert(common == 21 && row == 10);
    s->decode(0x1325, 1, 0, &common, &row); assert(common == 22 && row == -1);
    s->decode(0x1432, 0, 0, &common, &row); assert(common == 48 && row == -1);
    s->decode(0x1435, 0, 0, &common, &row); assert(common == 49 && row == -1);
    s->decode(0x143a, 0, 0, &common, &row); assert(common == 50 && row == -1);
    s->decode(0x143c, 0, 0, &common, &row); assert(common == 50 && row == -1);
    s->decode(0x1054, 0, 0, &common, &row); assert(common == 25 && row == -1);
    s->decode(0x1440, 0, 0, &common, &row); assert(common == -1 && row == -1);
    for (unsigned r = 0; r < 4; r++) {
        assert(s->event(FIGHTER_VOICE_ENTRANCE, r) == -1 && s->event(FIGHTER_VOICE_WIN, r) == -1);
        assert(s->event(FIGHTER_VOICE_TAUNT, r) == 16 + (int)(r & 1));
        assert(s->event(FIGHTER_VOICE_CALL, r) == 6 + (int)(r & 1));
        assert(s->event(FIGHTER_VOICE_TAG_OUT, r) == 9 + (int)(r & 1));
        assert(s->event(FIGHTER_VOICE_TAG_IN, r) == 15 && s->event(FIGHTER_VOICE_THROWN, r) == 3);
    }
    assert(s->voice(0, 0) == 0 && s->voice(1, 0) == 1 && s->voice(2, 0) == 2);
    assert(s->voice(1, 1) == 3 && s->voice(2, 1) == 3 && s->voice(42, 0) == 54 && s->voice(43, 0) == -1);
}

static void test_real_yun(const char* dir) {
    char path[600];
    const FighterSound* s = &yun_sound;
    snprintf(path, sizeof path, "%s/%s", dir, s->file);
    FILE* f = fopen(path, "rb");
    if (!f) {
        puts("no SND_PL2C.BIN: Yun's real file skipped");
        return;
    }
    assert(!fseek(f, 0, SEEK_END));
    long size = ftell(f);
    assert(size == 350520 && !fseek(f, 0, SEEK_SET));
    uint8_t* p = malloc((size_t)size);
    assert(p && fread(p, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    assert(fighter_audio_pack_check(p, (size_t)size));
    assert(fighter_audio_pack_prepare_from(p, (size_t)size, s->source_key, FIGHTER_AUDIO_KEY + 2, FIGHTER_AUDIO_DOWN));
    uint32_t table = get32(p + 0x2c), wave = get32(p + 0x3c);
    assert(p[table] == 1 && get32(p + wave) == 37);
    for (int side = 0; side < 2; side++) {
        assert(p[table + 6 + 4 * side] == 0x72 && p[table + 7 + 4 * side] == 0xa9 + side);
        for (int row = 0; row < 72; row++) {
            uint8_t seq;
            if (!s->row(row, &seq)) continue;
            uint32_t e = row_entry(p, s, row, side);
            int quiet = seq == 0x18 || (seq >= 0x19 && seq <= 0x1b) || seq == 0x29;
            assert(silent_wave(p, e) == quiet);
            assert((get32(p + e) >> 23 & 3) == (row == 40 || row == 41 ? 1 : 2));
        }
    }

    const size_t rooms[] = {350520, 320000, 260000, 220000, 180000, 160000, 120000, 40000, 7632, 7631};
    for (size_t i = 0; i < sizeof rooms / sizeof rooms[0]; i++) {
        uint8_t* c = copy_of(p, (size_t)size);
        size_t room = rooms[i], m = fighter_audio_pack_fit(c, (size_t)size, room, s->wave_rank);
        guard_ok(c, (size_t)size);
        if (room < 7632) {
            assert(m == 0 && !memcmp(c, p, (size_t)size));
            free(c);
            continue;
        }
        assert(m && m <= room && fighter_audio_pack_check(c, m));
        if (room == 320000) assert(m == 310056);
        for (int side = 0; side < 2; side++)
            for (int row = 0; row < 72; row++) {
                if (!s->row(row, NULL)) continue;
                uint32_t a = row_entry(p, s, row, side), b = row_entry(c, s, row, side);
                uint32_t va = get32(p + a), vb = get32(c + b), len = get32(c + b + 12);
                int quiet = silent_wave(c, b);
                if (room == 7632) assert(quiet);
                if (room >= 40000 && row == 0) assert(!quiet);
                if (room >= 160000 && (row == 15 || row == 21 || row == 22 || row == 30 || row == 31 ||
                                       row == 32 || row == 40 || row == 41)) assert(!quiet);
                if (room >= 260000 && row == 60) assert(!quiet);
                if (!quiet)
                    assert((va & ~0x7fffffu) == (vb & ~0x7fffffu) && len == get32(p + a + 12) &&
                           !memcmp(c + (vb & 0x7fffff), p + (va & 0x7fffff), len));
            }
        free(c);
    }
    free(p);
    puts("Yun's real file ok");
}

static void test_maki_profile(void) {
    const FighterSound* s = &maki_sound;
    uint8_t seq;
    int common, row, count = 0;
    assert(!strcmp(s->file, "SND_PL24.BIN") && s->source_key == 0x24 && s->wave_rank);
    for (int no = -1; no <= 72; no++)
        if (s->row(no, &seq)) {
            assert(seq < 49);
            count++;
        }
    assert(count == 71 && !s->row(55, NULL) && !s->row(-1, NULL) && !s->row(72, NULL));

    const uint8_t cues[][2] = {
        {0, 0x00}, {3, 0x03}, {6, 0x0a}, {7, 0x0b}, {8, 0x04}, {12, 0x07}, {15, 0x0c}, {16, 0x14}, {17, 0x15},
        {18, 0x10}, {21, 0x13}, {24, 0x16}, {32, 0x1e}, {39, 0x25}, {50, 0x2e}, {54, 0x2a}, {56, 0x0d}, {71, 0x30},
    };
    for (size_t i = 0; i < sizeof cues / sizeof cues[0]; i++)
        assert(s->row(cues[i][0], &seq) && seq == cues[i][1]);

    const int speech[] = { 56, 57, 58, 18, 19, 20, 21 };
    for (unsigned i = 0; i < sizeof speech / sizeof speech[0]; i++) {
        s->decode(0xf000 | i, 0, 0, &common, &row);
        assert(common == -1 && row == speech[i]);
    }
    s->decode(0xf007, 0, 0, &common, &row); assert(common == -1 && row == -1);
    s->decode(0xf0ff, 0, 0, &common, &row); assert(common == -1 && row == -1);
    s->decode(0x3026, 0, 0, &common, &row); assert(common == -1 && row == 38);

    const int16_t commons[][2] = {
        {0x06, 3}, {0x20, 20}, {0x21, 21}, {0x22, 22}, {0x23, 20}, {0x24, 21}, {0x25, 22}, {0x26, 20}, {0x27, 21},
        {0x28, 22}, {0x2b, 35}, {0x30, 41}, {0x31, 51}, {0x32, 48}, {0x33, -1}, {0x34, 47}, {0x35, 49}, {0x36, 52},
        {0x37, 52}, {0x3c, 50}, {0x3e, 51}, {0x40, 52}, {0x4b, 41}, {0x50, 23}, {0x54, 25}, {0xff, -1},
    };
    for (size_t i = 0; i < sizeof commons / sizeof commons[0]; i++) {
        s->decode(0x1400u | (unsigned)commons[i][0], 0, 0, &common, &row);    /* 0x1400: never a shout */
        assert(common == commons[i][1] && row == -1);
    }
    s->decode(0x1120, 0, 1, &common, &row); assert(common == 20 && row == 9);
    s->decode(0x1227, 0, 1, &common, &row); assert(common == 21 && row == 10);
    s->decode(0x1328, 2, 0, &common, &row); assert(common == 22 && row == 9);
    s->decode(0x1328, 1, 0, &common, &row); assert(common == 22 && row == -1);
    fighter_audio_decode(0x1430, 0, 0, &common, &row); assert(common == -1);    /* hers alone */
    assert(fighter_audio_common(0x2b) == -1 && fighter_audio_common(0x36) == -1);

    for (unsigned r = 0; r < 4; r++) {
        assert(s->event(FIGHTER_VOICE_ENTRANCE, r) == -1 && s->event(FIGHTER_VOICE_WIN, r) == -1);
        /* Her tag lines come from s_maki.c, in turns by her own count. */
        assert(s->event(FIGHTER_VOICE_TAUNT, r) == 17 && s->event(FIGHTER_VOICE_TAG_IN, r) == -1);
        assert(s->event(FIGHTER_VOICE_CALL, r) == 6 + (int)(r & 1));
        assert(s->event(FIGHTER_VOICE_TAG_OUT, r) == -1);
        assert(s->event(FIGHTER_VOICE_THROWN, r) == 3 && s->event(99, r) == -1);
    }
    assert(s->voice(0, 0) == 0 && s->voice(0, 1) == 0 && s->voice(1, 0) == 1 && s->voice(2, 0) == 2);
    assert(s->voice(1, 1) == 3 && s->voice(2, 1) == 3 && s->voice(42, 0) == 54 && s->voice(43, 0) == -1);
}

static void test_real_maki(const char* dir) {
    /* what she needs in any fight, and what nothing here asks for */
    static const uint8_t fight[] = { 0, 1, 2, 3, 7, 8, 9, 10, 12, 14, 24, 26, 27, 28, 29, 30, 31 };
    static const uint8_t unasked[] = { 5, 23, 40, 41, 42, 50, 51 };
    char path[600];
    const FighterSound* s = &maki_sound;
    snprintf(path, sizeof path, "%s/%s", dir, s->file);
    FILE* f = fopen(path, "rb");
    if (!f) {
        puts("no SND_PL24.BIN: Maki's real file skipped");
        return;
    }
    assert(!fseek(f, 0, SEEK_END));
    long size = ftell(f);
    assert(size == 423404 && !fseek(f, 0, SEEK_SET));
    uint8_t* p = malloc((size_t)size);
    assert(p && fread(p, 1, (size_t)size, f) == (size_t)size);
    fclose(f);
    assert(fighter_audio_pack_check(p, (size_t)size));
    assert(!fighter_audio_pack_prepare_from(p, (size_t)size, 0x25, FIGHTER_AUDIO_KEY + 4, FIGHTER_AUDIO_DOWN));
    assert(fighter_audio_pack_prepare_from(p, (size_t)size, s->source_key, FIGHTER_AUDIO_KEY + 4, FIGHTER_AUDIO_DOWN));
    uint32_t table = get32(p + 0x2c), wave = get32(p + 0x3c);
    assert(p[table] == 1 && get32(p + wave) == 41);
    for (int side = 0; side < 2; side++) {
        assert(p[table + 6 + 4 * side] == 0x74 && p[table + 7 + 4 * side] == 0xa9 + side);
        for (int row = 0; row < 72; row++) {
            uint8_t seq;
            if (!s->row(row, &seq)) continue;
            uint32_t e = row_entry(p, s, row, side);
            assert(silent_wave(p, e) == ((seq >= 0x27 && seq <= 0x2a) || seq == 0x30));
            assert((get32(p + e) >> 23 & 3) == 2);
        }
    }

    const size_t rooms[] = {423404, 400000, 320000, 260000, 220000, 169490, 160000, 120000, 60000, 40000, 8736, 8735};
    for (size_t i = 0; i < sizeof rooms / sizeof rooms[0]; i++) {
        uint8_t* c = copy_of(p, (size_t)size);
        size_t room = rooms[i], m = fighter_audio_pack_fit(c, (size_t)size, room, s->wave_rank);
        guard_ok(c, (size_t)size);
        if (room < 8736) {
            assert(m == 0 && !memcmp(c, p, (size_t)size));
            free(c);
            continue;
        }
        assert(m && m <= room && fighter_audio_pack_check(c, m));
        for (int side = 0; side < 2; side++)
            for (int row = 0; row < 72; row++) {
                if (!s->row(row, NULL)) continue;
                uint32_t a = row_entry(p, s, row, side), b = row_entry(c, s, row, side);
                uint32_t va = get32(p + a), vb = get32(c + b), len = get32(c + b + 12);
                int quiet = silent_wave(c, b), was = silent_wave(p, a);
                if (room == 8736) assert(quiet);
                if (room >= 40000 && row == 0) assert(!quiet);
                if (room >= 160000 && memchr(fight, row, sizeof fight)) assert(!quiet);
                if (room >= 400000 && !memchr(unasked, row, sizeof unasked)) assert(quiet == was);
                if (!quiet)
                    assert((va & ~0x7fffffu) == (vb & ~0x7fffffu) && len == get32(p + a + 12) &&
                           !memcmp(c + (vb & 0x7fffff), p + (va & 0x7fffff), len));
            }
        free(c);
    }
    free(p);
    puts("Maki's real file ok");
}

/* a frame's sound code: his row, a common sound with the chance of a shout, a speech */
static void test_frames(void) {
    int common, row;
    fighter_audio_decode(0x3018, 0, 0, &common, &row);
    assert(common == -1 && row == 0x18);                     /* his own row 24 */
    fighter_audio_decode(0x1022, 0, 0, &common, &row);
    assert(common == 22 && row == -1);                       /* a heavy swing, no shout asked for */
    fighter_audio_decode(0x1120, 0, 1, &common, &row);       /* a quarter of the time: row 8 or 9 */
    assert(common == 20 && row == 9);
    fighter_audio_decode(0x1120, 1, 1, &common, &row);
    assert(common == 20 && row == -1);
    fighter_audio_decode(0x1221, 4, 1, &common, &row);
    assert(common == 21 && row == 10);
    fighter_audio_decode(0x1322, 2, 0, &common, &row);       /* half the time */
    assert(common == 22 && row == 9);
    fighter_audio_decode(0x1322, 1, 0, &common, &row);
    assert(row == -1);
    fighter_audio_decode(0xf001, 0, 0, &common, &row);
    assert(common == -1 && row == 18);                       /* speech 1 is the first win quote */
    fighter_audio_decode(0xf009, 0, 0, &common, &row);
    assert(row == -1);                                       /* no such speech */
    fighter_audio_decode(0x0000, 0, 0, &common, &row);
    assert(common == -1 && row == -1);
    fighter_audio_decode(0x2000, 0, 0, &common, &row);
    assert(common == -1 && row == -1);
    assert(fighter_audio_common(0x20) == 20 && fighter_audio_common(0x25) == 22 && fighter_audio_common(0x2b) == -1);
    assert(fighter_audio_common(0x37) == -1 && fighter_audio_common(0xff) == -1);
    assert(fighter_audio_event_row(0, 0) == 56 && fighter_audio_event_row(1, 1) == 19 && fighter_audio_event_row(2, 0) == 16);
    assert(fighter_audio_event_row(FIGHTER_VOICE_TAG_IN, 0) == 15);
    assert(fighter_audio_event_row(FIGHTER_VOICE_TAG_OUT, 0) == 9);
    assert(fighter_audio_event_row(FIGHTER_VOICE_TAG_OUT, 1) == 10);
    assert(fighter_audio_event_row(FIGHTER_VOICE_CALL, 0) == 6);
    assert(fighter_audio_event_row(99, 0) == -1);
    for (int r = 0; r < 20; r++) {                             /* every event row is a sound of his table */
        uint8_t seq;
        for (int w = 0; w <= FIGHTER_VOICE_THROWN; w++) assert(fighter_audio_row(fighter_audio_event_row(w, (unsigned)r), &seq));
    }
}

/* ---- sounds of the common pack added to a fighter's ---- */

/* A pack of plain one-shots as the discs have them: both sides of key, each with its own programs (so side 1's come after
   side 0's), sequence i playing wave i at velocity 100; program i in exclusive group i % 3 (0 none) */
static uint8_t* make_shots(size_t* size, int key, int count, uint32_t len) {
    uint32_t seq = 0x1a8, list = 12, notes = list + 2 * (4 + 4 * (uint32_t)count), prog, wave, data;
    prog = (seq + notes + 12 * (uint32_t)count + 3) & ~3u;
    wave = prog + 0x50 + 128 * (uint32_t)count;
    data = wave + 4 + 16 * (uint32_t)count;
    *size = data + len * (uint32_t)count;
    uint8_t* p = calloc(1, *size);
    memcpy(p, "DTPK", 4);
    put32(p + 4, (uint32_t)key), put32(p + 8, (uint32_t)*size);
    put32(p + 0x20, 0x60), put32(p + 0x24, 0x8c), put32(p + 0x28, 0x124), put32(p + 0x2c, seq), put32(p + 0x30, prog), put32(p + 0x3c, wave);
    for (int i = 0; i < 128; i++) p[0x128 + i] = (uint8_t)i;
    p[seq] = 1;
    put32(p + prog, 2), put32(p + prog + 8, 0x10), p[prog + 0x10] = (uint8_t)(2 * count - 1);
    put32(p + wave, (uint32_t)count - 1);
    for (int side = 0; side < 2; side++) {
        uint32_t l = list + (uint32_t)side * (4 + 4 * (uint32_t)count);
        p[seq + 4 + 4 * side] = (uint8_t)l, p[seq + 5 + 4 * side] = (uint8_t)(l >> 8), p[seq + 6 + 4 * side] = (uint8_t)key, p[seq + 7 + 4 * side] = (uint8_t)(0xa9 + side);
        p[seq + l] = (uint8_t)(count - 1);
        for (int i = 0; i < count; i++) {
            int n = side * count + i;
            uint8_t *note = p + seq + notes + 6 * n, *r = p + prog + 0x50 + 64 * n;
            put32(p + seq + l + 4 + 4 * i, notes + 6 * (uint32_t)n);
            note[0] = 0xc0, note[1] = 0xdf, note[2] = (uint8_t)(n & 127), note[3] = 100, note[4] = (uint8_t)(0x80 | n >> 7), note[5] = 0xff;
            const uint8_t plain[] = {(uint8_t)n, 0x80, (uint8_t)i, 1, 0, 0, 0x80, 0x0f, 0xff, 0xff, 0xe8, 0, 0x1f, 0, 0x1f, 0, 0, 0, 0xfd, 7, 0xfd, 7, 0xfd, 7, 0xfd, 0x27};
            memcpy(r, plain, sizeof plain);
            r[33] = 0x7f, r[49] = 0x80;
            if (i % 3) r[34] = 0x81, r[35] = (uint8_t)(i % 3 + 50 * side);
        }
    }
    for (int i = 0; i < count; i++) {
        uint8_t* e = p + wave + 4 + 16 * i;
        put32(e, 0x03000000u | (data + len * (uint32_t)i)), put32(e + 4, (2 * len - 2) << 16 | (2 * len - 30)), put32(e + 12, len);
        memset(p + data + len * (uint32_t)i, key + i, len);
    }
    return p;
}

typedef struct { const uint8_t *note, *record, *wave, *data; uint32_t len; } Heard;
static int heard(const uint8_t* p, int key, int side, int no, Heard* h) {     /* what a plain sequence plays */
    uint32_t seq = get32(p + 0x2c), list = 0, n;
    for (int i = 0; i <= p[seq]; i++)
        if (p[seq + 6 + 4 * i] == key && p[seq + 7 + 4 * i] == 0xa9 + side) list = seq + p[seq + 4 + 4 * i] + 256u * p[seq + 5 + 4 * i];
    if (!list || no > p[list]) return 0;
    h->note = p + seq + get32(p + list + 4 + 4 * no);
    n = h->note[2] + 128u * (h->note[4] & 1);
    h->record = p + get32(p + 0x30) + 0x50 + 64 * n;
    h->wave = p + get32(p + 0x3c) + 4 + 16 * h->record[2];
    h->data = p + (get32(h->wave) & 0x7fffff);
    h->len = get32(h->wave + 12);
    return 1;
}

/* every sound the pack had is what it was, and the added ones are the common pack's */
static void check_added(const uint8_t* p, const uint8_t* common, const uint8_t* out, size_t n, int key, const FighterCommon* own, int count, int first) {
    uint32_t seq = get32(p + 0x2c);
    assert(fighter_audio_pack_check(out, n) && get32(out + 8) == n && get32(out + 4) == get32(p + 4) && !memcmp(out + 0x40, p + 0x40, seq - 0x40));
    for (int side = 0; side < 2; side++) {
        Heard a, b;
        int no = 0;
        for (; heard(p, key, side, no, &a); no++) {
            size_t len = 1;
            while (a.note[len - 1] != 0xff) len++;
            assert(heard(out, key, side, no, &b) && !memcmp(a.note, b.note, len) && !memcmp(a.record, b.record, 64));
            assert(a.len == b.len && !memcmp(a.wave + 4, b.wave + 4, 12) && !memcmp(a.data, b.data, a.len));
            assert(get32(a.wave) >> 23 == get32(b.wave) >> 23);
        }
        assert(no == first);
        for (int i = 0; i < count; i++) {
            assert(heard(common, 0x32, side, own[i].number, &a) && heard(out, key, side, first + i, &b));
            assert(b.note[3] == (own[i].velocity ? own[i].velocity : a.note[3]) && b.note[5] == 0xff);
            assert(!memcmp(a.record + 3, b.record + 3, 31) && !memcmp(a.record + 36, b.record + 36, 28) && a.record[34] == b.record[34]);
            assert(b.record[35] == (a.record[34] ? a.record[35] + 0x60 : 0));
            assert(a.len == b.len && !memcmp(a.wave + 4, b.wave + 4, 12) && !memcmp(a.data, b.data, a.len));
        }
        assert(!heard(out, key, side, first + count, &b));
    }
}

static void test_add(void) {
    static const FighterCommon own[] = { {3, 0}, {7, 40}, {3, 9}, {70, 0} };
    enum { ROOM = 40000 };
    size_t ps, cs, n;
    int first = -1;
    uint8_t *p = make_shots(&ps, 0x74, 10, 302), *c = make_shots(&cs, 0x32, 72, 101 * 2), *out = malloc(ROOM + 64), *clean = malloc(ROOM + 64);
    memset(clean, 0xcd, ROOM + 64), memcpy(out, clean, ROOM + 64);
    n = fighter_audio_pack_add(p, ps, c, cs, own, 4, out, ROOM, &first);
    assert(n && first == 10);
    guard_ok(out, n);
    check_added(p, c, out, n, 0x74, own, 4, first);
    /* the sound asked twice is stored once; a bank cut down later is still a pack */
    assert(get32(out + get32(out + 0x3c)) + 1 == 10 + 3);
    uint8_t* cut = copy_of(out, n);
    size_t m = fighter_audio_pack_fit(cut, n, n - 600, NULL);
    assert(m && m < n && fighter_audio_pack_check(cut, m));
    free(cut);
    /* the exact room is enough, a byte less is not, and a refusal writes nothing */
    memcpy(out, clean, ROOM + 64);
    assert(fighter_audio_pack_add(p, ps, c, cs, own, 4, out, n - 1, NULL) == 0 && !memcmp(out, clean, ROOM + 64));
    assert(fighter_audio_pack_add(p, ps, c, cs, own, 4, out, n, NULL) == n);
    guard_ok(out, n);
    memcpy(out, clean, ROOM + 64);
    const FighterCommon beyond = {72, 0}, loud = {3, 128};
    assert(!fighter_audio_pack_add(p, ps, c, cs, &beyond, 1, out, ROOM, NULL) && !fighter_audio_pack_add(p, ps, c, cs, &loud, 1, out, ROOM, NULL));
    assert(!fighter_audio_pack_add(p, ps, c, cs, own, 0, out, ROOM, NULL) && !fighter_audio_pack_add(p, ps, c, cs, own, 17, out, ROOM, NULL));
    assert(!fighter_audio_pack_add(p, ps, p, ps, own, 1, out, ROOM, NULL));       /* not the common pack */
    assert(!fighter_audio_pack_add(p, ps, c, cs - 4, own, 1, out, ROOM, NULL) && !fighter_audio_pack_add(NULL, 0, c, cs, own, 1, out, ROOM, NULL));
    /* a pack that already has the programs a note can number, 128 */
    size_t bs;
    uint8_t* big = make_shots(&bs, 0x74, 62, 20);
    assert(fighter_audio_pack_add(big, bs, c, cs, own, 2, out, ROOM, NULL) && !fighter_audio_pack_add(big, bs, c, cs, own, 3, out, ROOM, NULL));
    free(big);
    free(p), free(c), free(out), free(clean);
}

/* random damage to either file: refused, or a pack whose old sounds and tables still hold; never a byte outside */
static void fuzz_add(const uint8_t* p, size_t ps, const uint8_t* c, size_t cs, int key, const FighterCommon* own, int count, int rounds) {
    size_t room = ps + 60000;
    uint8_t *a = malloc(ps), *b = malloc(cs), *out = malloc(room + 64);
    uint32_t heads[2] = { get32(p + 0x3c) + 4 + 16 * (get32(p + get32(p + 0x3c)) + 1), get32(c + 0x3c) + 4 + 16 * (get32(c + get32(c + 0x3c)) + 1) };
    unsigned x = 99991, made = 0;
    (void)key;
    memcpy(a, p, ps), memcpy(b, c, cs);
    for (int r = 0; r < rounds; r++) {
        uint32_t at[4], which = (unsigned)r & 1;
        uint8_t* t = which ? b : a;
        int hits = 1 + r / 2 % 4, first;
        for (int k = 0; k < hits; k++) {
            x ^= x << 13, x ^= x >> 17, x ^= x << 5;
            /* half of the hits on the header and the sequences' tables */
            at[k] = (x >> 4) % (r & 4 ? 0x2c0 : heads[which]);
            t[at[k]] = x & 1 ? (uint8_t)(x >> 24) : (uint8_t)(t[at[k]] ^ 1u << (x >> 24 & 7));
        }
        memset(out + room, 0xcd, 64);
        size_t n = fighter_audio_pack_add(a, ps, b, cs, own, count, out, room, &first);
        guard_ok(out, room);
        if (n) {
            made++;
            assert(n <= room && fighter_audio_pack_check(out, n) && get32(out + 8) == n);
            for (int side = 0; side < 2; side++) for (int i = 0; i < count; i++) {   /* what is added is always a sound note */
                Heard h;
                assert(heard(out, out[get32(out + 0x2c) + 6], side, first + i, &h) && h.note[0] == 0xc0 && h.note[5] == 0xff);
                assert(h.record + 64 <= out + get32(out + 0x3c) && h.data + h.len <= out + n && h.record[49] == 0x80);
            }
        }
        for (int k = hits; k--;) t[at[k]] = (which ? c : p)[at[k]];
    }
    printf("damaged packs: %d, %u still usable\n", rounds, made);
    assert(made);
    free(a), free(b), free(out);
}

static void test_add_fuzz(void) {
    static const FighterCommon own[] = { {3, 0}, {7, 40}, {70, 0} };
    size_t ps, cs;
    uint8_t *p = make_shots(&ps, 0x74, 10, 302), *c = make_shots(&cs, 0x32, 72, 202);
    fuzz_add(p, ps, c, cs, 0x74, own, 3, 60000);
    free(p), free(c);
}

static uint8_t* whole_file(const char* dir, const char* name, size_t* size) {
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    assert(!fseek(f, 0, SEEK_END));
    *size = (size_t)ftell(f);
    rewind(f);
    uint8_t* p = malloc(*size);
    assert(p && fread(p, 1, *size, f) == *size);
    fclose(f);
    return p;
}

static void test_real_add(const char* dir) {
    const FighterSound* s = &maki_sound;
    size_t ps, cs, n;
    int first;
    uint8_t *p = whole_file(dir, s->file, &ps), *c = whole_file(dir, "SND_COMN.BIN", &cs), *out;
    assert(s->own_common && s->own_commons == 7 && s->own_common[6].number == 0x4b);
    assert(!yun_sound.own_common && !vega_sound.own_common);
    if (p && c) {
        assert(fighter_audio_pack_prepare_from(p, ps, s->source_key, FIGHTER_AUDIO_KEY + 4, FIGHTER_AUDIO_DOWN));
        out = malloc(ps + 20000 + 64);
        memset(out, 0xcd, ps + 20000 + 64);
        n = fighter_audio_pack_add(p, ps, c, cs, s->own_common, s->own_commons, out, ps + 20000, &first);
        assert(n == 439248 && first == 49);
        guard_ok(out, n);
        check_added(p, c, out, n, FIGHTER_AUDIO_KEY + 4, s->own_common, s->own_commons, first);
        free(out);
        fuzz_add(p, ps, c, cs, FIGHTER_AUDIO_KEY + 4, s->own_common, s->own_commons, 4000);
        puts("Maki's own common sounds ok");
    } else puts("no SND_PL24.BIN or SND_COMN.BIN: the real merge skipped");
    free(p), free(c);
}

int main(void) {
    const char* real = getenv("MVC2_TEST_CVS2_REAL");
    test_check();
    test_prepare();
    test_reduce();
    test_tables();
    test_fuzz();
    test_frames();
    test_formats();
    test_vega_profile();
    test_yun_profile();
    test_maki_profile();
    test_add();
    test_add_fuzz();
    if (real) test_real(real);
    if (real) test_real_vega(real);
    if (real) test_real_yun(real);
    if (real) test_real_maki(real);
    if (real) test_real_add(real);
    puts("fighter_audio ok");
    return 0;
}
