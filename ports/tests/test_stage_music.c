/* The local music worker's order for a CvS2 stage's slot, with the real worker, decoders and file function: the
   player's replacement, then the disc's ADX, else nothing (Training's own music goes on). The disc's files are
   small fake ADX in a folder (MVC2_CVS2_FILES); each source is told apart by the level of its first sample. */
#include "stage_audio.h"
#include "stage_music.h"
#include "naomi_host.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void host_log(const char* fmt, ...) { (void)fmt; }
const char* host_save_path(const char* name) { return name; }
DC_OTHER* dc_other_open(const char* path) { (void)path; return NULL; }
long dc_other_size(DC_OTHER* image, const char* name) { (void)image; (void)name; return -1; }
long dc_other_read(DC_OTHER* image, const char* name, void* buf, long max) { (void)image; (void)name; (void)buf; (void)max; return -1; }
void dc_other_close(DC_OTHER* image) { (void)image; }

static char root[] = "/tmp/stage_music_testXXXXXX";

static const char* path(const char* name) {
    static char p[4][400];
    static int i;
    i = (i + 1) % 4;
    snprintf(p[i], sizeof p[i], "%s/%s", root, name);
    return p[i];
}

static void put16(uint8_t* p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void put32(uint8_t* p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v & 0xffff); }

/* mono 44.1 kHz, its first sample `level` (every block: scale level - 1, first nibble 1) */
static void disc_file(const char* name, int level) {
    uint8_t a[0x40 + 64 * 18] = { 0 };
    put16(a, 0x8000); put16(a + 2, 0x40 - 4);
    a[4] = 3; a[5] = 18; a[6] = 4; a[7] = 1;
    put32(a + 8, 44100); put32(a + 12, 64 * 32); put16(a + 16, 500);
    for (int b = 0; b < 64; b++) {
        put16(a + 0x40 + b * 18, (unsigned)level - 1);
        a[0x40 + b * 18 + 2] = 0x10;
    }
    FILE* f = fopen(path(name), "wb");
    assert(f);
    fwrite(a, 1, sizeof a, f);
    fclose(f);
}

/* a mono WAV of 5 s: a square wave of 441 Hz between `level` and -`level` */
static void tone(const char* name, int level) {
    enum { N = 5 * 44100 };
    static int16_t pcm[N];
    const uint32_t bytes = sizeof pcm, riff = bytes + 36;
    uint8_t h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
                      0x44, 0xac, 0, 0, 0x88, 0x58, 1, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a' };
    memcpy(h + 4, &riff, 4);
    memcpy(h + 40, &bytes, 4);
    for (int i = 0; i < N; i++) pcm[i] = (int16_t)(i / 50 % 2 ? -level : level);
    FILE* f = fopen(path(name), "wb");
    assert(f);
    fwrite(h, 1, sizeof h, f);
    fwrite(pcm, 1, bytes, f);
    fclose(f);
}

/* a mono WAV holding `level` throughout */
static void replacement(const char* name, int level) {
    enum { N = 2048 };
    uint8_t h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
                      0x44, 0xac, 0, 0, 0x88, 0x58, 1, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0x10, 0, 0 };
    int16_t pcm[N];
    h[4] = 36; h[5] = 0x10;
    for (int i = 0; i < N; i++) pcm[i] = (int16_t)level;
    FILE* f = fopen(path(name), "wb");
    assert(f);
    fwrite(h, 1, sizeof h, f);
    fwrite(pcm, 2, N, f);
    fclose(f);
}

/* the disc files' levels as heard: each slot's song is turned down by its own loudness */
enum { LEVEL_00 = 57, LEVEL_09 = 135, LEVEL_0A = 182, LEVEL_0B = 276 };

/* the first sample of the slot's music, 0 when the worker offers none for it */
static int first_level(int slot) {
    int local;
    int16_t pcm[64];
    stage_music_start(STAGE_MUSIC_CVS2 + slot);
    for (int i = 0; i < 400; i++) {
        if (stage_music_read(pcm, 32, &local) > 0) {
            assert(local == (pcm[0] >= 1000 ? 32 : 0));
            assert(stage_music_expected());
            return pcm[0];
        }
        usleep(2000);
    }
    assert(!stage_music_expected());
    return 0;
}

static void start(void) {
    stage_music_init(path("mods/music"));
}

int main(void) {
#ifdef MVC2_SDL3
    extern void test_music_menu(void);
    test_music_menu();
#endif
    assert(mkdtemp(root));
    assert(!mkdir(path("mods"), 0700) && !mkdir(path("mods/music"), 0700) && !mkdir(path("mods/music/stages"), 0700));
    assert(!mkdir(path("disc"), 0700));
    setenv("MVC2_CVS2_FILES", path("disc"), 1);

    /* no disc files and no replacement: nothing, Training's own music goes on */
    start();
    assert(first_level(0) == 0 && first_level(9) == 0 && first_level(11) == 0);
    stage_music_finish();

    /* the disc's tracks, each slot its own file */
    disc_file("disc/ADX_ST00.BIN", 100);
    disc_file("disc/ADX_ST09.BIN", 200);
    disc_file("disc/ADX_ST0A.BIN", 300);
    disc_file("disc/ADX_ST0B.BIN", 400);
    start();
    assert(first_level(0) == LEVEL_00 && first_level(9) == LEVEL_09 && first_level(11) == LEVEL_0A && first_level(10) == LEVEL_0B);
    assert(first_level(1) == 0);                                  /* that file is not there */
    stage_music_finish();

    /* a replacement wins over the disc; cvs2_fire also replaces the fire stage's second track */
    replacement("mods/music/stages/cvs2_aomori.wav", 1000);
    replacement("mods/music/stages/CVS2_Fire.WAV", 2000);
    replacement("mods/music/stages/cvs2_shanghai.wav", 3000);
    start();
    assert(first_level(0) == 1000 && first_level(9) == 2000 && first_level(11) == 2000 && first_level(1) == 3000);
    assert(first_level(10) == LEVEL_0B);
    stage_music_finish();

    /* Displayed names win over older aliases of the same format, regardless
       of directory order. Keep the two training themes independent. */
    replacement("mods/music/stages/aomori.wav", 1100);
    replacement("mods/music/stages/AOMORI.WAV", 1200);
    replacement("mods/music/stages/Burning_City.WAV", 2100);
    replacement("mods/music/stages/training_grid.wav", 1300);
    replacement("mods/music/stages/training.wav", 1400);
    start();
    assert(first_level(0) == 1100 && first_level(9) == 2100 && first_level(11) == 2100);
    assert(first_level(10) == 1300);
    stage_music_finish();
    assert(!unlink(path("mods/music/stages/aomori.wav")));
    assert(!unlink(path("mods/music/stages/AOMORI.WAV")));
    assert(!unlink(path("mods/music/stages/Burning_City.WAV")));
    assert(!unlink(path("mods/music/stages/training_grid.wav")));
    assert(!unlink(path("mods/music/stages/training.wav")));

    /* cvs2_fire_alt is the second track's own */
    assert(!rename(path("mods/music/stages/CVS2_Fire.WAV"), path("mods/music/stages/cvs2_fire_alt.wav")));
    start();
    assert(first_level(9) == LEVEL_09 && first_level(11) == 2000);
    stage_music_finish();

    /* a replacement that does not decode falls back to the disc; without ST0A the second track is ST09 */
    FILE* bad = fopen(path("mods/music/stages/cvs2_aomori.wav"), "wb");
    fputs("not a wav", bad);
    fclose(bad);
    assert(!unlink(path("mods/music/stages/cvs2_fire_alt.wav")) && !unlink(path("disc/ADX_ST0A.BIN")));
    start();
    assert(first_level(0) == LEVEL_00 && first_level(11) == LEVEL_09);
    stage_music_finish();

    /* No startup penalty or loudness normalization. The mixer applies the stage trim once. */
    tone("mods/music/stages/cvs2_aomori.wav", 32000);
    tone("mods/music/stages/cvs2_shanghai.wav", 2000);
    start();
    assert(first_level(0) == 32000 && first_level(1) == 2000);
    stage_music_start(STAGE_MUSIC_MENU);
    assert(first_level(0) == 32000);
    stage_music_finish();
    tone("mods/music/stages/cvs2_aomori.wav", 16000);
    start();
    assert(first_level(0) == 16000);
    stage_music_finish();

    unlink(path("mods/music/stages/cvs2_aomori.wav"));
    unlink(path("mods/music/stages/cvs2_shanghai.wav"));
    unlink(path("disc/ADX_ST00.BIN"));
    unlink(path("disc/ADX_ST09.BIN"));
    unlink(path("disc/ADX_ST0B.BIN"));
    rmdir(path("disc"));
    rmdir(path("mods/music/stages"));
    rmdir(path("mods/music"));
    rmdir(path("mods"));
    rmdir(root);
    puts("stage_music ok");
    return 0;
}
