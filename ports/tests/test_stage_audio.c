/* Unit test of port/sdl/stage_audio.c and stage_audio_vfs.c. Built with -DSTAGE_AUDIO_NO_NLSND; the disc reader
   (dc_image.c's dc_other_*) is a fake here. With MVC2_TEST_CVS2_REAL=<folder of the disc's files> it also checks every
   real file. */
#include "stage_audio.h"
#include "naomi_host.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>

/* a fake disc reader: an image holds CvS2's files when its contents start with "CVS2" */
struct DC_OTHER { char path[300]; };
static char opened[300];
static int open_images;
void host_log(const char *fmt, ...) { (void)fmt; }
const char *host_save_path(const char *name) { (void)name; return "/nonexistent"; }
DC_OTHER *dc_other_open(const char *path) {
    char head[4] = { 0 };
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t n = fread(head, 1, 4, f);
    fclose(f);
    DC_OTHER *o = calloc(1, sizeof *o);
    snprintf(o->path, sizeof o->path, "%s", path);
    if (n != 4 || memcmp(head, "CVS2", 4)) o->path[0] = 0;   /* another disc */
    else snprintf(opened, sizeof opened, "%s", path);
    open_images++;
    return o;
}
long dc_other_size(DC_OTHER *o, const char *name) { return o->path[0] && !strcmp(name, "ADX_ST00.BIN") ? 5 : -1; }
long dc_other_read(DC_OTHER *o, const char *name, void *buf, long max) {
    if (dc_other_size(o, name) < 0 || max < 5) return -1;
    memcpy(buf, "music", 5);
    return 5;
}
void dc_other_close(DC_OTHER *o) { open_images--; free(o); }

static void put_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs(text, f);
    fclose(f);
}

/* the default file function finds the CvS2 image in mods/stages, its folders, or MVC2_STAGE_DISC */
static void test_disc_search(void) {
    char dir[] = "/tmp/stage_audio_discXXXXXX", p[6][300], buf[8];
    static const char *const names[6] = { "a_other.chd", "b.txt", "c", "c/game.CHD", "elsewhere.gdi", "none" };
    assert(mkdtemp(dir));
    for (int i = 0; i < 6; i++) snprintf(p[i], sizeof p[i], "%s/%s", dir, names[i]);
    unsetenv("MVC2_CVS2_FILES");
    unsetenv("MVC2_STAGE_DISC");
    stage_audio_vfs_dir(p[5]);
    assert(stage_audio_vfs_size("cvs2", "ADX_ST00.BIN") == -1 && !stage_audio_music_present(0));
    put_file(p[0], "MVC2");
    put_file(p[1], "CVS2");                                                /* not an image's name */
    mkdir(p[2], 0700);
    put_file(p[3], "CVS2");
    stage_audio_vfs_dir(dir);
    assert(stage_audio_music_present(0) && !stage_audio_music_present(1) && !strcmp(opened, p[3]));
    assert(stage_audio_vfs_read("cvs2", "ADX_ST00.BIN", buf, sizeof buf) == 5 && !memcmp(buf, "music", 5));
    assert(stage_audio_vfs_size("mvc2", "ADX_ST00.BIN") == -1 && open_images == 1);   /* one image kept open */
    unlink(p[3]);
    put_file(p[4], "CVS2");                                                /* .gdi: found among the folder's too */
    rename(p[4], p[3]);
    stage_audio_vfs_dir(p[5]);
    assert(open_images == 0 && !stage_audio_music_present(0));
    put_file(p[4], "CVS2");
    setenv("MVC2_STAGE_DISC", p[4], 1);
    stage_audio_vfs_dir(p[5]);
    assert(stage_audio_music_present(0) && !strcmp(opened, p[4]));
    unsetenv("MVC2_STAGE_DISC");
    stage_audio_vfs_dir(p[5]);
    assert(open_images == 0);
    unlink(p[0]); unlink(p[1]); unlink(p[3]); unlink(p[4]);
    rmdir(p[2]);
    rmdir(dir);
}

static uint32_t reqs[64], nreq;
static struct { uint32_t port, ch, cmd; int32_t param; } ccs[64];
static unsigned ncc;
static int loads, frees, load_port = -9;
static uint8_t last_pack[0x400];

static int32_t t_seq(uint32_t r) { reqs[nreq++] = r; return 0; }
static int32_t t_ctl(uint32_t p, uint32_t ch, uint32_t cmd, int32_t v) {
    ccs[ncc].port = p; ccs[ncc].ch = ch; ccs[ncc].cmd = cmd; ccs[ncc++].param = v;
    return 0;
}
static int32_t t_load(const void *pack, int32_t port) {
    loads++;
    load_port = port;
    memcpy(last_pack, pack, sizeof last_pack);
    return 0;
}
static int32_t t_free(int32_t port) { (void)port; frees++; return 0; }
static const StageAudioSink rec = { t_seq, t_ctl, t_load, t_free };

static void put16(uint8_t *p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v & 0xffff); }

/* a mono ADX of `blocks` blocks: scale 1, every nibble 2 (a first sample of 2), looping over blocks 1..blocks */
static uint8_t *make_adx(unsigned blocks, int loop, size_t *size) {
    size_t head = 0x40, n = head + blocks * 18;
    uint8_t *a = calloc(1, n);
    put16(a, 0x8000); put16(a + 2, head - 4);
    a[4] = 3; a[5] = 18; a[6] = 4; a[7] = 1;
    put32(a + 8, 32000); put32(a + 12, blocks * 32); put16(a + 16, 500);
    if (loop) { a[0x12] = 3; put32(a + 0x18, 1); put32(a + 0x1c, 32); put32(a + 0x24, blocks * 32); }
    for (unsigned b = 0; b < blocks; b++) {
        uint8_t *p = a + head + b * 18;
        put16(p, 0);   /* scale 1 */
        memset(p + 2, 0x22, 16);
    }
    *size = n;
    return a;
}

static uint8_t *make_pack(int type, size_t *size) {
    size_t n = 0x400;
    uint8_t *p = calloc(1, n);
    uint32_t v = (uint32_t)n, table = 0x100, curves = 0x200;
    memcpy(p, "DTPK", 4);
    v = 0x36 + type; memcpy(p + 4, &v, 4);
    v = (uint32_t)n; memcpy(p + 8, &v, 4);
    memcpy(p + 0x2c, &table, 4);
    memcpy(p + 0x28, &curves, 4);                   /* one velocity curve: 0 to 254 */
    for (int k = 0; k < 128; k++) p[curves + 4 + k] = (uint8_t)(2 * k);
    p[table] = 1;                                   /* two entries */
    for (int k = 0; k < 2; k++) { p[table + 4 + 4 * k + 2] = 0x3c + type; p[table + 4 + 4 * k + 3] = 0xa9; }
    *size = n;
    return p;
}

int main(void) {
    /* names, slots and files */
    assert(stage_audio_music_slot(0, 0) == -1 && stage_audio_music_slot(12, 0) == -1);
    assert(stage_audio_music_slot(1, 0) == 0 && stage_audio_music_slot(9, 7) == 8);
    assert(stage_audio_music_slot(10, 0) == 9 && stage_audio_music_slot(10, 1) == 11 && stage_audio_music_slot(11, 5) == 10);
    assert(!strcmp(stage_audio_music_stem(0), "cvs2_aomori") && !strcmp(stage_audio_music_file(10), "ADX_ST0B.BIN"));
    assert(!strcmp(stage_audio_music_file(11), "ADX_ST0A.BIN") && stage_audio_music_base(11) == 9 && stage_audio_music_base(0) == -1);
    for (int i = 0; i < STAGE_AUDIO_MUSIC; i++)
        for (int j = i + 1; j < STAGE_AUDIO_MUSIC; j++)
            assert(strcmp(stage_audio_music_stem(i), stage_audio_music_stem(j)) && strcmp(stage_audio_music_file(i), stage_audio_music_file(j)));

    /* ADX decoding, looping and rejects */
    size_t size;
    uint8_t *a = make_adx(4, 1, &size);
    StageAdx *adx = stage_adx_open(a, size);
    assert(adx && stage_adx_rate(adx) == 32000 && stage_adx_channels(adx) == 1);
    int16_t pcm[400];
    assert(stage_adx_read(adx, pcm, 400) == 400 && pcm[0] == 2);          /* looped past its 128 samples */
    stage_adx_close(adx);
    a = make_adx(4, 0, &size);
    adx = stage_adx_open(a, size);
    assert(stage_adx_read(adx, pcm, 400) == 128);
    stage_adx_rewind(adx);
    assert(stage_adx_read(adx, pcm, 10) == 10 && pcm[0] == 2);
    stage_adx_close(adx);
    a = make_adx(4, 0, &size);
    a[0] = 0;
    assert(stage_adx_open(a, size) == NULL);                              /* takes and frees the buffer */
    a = make_adx(4, 0, &size);
    put32(a + 12, 1000000);                                               /* more samples than bytes: cut */
    adx = stage_adx_open(a, size);
    assert(adx && stage_adx_read(adx, pcm, 400) == 128);
    stage_adx_close(adx);
    assert(stage_adx_open(NULL, 0) == NULL);

    /* the sound rows follow their chains and stay in the table */
    uint8_t rows[8][8];
    assert(stage_audio_se_rows(5, 3, rows) == 1 && rows[0][3] == 5 && rows[0][2] == 0x40);   /* London */
    assert(stage_audio_se_rows(11, 13, rows) == 1 && rows[0][2] == 0x45);                    /* Training uses ST09's */
    assert(stage_audio_se_rows(1, 9, rows) == 0 && stage_audio_se_rows(0, 0, rows) == 0 && stage_audio_se_rows(1, -1, rows) == 0);

    /* the pack: its key is moved, bad ones refused */
    for (int t = 0; t < 10; t++) {
        uint8_t *p = make_pack(t, &size);
        assert(stage_audio_pack_prepare(p, size, t) && p[0x100 + 4 + 2] == 0x3c + t + 0x14 && p[0x100 + 8 + 2] == 0x3c + t + 0x14);
        assert(p[0x204] == 0 && p[0x204 + 8] == 0 && p[0x204 + 27] == 1 && p[0x204 + 127] == 201 && !p[0x284]);   /* 10 dB down */
        assert(!stage_audio_pack_prepare(p, size, t));                    /* a moved key is no stage's own */
        free(p);
    }
    uint8_t *bad = make_pack(0, &size);
    bad[0] = 'X';
    assert(!stage_audio_pack_prepare(bad, size, 0));
    free(bad);

    /* effects: nothing before a load, nothing for another stage, then the CvS2 requests on the new port and key */
    stage_audio_set_sink(&rec);
    host_stage_se(1, 0, 0);
    assert(nreq == 0 && ncc == 0);
    setenv("MVC2_CVS2_FILES", "/nonexistent", 1);
    stage_audio_se_begin(1);
    assert(loads == 0);                                                   /* no file: silent, harmless */
    stage_audio_se_end();
    assert(frees == 0);
    {
        /* a folder with a fake ST00 pack */
        char dir[] = "/tmp/stage_audio_testXXXXXX";
        assert(mkdtemp(dir));
        uint8_t *p = make_pack(0, &size);
        char path[300];
        snprintf(path, sizeof path, "%s/SND_ST00.BIN", dir);
        FILE *f = fopen(path, "wb");
        fwrite(p, 1, size, f);
        fclose(f);
        free(p);
        setenv("MVC2_CVS2_FILES", dir, 1);
        stage_audio_se_begin(1);
        assert(loads == 1 && load_port == STAGE_AUDIO_SE_PORT && last_pack[0x100 + 6] == 0x50);
        host_stage_se(1, 4, 9);                                           /* a panned sound: asked pan, then volume, then the request */
        assert(ncc == 2 && ccs[0].ch == 16 && ccs[0].cmd == 0x2ab0 && ccs[0].param == 2 && ccs[1].cmd == 0x27b0);
        assert(nreq == 1 && reqs[0] == (0u << 16 | 0x50u << 8 | 0xa9));
        host_stage_se(1, 3, 0);                                           /* a fixed sound: sequence 4 */
        assert(nreq == 2 && reqs[1] == (4u << 16 | 0x50u << 8 | 0xa9));
        host_stage_se(2, 0, 0);                                           /* another stage's: ignored */
        assert(nreq == 2);
        host_stage_se_vol(1, 8, 100);
        assert(ccs[ncc - 1].cmd == 0x07b0 && ccs[ncc - 1].ch == 16);
        host_stage_se_pan(1, 8, 15);
        assert(ccs[ncc - 1].cmd == 0x0ab0 && ccs[ncc - 1].param == 16);
        host_stage_se_off(1);
        assert(ccs[ncc - 1].ch == 16 && ccs[ncc - 1].param == 0);
        stage_audio_set_se_enabled(0);
        unsigned before = nreq;
        host_stage_se(1, 0, 0);
        assert(nreq == before);
        stage_audio_set_se_enabled(1);
        stage_audio_se_end();
        assert(frees == 1);
        host_stage_se(1, 0, 0);
        assert(nreq == before);
        unlink(path);
        rmdir(dir);
    }

    /* the real files, when the folder is given */
    const char *real = getenv("MVC2_TEST_CVS2_REAL");
    if (real) {
        setenv("MVC2_CVS2_FILES", real, 1);
        for (int s = 0; s < STAGE_AUDIO_MUSIC; s++) {
            StageAdx *x = stage_audio_music_open(s);
            assert(x);
            int16_t buf[4096];
            assert(stage_adx_read(x, buf, 2048) == 2048);
            printf("%s: %u Hz, %u ch\n", stage_audio_music_stem(s), stage_adx_rate(x), stage_adx_channels(x));
            stage_adx_close(x);
        }
        for (int t = 0; t < 10; t++) {
            char name[24];
            snprintf(name, sizeof name, "SND_ST%02X.BIN", t);
            long n = stage_audio_vfs_size("cvs2", name);
            uint8_t *p = malloc((size_t)n);
            assert(stage_audio_vfs_read("cvs2", name, p, n) == n && stage_audio_pack_prepare(p, (size_t)n, t));
            free(p);
        }
        puts("real files ok");
    }
    test_disc_search();
    puts("stage_audio ok");
    return 0;
}
