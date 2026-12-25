/*
 * test_vfs.c  The typed data folder and first-run setup (dc_vfs.c, setup_discs.c): classification, extraction, a
 * manifest that is cut short or changed, running with no disc, the old flat disc/ folder, the headless step
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "setup_discs.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int vfs_image_source_open(const char* path, VfsSource* out, char* err, size_t err_size) {
    (void)path; (void)out;
    snprintf(err, err_size, "no images in the test");
    return 0;
}

static char root[1100];

static void rm_rf(const char* p) {
    char cmd[1300];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", p);
    if (system(cmd) != 0) {
        printf("rm failed\n");
    }
}

static void put(const char* dir, const char* name, size_t size, unsigned seed) {
    char path[1500], d[1500], *s;
    FILE* f;
    size_t i;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    snprintf(d, sizeof d, "%s", path);
    s = strrchr(d, '/');
    *s = 0;
    vfs_mkdirs(d);
    f = fopen(path, "wb");
    for (i = 0; i < size; i++) {
        fputc((int)((i * 31 + seed + (i >> 8)) & 0xff), f);
    }
    fclose(f);
}

static const struct { const char* n; unsigned s; } mvc2_id[] = {
    { "1ST_READ.BIN", 1809817 }, { "AICADRV.BIN", 59264 }, { "FONT.BIN", 73792 }, { "SELTEX.BIN", 1591990 },
    { "PL00_DAT.BIN", 557408 }, { "PL3A_DAT.BIN", 464448 }, { "STG00POL.BIN", 173976 }, { "ADX_SELC.BIN", 417792 },
};

/* a made-up Marvel vs. Capcom 2 USA disc as loose files */
static void make_mvc2(const char* dir, int extras) {
    unsigned i;
    for (i = 0; i < sizeof mvc2_id / sizeof mvc2_id[0]; i++) {
        put(dir, mvc2_id[i].n, mvc2_id[i].s, i);
    }
    if (extras) {
        put(dir, "PL00_VOI.BIN", 3000, 20);
        put(dir, "S_PL00A.BIN", 1400, 21);
        put(dir, "DM08CAB.BIN", 2048, 22);
        put(dir, "EFKYPOL.BIN", 999, 23);
        put(dir, "SE_COMN.BIN", 777, 24);
        put(dir, "WEIRD.BIN", 5, 25);
        put(dir, "DPETC/CHAT.DPS", 600, 26);
        put(dir, "DPWWW/HELP/HELP1.HTML", 90, 27);
        /* the player's own things beside it, not the disc's */
        put(dir, "umvc2.cfg", 50, 30);
        put(dir, "Marvel vs. Capcom 2 (USA).chd", 4000, 31);
        put(dir, "PUT THE USA DISC'S FILES HERE.txt", 0, 32);
        put(dir, "savegame.bin", 100, 33);
        put(dir, "vmu_save_A1.bin", 100, 34);
    }
}

/* ---- an image in memory ---- */
typedef struct { const char* name; uint64_t size; unsigned seed; } MemFile;
typedef struct { const MemFile* v; int n; int fail_after; int reads; } MemImage;

static int mem_list(void* ctx, VfsAdd add, void* user) {
    MemImage* m = ctx;
    int i;
    for (i = 0; i < m->n; i++) add(user, m->v[i].name, m->v[i].size);
    return 1;
}
static int mem_read(void* ctx, const char* name, uint64_t off, void* buf, uint32_t len) {
    MemImage* m = ctx;
    int i;
    uint32_t k;
    if (m->fail_after >= 0 && m->reads++ >= m->fail_after) return 0;
    for (i = 0; i < m->n; i++) {
        if (strcmp(m->v[i].name, name) == 0) {
            for (k = 0; k < len; k++) ((unsigned char*)buf)[k] = (unsigned char)((off + k) * 7 + m->v[i].seed);
            return 1;
        }
    }
    return 0;
}
static void mem_close(void* ctx) { (void)ctx; }

static const MemFile cvs2_files[] = {
    { "STG00POL.BIN", 274072, 1 }, { "STG00TEX.BIN", 830400, 2 }, { "STG01POL.BIN", 381712, 3 },
    { "STG01TEX.BIN", 769742, 4 }, { "STG02POL.BIN", 147384, 5 }, { "STG02TEX.BIN", 747518, 6 },
    { "STG03POL.BIN", 192784, 7 }, { "STG03TEX.BIN", 701928, 8 }, { "STG04POL.BIN", 344296, 9 },
    { "STG04TEX.BIN", 709108, 10 }, { "STG05POL.BIN", 267528, 11 }, { "STG05TEX.BIN", 487690, 12 },
    { "STG06POL.BIN", 151496, 13 }, { "STG06TEX.BIN", 746794, 14 }, { "STG07POL.BIN", 245536, 15 },
    { "STG07TEX.BIN", 539796, 16 }, { "STG08POL.BIN", 258648, 17 }, { "STG08TEX.BIN", 578182, 18 },
    { "STG09POL.BIN", 130408, 19 }, { "STG09TEX.BIN", 761068, 20 }, { "STG0APOL.BIN", 65416, 21 },
    { "STG0ATEX.BIN", 7204, 22 }, { "STGE1TEX.BIN", 769138, 23 }, { "ADX_ST00.BIN", 3813376, 24 },
    { "SND_ST00.BIN", 56616, 25 }, { "PL00_DAT.BIN", 1000, 26 /* not the port's */ },
    /* Kyosuke and the rest of the stage resources. */
    { "PL25PAK.BIN", 1164032, 27 }, { "PL25_TBL.BIN", 34468, 28 }, { "PL25_HIT.BIN", 12718, 29 },
    { "PL25_FAC.BIN", 67792, 30 }, { "SND_PL25.BIN", 387800, 31 },
    { "STGE2TEX.BIN", 746866, 32 }, { "STGE4TEX.BIN", 708992, 33 }, { "STGE5TEX.BIN", 490966, 34 },
    { "STGE7TEX.BIN", 542404, 35 }, { "ADX_ST01.BIN", 4237312, 36 }, { "ADX_ST02.BIN", 3575808, 37 },
    { "ADX_ST03.BIN", 3926016, 38 }, { "ADX_ST04.BIN", 4229120, 39 }, { "ADX_ST05.BIN", 3758080, 40 },
    { "ADX_ST06.BIN", 3051520, 41 }, { "ADX_ST07.BIN", 2826240, 42 }, { "ADX_ST08.BIN", 2582528, 43 },
    { "ADX_ST09.BIN", 4589568, 44 }, { "ADX_ST0A.BIN", 3971072, 45 }, { "ADX_ST0B.BIN", 2979840, 46 },
    { "SND_COMN.BIN", 712968, 47 }, { "SND_ST01.BIN", 47040, 48 }, { "SND_ST02.BIN", 129144, 49 },
    { "SND_ST03.BIN", 46332, 50 }, { "SND_ST04.BIN", 78560, 51 }, { "SND_ST05.BIN", 129452, 52 },
    { "SND_ST06.BIN", 69880, 53 }, { "SND_ST07.BIN", 82120, 54 }, { "SND_ST08.BIN", 98796, 55 },
    { "SND_ST09.BIN", 113640, 56 },
    { "PL08PAK.BIN", 834560, 57 }, { "PL08_TBL.BIN", 40784, 58 }, { "PL08_HIT.BIN", 27558, 59 },
    { "PL08_FAC.BIN", 87152, 60 }, { "SND_PL08.BIN", 356164, 61 },
    { "PL2CPAK.BIN", 1064096, 62 }, { "PL2C_TBL.BIN", 33672, 63 }, { "PL2C_HIT.BIN", 11722, 64 },
    { "PL2C_FAC.BIN", 85136, 65 }, { "SND_PL2C.BIN", 350520, 66 },
    { "PL24PAK.BIN", 817280, 67 }, { "PL24_TBL.BIN", 28168, 68 }, { "PL24_HIT.BIN", 26886, 69 },
    { "PL24_FAC.BIN", 105456, 70 }, { "SND_PL24.BIN", 423404, 71 },
};
enum { CVS2_V2_SOURCE_COUNT = 56, CVS2_V3_SOURCE_COUNT = 61, CVS2_V4_SOURCE_COUNT = 66,
       CVS2_COUNT = sizeof cvs2_files / sizeof *cvs2_files };

static void expect_mem(VfsSource* s, MemImage* m) { s->ctx = m; s->list = mem_list; s->read = mem_read; s->close = mem_close; }

static void test_classify(void) {
    char rel[200];
    CHECK(strcmp(vfs_type(VFS_MVC2, "1ST_READ.BIN"), "system") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "PL3A_DAT.BIN"), "fighters") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "PL3A_VOI.BIN"), "sounds") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "S_PL3AF.BIN"), "fighters") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "adx_s0b0.bin"), "music") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "STG0APOL.BIN"), "stages") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "DM08CHR.BIN"), "scenes") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "EFKYTEX.BIN"), "effects") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "SELTEX.BIN"), "menus") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "S24RM04.BIN"), "system") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "NOWLOAD2.BIN"), "system") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "DPETC/VOICE.AFS"), "online") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "2_DP.BIN"), "online") == 0);
    CHECK(strcmp(vfs_type(VFS_MVC2, "WHATEVER.XYZ"), "other") == 0);
    CHECK(vfs_type(VFS_MVC2, "../EVIL.BIN") == NULL);
    CHECK(vfs_type(VFS_MVC2, "A/../B") == NULL);
    CHECK(!vfs_rel(VFS_MVC2, "C:\\X.BIN", rel, sizeof rel));
    CHECK(vfs_rel(VFS_CVS2, "STG00POL.BIN", rel, sizeof rel) && strcmp(rel, "stages/cvs2_STG00POL.BIN") == 0);
    CHECK(vfs_rel(VFS_MVC2, "STG00POL.BIN", rel, sizeof rel) && strcmp(rel, "stages/STG00POL.BIN") == 0);
    CHECK(vfs_type(VFS_CVS2, "PL00_DAT.BIN") == NULL);
    CHECK(strcmp(vfs_type(VFS_CVS2, "ADX_ST03.BIN"), "music") == 0);
}

static void test_extract_and_offline(void) {
    char disc[1200], data[1200], path[1500], err[300];
    VfsSource src;
    int r, files;
    uint64_t bytes;
    snprintf(disc, sizeof disc, "%s/disc", root);
    snprintf(data, sizeof data, "%s/data", root);
    make_mvc2(disc, 1);
    CHECK(!vfs_open(data));
    CHECK(vfs_folder_source(disc, &src));
    CHECK(vfs_open(data) == 0);
    vfs_mkdirs(data);
    r = vfs_extract(VFS_MVC2, &src, NULL, err, sizeof err);
    src.close(src.ctx);
    CHECK(r == VFS_OK);
    CHECK(vfs_ready(VFS_MVC2, 1));
    CHECK(!vfs_ready(VFS_CVS2, 0));
    /* the player's own files were not taken */
    CHECK(!vfs_has(VFS_MVC2, "umvc2.cfg") && !vfs_has(VFS_MVC2, "Marvel vs. Capcom 2 (USA).chd"));
    CHECK(!vfs_has(VFS_MVC2, "SAVEGAME.BIN") && !vfs_has(VFS_MVC2, "vmu_save_A1.bin"));
    CHECK(vfs_has(VFS_MVC2, "weird.bin"));     /* case does not matter */
    CHECK(vfs_has(VFS_MVC2, "DPETC/CHAT.DPS") && vfs_has(VFS_MVC2, "DPWWW/HELP/HELP1.HTML"));
    CHECK(vfs_file_count(VFS_MVC2) == 8 + 6 + 2);
    vfs_stats(VFS_MVC2, "stages", &files, &bytes);
    CHECK(files == 1 && bytes == 173976);
    vfs_stats(VFS_MVC2, "online", &files, &bytes);
    CHECK(files == 2);
    CHECK(vfs_path(VFS_MVC2, "1ST_READ.BIN", path, sizeof path) != NULL && strstr(path, "/system/1ST_READ.BIN") != NULL);
    CHECK(access(path, R_OK) == 0);
    snprintf(path, sizeof path, "%s/other/WEIRD.BIN", data);
    CHECK(access(path, R_OK) == 0);
    /* no .part left */
    snprintf(path, sizeof path, "%s/system/1ST_READ.BIN.part", data);
    CHECK(access(path, F_OK) != 0);
    /* the discs and the old folder gone: still ready, from a fresh start */
    rm_rf(disc);
    vfs_close();
    CHECK(vfs_open(data));
    CHECK(vfs_ready(VFS_MVC2, 0) && vfs_size(VFS_MVC2, "1ST_READ.BIN") == 1809817);
    CHECK(setup_status(data, 1).mvc2_ready);
}

static void test_manifest_damage(void) {
    char data[1200], path[1500], keep[1500];
    FILE* f;
    long n;
    char* buf;
    snprintf(data, sizeof data, "%s/data", root);
    snprintf(path, sizeof path, "%s/manifest.txt", data);
    snprintf(keep, sizeof keep, "%s/manifest.keep", data);
    f = fopen(path, "rb");
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)n);
    CHECK(fread(buf, 1, (size_t)n, f) == (size_t)n);
    fclose(f);
    /* cut short */
    f = fopen(path, "wb"); fwrite(buf, 1, (size_t)n / 2, f); fclose(f);
    CHECK(!vfs_open(data) && !vfs_ready(VFS_MVC2, 0) && !setup_status(data, 0).mvc2_ready);
    /* a byte changed */
    buf[n / 3] ^= 1;
    f = fopen(path, "wb"); fwrite(buf, 1, (size_t)n, f); fclose(f);
    CHECK(!vfs_open(data));
    buf[n / 3] ^= 1;
    /* empty and garbage */
    f = fopen(path, "wb"); fclose(f);
    CHECK(!vfs_open(data));
    f = fopen(path, "wb"); fputs("hello\n", f); fclose(f);
    CHECK(!vfs_open(data));
    /* whole again */
    f = fopen(path, "wb"); fwrite(buf, 1, (size_t)n, f); fclose(f);
    CHECK(vfs_open(data) && vfs_ready(VFS_MVC2, 0));
    /* a file cut short is seen by its size; one changed in place only by the checksum */
    snprintf(path, sizeof path, "%s/menus/SELTEX.BIN", data);
    f = fopen(path, "r+b"); fseek(f, 100, SEEK_SET); fputc(0x55, f); fputc(0x66, f); fclose(f);
    CHECK(vfs_ready(VFS_MVC2, 0));
    CHECK(!vfs_ready(VFS_MVC2, 1) && strcmp(vfs_first_bad(VFS_MVC2, 1), "SELTEX.BIN") == 0);
    CHECK(truncate(path, 1000) == 0);
    CHECK(!vfs_ready(VFS_MVC2, 0));
    remove(path);
    CHECK(!vfs_ready(VFS_MVC2, 0));
    free(buf);
}

static void test_cvs2(void) {
    char data[1200], err[300], a[1200], b[1200];
    VfsSource s;
    MemImage m;
    VfsHooks h;
    int r;
    snprintf(data, sizeof data, "%s/data2", root);
    vfs_close();
    vfs_mkdirs(data);
    vfs_open(data);
    m.v = cvs2_files; m.n = CVS2_COUNT; m.fail_after = -1; m.reads = 0;
    expect_mem(&s, &m);
    h.progress = NULL; h.cancel = NULL; h.user = NULL;
    /* a CvS2 disc is not wanted as Marvel vs. Capcom 2 */
    CHECK(vfs_extract(VFS_MVC2, &s, &h, err, sizeof err) == VFS_E_WRONG_GAME && strstr(err, "Capcom vs. SNK 2") != NULL);
    /* A stage-only disc and the previous complete sets lack required files. */
    m.n = 25;
    CHECK(vfs_inspect(&s, VFS_CVS2, err, sizeof err) != VFS_OK);
    m.n = CVS2_V2_SOURCE_COUNT;
    CHECK(vfs_extract(VFS_CVS2, &s, &h, err, sizeof err) == VFS_E_WRONG_REGION);
    CHECK(strstr(err, "PL08PAK.BIN") != NULL && !vfs_ready(VFS_CVS2, 0));
    m.n = CVS2_V3_SOURCE_COUNT;
    CHECK(vfs_extract(VFS_CVS2, &s, &h, err, sizeof err) == VFS_E_WRONG_REGION);
    CHECK(strstr(err, "PL2CPAK.BIN") != NULL && !vfs_ready(VFS_CVS2, 0));
    m.n = CVS2_V4_SOURCE_COUNT;
    CHECK(vfs_extract(VFS_CVS2, &s, &h, err, sizeof err) == VFS_E_WRONG_REGION);
    CHECK(strstr(err, "PL24PAK.BIN") != NULL && !vfs_ready(VFS_CVS2, 0));
    m.n = CVS2_COUNT;
    for (int i = 0; i < CVS2_COUNT; i++) {
        MemFile damaged[CVS2_COUNT];
        if (strcmp(cvs2_files[i].name, "PL00_DAT.BIN") == 0) continue;  /* unused */
        memcpy(damaged, cvs2_files, sizeof damaged);
        damaged[i].size++;
        m.v = damaged;
        CHECK(vfs_inspect(&s, VFS_CVS2, err, sizeof err) == VFS_E_WRONG_REGION);
        CHECK(strstr(err, damaged[i].name) != NULL);
        damaged[i].name = "UNRELATED.BIN";
        CHECK(vfs_inspect(&s, VFS_CVS2, err, sizeof err) != VFS_OK);
    }
    m.v = cvs2_files;
    r = vfs_extract(VFS_CVS2, &s, &h, err, sizeof err);
    CHECK(r == VFS_OK);
    CHECK(vfs_ready(VFS_CVS2, 1) && !vfs_stale(VFS_CVS2));
    CHECK(vfs_file_count(VFS_CVS2) == 70);     /* PL00_DAT is not taken */
    CHECK(vfs_cvs2_table_version == 5);
    for (int i = CVS2_V2_SOURCE_COUNT; i < CVS2_COUNT; i++) {
        const MemFile* file = &cvs2_files[i];
        const char* folder = strncmp(file->name, "SND_", 4) == 0 ? "sounds" : "fighters";
        char relative[128], path[1400];
        snprintf(relative, sizeof relative, "%s/cvs2_%s", folder, file->name);
        snprintf(path, sizeof path, "%s/%s", data, relative);
        CHECK(vfs_rel(VFS_CVS2, file->name, a, sizeof a) && strcmp(a, relative) == 0);
        CHECK(vfs_path(VFS_CVS2, file->name, a, sizeof a) && strcmp(a, path) == 0);
        CHECK(vfs_size(VFS_CVS2, file->name) == (long)file->size);
    }
    CHECK(vfs_has(VFS_CVS2, "PL25PAK.BIN") && vfs_has(VFS_CVS2, "SND_PL25.BIN") && vfs_has(VFS_CVS2, "PL25_HIT.BIN"));
    CHECK(vfs_path(VFS_CVS2, "SND_PL25.BIN", a, sizeof a) && strstr(a, "sounds/cvs2_SND_PL25.BIN"));
    CHECK(vfs_path(VFS_CVS2, "PL25PAK.BIN", a, sizeof a) && strstr(a, "fighters/cvs2_PL25PAK.BIN"));
    CHECK(!vfs_has(VFS_CVS2, "PL00_DAT.BIN"));
    CHECK(vfs_has(VFS_CVS2, "STGE1TEX.BIN") && vfs_has(VFS_CVS2, "ADX_ST00.BIN") && vfs_has(VFS_CVS2, "SND_ST00.BIN"));
    CHECK(vfs_path(VFS_CVS2, "STG00POL.BIN", a, sizeof a) && strstr(a, "stages/cvs2_STG00POL.BIN"));
    CHECK(access(a, R_OK) == 0);
    /* the two games' same-named files do not meet */
    CHECK(!vfs_has(VFS_MVC2, "STG00POL.BIN"));
    /* now Marvel vs. Capcom 2 too, in the same folder */
    {
        char disc[1200];
        VfsSource d;
        snprintf(disc, sizeof disc, "%s/disc2", root);
        make_mvc2(disc, 0);
        CHECK(vfs_folder_source(disc, &d));
        CHECK(vfs_extract(VFS_CVS2, &d, &h, err, sizeof err) == VFS_E_WRONG_GAME && strstr(err, "Marvel") != NULL);
        CHECK(vfs_extract(VFS_MVC2, &d, &h, err, sizeof err) == VFS_OK);
        d.close(d.ctx);
    }
    CHECK(vfs_path(VFS_MVC2, "STG00POL.BIN", b, sizeof b) && strcmp(a, b) != 0);
    CHECK(vfs_ready(VFS_MVC2, 1) && vfs_ready(VFS_CVS2, 1));
    vfs_close();
    CHECK(vfs_open(data) && vfs_ready(VFS_MVC2, 0) && vfs_ready(VFS_CVS2, 0));
    /* a table that has grown: the extracted data says it is stale */
    {
        int now = vfs_cvs2_table_version;
        vfs_cvs2_table_version = now + 1;
        CHECK(vfs_stale(VFS_CVS2) && vfs_ready(VFS_CVS2, 0));
        vfs_cvs2_table_version = now;
        CHECK(!vfs_stale(VFS_CVS2));
    }
}

static void test_wrong_region_and_interrupt(void) {
    char data[1200], err[300];
    static MemFile odd[8];
    VfsSource s;
    MemImage m;
    VfsHooks h = { NULL, NULL, NULL };
    int i;
    snprintf(data, sizeof data, "%s/data3", root);
    vfs_close();
    vfs_mkdirs(data);
    vfs_open(data);
    /* MvC2 with a program of another size: another release */
    for (i = 0; i < 8; i++) { odd[i].name = mvc2_id[i].n; odd[i].size = mvc2_id[i].s + (i == 0); odd[i].seed = (unsigned)i; }
    m.v = odd; m.n = 8; m.fail_after = -1; m.reads = 0;
    expect_mem(&s, &m);
    CHECK(vfs_extract(VFS_MVC2, &s, &h, err, sizeof err) == VFS_E_WRONG_REGION);
    CHECK(strstr(err, "1ST_READ.BIN") != NULL);
    CHECK(!vfs_ready(VFS_MVC2, 0));
    /* nothing like it */
    {
        static const MemFile junk[] = { { "README.TXT", 10, 0 }, { "A.BIN", 4, 0 } };
        m.v = junk; m.n = 2;
        CHECK(vfs_extract(VFS_MVC2, &s, &h, err, sizeof err) == VFS_E_WRONG_GAME);
        CHECK(vfs_extract(VFS_CVS2, &s, &h, err, sizeof err) == VFS_E_WRONG_GAME);
    }
    /* unreadable partway: no manifest is written and no .part is left */
    for (i = 0; i < 8; i++) odd[i].size = mvc2_id[i].s;
    m.v = odd; m.n = 8; m.fail_after = 5; m.reads = 0;
    CHECK(vfs_extract(VFS_MVC2, &s, &h, err, sizeof err) == VFS_E_UNREADABLE);
    CHECK(strstr(err, "could not be read") != NULL);
    CHECK(!vfs_ready(VFS_MVC2, 0));
    vfs_close();
    CHECK(!vfs_open(data));
    {
        char cmd[1500];
        snprintf(cmd, sizeof cmd, "find '%s' -name '*.part' | grep -q .", data);
        CHECK(system(cmd) != 0);
    }
    /* a read-only place */
    vfs_close();
    vfs_open("/proc/nonexistent_mvc2_data");
    m.fail_after = -1;
    CHECK(vfs_extract(VFS_MVC2, &s, &h, err, sizeof err) == VFS_E_WRITE);
}

static int cancel_now(void* u) { (void)u; return 1; }

static void test_cancel(void) {
    char data[1200], err[300];
    VfsSource s;
    MemImage m;
    VfsHooks h = { NULL, cancel_now, NULL };
    snprintf(data, sizeof data, "%s/data4", root);
    vfs_close();
    vfs_mkdirs(data);
    vfs_open(data);
    m.v = cvs2_files; m.n = CVS2_COUNT; m.fail_after = -1; m.reads = 0;
    expect_mem(&s, &m);
    CHECK(vfs_extract(VFS_CVS2, &s, &h, err, sizeof err) == VFS_E_CANCELLED);
    vfs_close();
    CHECK(!vfs_open(data));
}

static void test_detect_and_prepare(void) {
    char base[1200], data[1200], disc[1200];
    SetupFound f[8];
    SetupArgs a;
    char* argv[8];
    FILE* out;
    char buf[4000];
    size_t n;
    int k;
    snprintf(base, sizeof base, "%s/install", root);
    snprintf(disc, sizeof disc, "%s/disc", base);
    make_mvc2(disc, 1);
    put(base, "mods/stages/other/x.txt", 3, 1);
    vfs_close();
    /* the old install: loose files in disc/ with the CHD beside them, nothing in data/ */
    CHECK(setup_status(setup_data_dir(base, data, sizeof data), 0).manifest == 0);
    CHECK(strcmp(data + strlen(data) - 5, "/data") == 0);
    k = setup_detect(base, NULL, f, 8);
    CHECK(k >= 1);
    CHECK(f[0].result == VFS_OK && f[0].game == VFS_MVC2 && !f[0].image);
    CHECK(strcmp(f[0].path, disc) == 0);
    /* the CHD here is only bytes and is not a disc in this test: reported unreadable, never chosen */
    CHECK(k == 1 || f[1].result != VFS_OK);
    /* a folder that is not a disc */
    setup_check(base, VFS_MVC2, &f[0]);
    CHECK(f[0].result == VFS_E_WRONG_GAME && f[0].note[0] != 0);
    setup_check(disc, VFS_CVS2, &f[0]);
    CHECK(f[0].result == VFS_E_WRONG_GAME && strstr(f[0].note, "Marvel") != NULL);
    setup_check("/nonexistent/disc.chd", VFS_MVC2, &f[0]);
    CHECK(f[0].result == VFS_E_UNREADABLE);

    /* the launcher's step */
    memset(&a, 0, sizeof a);
    out = tmpfile();
    CHECK(setup_prepare(&a, data, out) == 3);       /* no disc given */
    rewind(out); n = fread(buf, 1, sizeof buf - 1, out); buf[n] = 0;
    CHECK(strstr(buf, "wrong-input mvc2 no disc was given\n") != NULL);
    fclose(out);
    argv[0] = "mvc2"; argv[1] = "--prepare"; argv[2] = "--disc"; argv[3] = base; argv[4] = "--cvs2-disc"; argv[5] = disc;
    setup_parse_args(6, argv, &a);
    CHECK(a.prepare && a.disc == base && a.cvs2 == disc);
    out = tmpfile();
    CHECK(setup_prepare(&a, data, out) == 2);       /* base is not a disc */
    rewind(out); n = fread(buf, 1, sizeof buf - 1, out); buf[n] = 0;
    CHECK(strstr(buf, "wrong-input mvc2 There are no disc files") != NULL);
    CHECK(strchr(strstr(buf, "wrong-input"), '\n') == buf + strlen(buf) - 1);     /* one line */
    fclose(out);
    /* Partial progress persists, but a second disc is mandatory, including on the next run. */
    a.disc = disc;
    a.cvs2 = NULL;
    out = tmpfile();
    CHECK(setup_prepare(&a, data, out) == 3);
    rewind(out); n = fread(buf, 1, sizeof buf - 1, out); buf[n] = 0;
    CHECK(strstr(buf, "progress 0.") && !strstr(buf, "progress 1 Done"));
    CHECK(strstr(buf, "wrong-input cvs2 "));
    fclose(out);
    rm_rf(disc);
    a.disc = NULL;
    CHECK(setup_status(data, 1).mvc2_ready && !setup_status(data, 0).cvs2_ready);
    CHECK(setup_prepare(&a, data, NULL) == 3);
    a.cvs2 = "";
    CHECK(setup_prepare(&a, data, NULL) == 3);
    a.cvs2 = base;
    out = tmpfile();
    CHECK(setup_prepare(&a, data, out) == 2);
    rewind(out); n = fread(buf, 1, sizeof buf - 1, out); buf[n] = 0;
    CHECK(strstr(buf, "wrong-input cvs2 ") != NULL);
    fclose(out);
    CHECK(setup_status(data, 0).mvc2_ready);
    {
        char second[1400];
        snprintf(second, sizeof second, "%s/mods/fighters/japan", base);
        for (int i = 0; i < CVS2_COUNT; i++)
            put(second, cvs2_files[i].name, cvs2_files[i].size, cvs2_files[i].seed);
        CHECK(setup_detect(base, NULL, f, 8) > 0 && f[0].game == VFS_CVS2 && f[0].result == VFS_OK);
        /* The discs share filenames. Each game can have a separate subfolder under disc/. */
        char japan[1400], usa[1400];
        snprintf(usa, sizeof usa, "%s/disc/mvc2", base);
        snprintf(japan, sizeof japan, "%s/disc/cvs2", base);
        make_mvc2(usa, 0);
        CHECK(!rename(second, japan));
        k = setup_detect(base, NULL, f, 8);
        CHECK(k == 2 && f[0].game == VFS_MVC2 && f[1].game == VFS_CVS2);
        a.cvs2 = japan;
        CHECK(setup_prepare(&a, data, NULL) == 0);
        rm_rf(disc);
    }
    a.cvs2 = NULL;
    out = tmpfile();
    CHECK(setup_prepare(&a, data, out) == 0);
    rewind(out); n = fread(buf, 1, sizeof buf - 1, out); buf[n] = 0;
    CHECK(strcmp(buf, "progress 1 Already built\n") == 0);
    fclose(out);
    CHECK(setup_status(data, 1).cvs2_ready);
    vfs_cvs2_table_version++;
    CHECK(setup_status(data, 0).cvs2_stale && !setup_status(data, 0).cvs2_ready);
    CHECK(setup_prepare(&a, data, NULL) == 3);
    vfs_cvs2_table_version--;
    /* A same-size edit to a fighter file is not a valid migration. */
    put(data, "fighters/cvs2_PL25_HIT.BIN", 12718, 0);
    CHECK(!setup_status(data, 0).cvs2_ready && setup_status(data, 0).mvc2_ready);
    CHECK(setup_prepare(&a, data, NULL) == 3);
    put(data, "fighters/cvs2_PL25_HIT.BIN", 12718, 29);
    CHECK(setup_status(data, 0).cvs2_ready);
    for (int i = CVS2_V2_SOURCE_COUNT; i < CVS2_COUNT; i++) {
        const MemFile* file = &cvs2_files[i];
        char path[1500], relative[128];
        int found = vfs_path(VFS_CVS2, file->name, path, sizeof path) != NULL &&
                    vfs_rel(VFS_CVS2, file->name, relative, sizeof relative);
        CHECK(found);
        if (!found) continue;
        CHECK(remove(path) == 0);
        CHECK(setup_prepare(&a, data, NULL) == 3);
        CHECK(setup_status(data, 0).mvc2_ready);
        put(data, relative, file->size, file->seed);
        CHECK(setup_status(data, 0).cvs2_ready);
    }
    put(data, "stages/cvs2_STG0ATEX.BIN", 7204, 0);
    CHECK(setup_prepare(&a, data, NULL) == 3);
    /* env */
    setenv("RECOMPLAUNCHER_DATA", "/tmp/launcher-x", 1);
    CHECK(strcmp(setup_data_dir(base, data, sizeof data), "/tmp/launcher-x") == 0);
    CHECK(strcmp(setup_cache_dir(data, buf, sizeof buf), "/tmp/launcher-x/cache") == 0);
    unsetenv("RECOMPLAUNCHER_DATA");
    CHECK(setup_is_option("--disc", &k) && k == 2 && setup_is_option("--prepare", &k) && k == 1 && !setup_is_option("disc", &k));
    {
        SetupEntry e[40];
        int cnt = setup_browse(base, e, 40);
        CHECK(cnt >= 3 && strcmp(e[0].name, "..") == 0 && e[1].dir);
    }
}

int main(void) {
    char tmpl[] = "/tmp/mvc2_vfs_XXXXXX";
    if (mkdtemp(tmpl) == NULL) {
        return 1;
    }
    snprintf(root, sizeof root, "%s", tmpl);
    test_classify();
    test_extract_and_offline();
    test_manifest_damage();
    test_cvs2();
    test_wrong_region_and_interrupt();
    test_cancel();
    test_detect_and_prepare();
    rm_rf(root);
    if (failures == 0) {
        printf("test_vfs: all passed\n");
    }
    return failures != 0;
}
