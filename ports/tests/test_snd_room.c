/* The default run uses synthetic banks and no audio. Pass the prepared
   data directory to exercise the real driver across team changes too. */
#include "dc_vfs.h"
#include "fighter_audio.h"
#include "fighter_mods.h"
#include "maki_audio.h"
#include "maki_moves.h"
#include "snd.h"
#include "stage_mods.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int32_t nlsndInit(const void* driver, int32_t mode);
int32_t nlsndPackLoad(const void* pack, int32_t port);
int32_t nlsndPackFree(int32_t port);
int32_t nlsndRemainMem(void);
int32_t nlsndStreamInit(int16_t mono, int16_t stereo, int16_t mode, int16_t count);

enum { BASE = 0x10000, CLASSIC = 0x200000 - BASE - 0x4000, LARGE = 0x800000 - BASE - 0x4000, PACK = 1024 * 1024, STAGE = 129452, COMMON = 931284 };

uint32_t host_ram_size = 16u << 20;
int board_resim;
unsigned board_runs;
static unsigned frame;
unsigned host_frame(void) { return frame; }
void host_log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); puts(""); }
void* host_keep_block(size_t n) { static void* p; free(p); return p = calloc(1, n); }
const char* config_get(const char* key) { (void)key; return NULL; }
int config_set(const char* key, const char* value) { (void)key; (void)value; return 0; }

static int registered, installed, team[6], stage;
static const FighterSound sound = { "SND_TEST.BIN", 0x25, fighter_audio_row, fighter_audio_mvc2_voice, fighter_audio_event_row, fighter_audio_decode, NULL, NULL, 0 };
static FighterDef defs[FIGHTER_EXTRA_CAPACITY];
static const char* data_dir;
static const char maki_bank[] = "sounds/cvs2_SND_PL24.BIN", common_bank[] = "sounds/cvs2_SND_COMN.BIN";
static const char* bank_of(int id, const char* name) {
    return id != PL_MAKI ? NULL : !strcmp(name, maki_sound.file) ? maki_bank : !strcmp(name, "SND_COMN.BIN") ? common_bank : NULL;
}

static long file_bytes(const char* name, void* data, long capacity) {
    char path[4096];
    int n = snprintf(path, sizeof path, "%s/%s", data_dir, name);
    assert(n > 0 && (size_t)n < sizeof path);
    FILE* f = fopen(path, "rb");
    assert(f && fseek(f, 0, SEEK_END) == 0);
    long size = ftell(f);
    assert(size > 0);
    if (data) {
        rewind(f);
        assert(size <= capacity && fread(data, 1, size, f) == (size_t)size);
    }
    fclose(f);
    return size;
}

const FighterDef* host_fighter_def(int id) { return registered && fighter_extra(id) ? &defs[id - FIGHTER_FIRST] : NULL; }
int host_fighter_id(int work) { return work >= 0 && work < 6 ? team[work] : -1; }
int host_fighter_work(int work) { return host_fighter_def(host_fighter_id(work)) != NULL; }
int host_stage_kind(void) { return stage; }
int host_stage_mod_kind(int id) { return id; }
long vfs_size(int game, const char* name) { (void)game; (void)name; return 155416; }   /* MvC2's largest */
long host_fighter_file_size(int id, const char* name) {
    if (data_dir) return bank_of(id, name) ? file_bytes(bank_of(id, name), NULL, 0) : -1;
    return installed ? PACK : -1;
}

static void put(uint8_t* p, uint32_t at, uint32_t v) { memcpy(p + at, &v, 4); }
static void header(uint8_t* p, uint32_t id, uint32_t size) { memcpy(p, "DTPK", 4); put(p, 4, id); put(p, 8, size); }

/* a pack as large as the reader takes: two waves, the first a silence */
long host_fighter_file_read(int id, const char* name, void* data, long size) {
    uint8_t* p = data;
    if (data_dir) {
        assert(bank_of(id, name));
        return file_bytes(bank_of(id, name), data, size);
    }
    assert(size == PACK);
    memset(p, 0, (size_t)size);
    header(p, (uint32_t)id, PACK);
    put(p, 0x2c, 0x40);
    put(p, 0x30, 0x60);
    put(p, 0x3c, 0xf0);
    p[0x40] = 1;
    p[0x46] = p[0x4a] = 0x25;
    p[0x47] = 0xa9;
    p[0x4b] = 0xaa;
    put(p, 0xf0, 1);
    put(p, 0xf4, 0x114);
    put(p, 0x100, 4);
    put(p, 0x104, 0x118);
    put(p, 0x110, PACK - 0x118);
    return size;
}

static int32_t plain(int port, uint32_t size) {
    uint8_t p[16] = {0};
    header(p, 0x1000u + (uint32_t)port, size);
    return nlsndPackLoad(p, port);      /* only the header is read with the sound off */
}

static void start(void) {
    static uint8_t driver[0x100];
    put(driver, 0xc4, 0x6e0);
    put(driver, 0x54, sizeof driver);
    put(driver, 0x84, BASE);
    assert(nlsndInit(driver, 0) == 0);
    assert(nlsndRemainMem() == CLASSIC);                        /* what the game is told, in every case */
    assert(plain(1, COMMON) == 0 && nlsndRemainMem() == CLASSIC - COMMON);
}

static int play(int frames) {
    int peak = 0;
    while (frames--) {
        const int16_t* pcm;
        int n = snd_frame(&pcm);
        ++frame;
        for (int i = 0; i < n * 2; i++)
            if (abs(pcm[i]) > peak) peak = abs(pcm[i]);
    }
    return peak;
}

static void live_team(const int ids[6]) {
    static uint8_t buffer[PACK];
    const void* own = NULL;
    int port = -1;
    for (int i = 7; i >= 2; --i) nlsndPackFree(i);
    for (int i = 0; i < 6; ++i) {
        host_fighter_audio_attach(i, -1);
        team[i] = ids[i];
    }
    for (int i = 0; i < 6; ++i) {
        if (ids[i] != PL_MAKI) continue;
        if (!own) {
            long size;
            port = i + 2;
            own = host_fighter_audio_pack(i, host_snd_room(), &size);
            assert(own && size == 439248);          /* with her seven sounds of the common pack */
        }
        host_fighter_audio_attach(i, port);
        assert(!host_fighter_audio_ready(i));
    }
    if (own) assert(nlsndPackLoad(own, port) == 0);
    for (int i = 0; i < 6; ++i) {
        if (ids[i] == PL_MAKI) continue;
        char path[48];
        snprintf(path, sizeof path, "sounds/PL%02X_VOI.BIN", ids[i]);
        file_bytes(path, buffer, sizeof buffer);
        assert(nlsndPackLoad(buffer, i + 2) == 0);
    }
    play(60);
    for (int i = 0; i < 6; ++i) {
        assert(host_fighter_audio_ready(i) == (ids[i] == PL_MAKI));
        if (ids[i] != PL_MAKI) continue;
        assert(play(8) < 16);
        host_fighter_se(i, 6, 0);
        assert(play(90) > 300);
        /* her braking is in her own bank, a fist's swing is MvC2's */
        assert(play(8) < 16 && host_fighter_frame_se(i, 0x104b, 0) == -1 && play(40) > 300);
        assert(host_fighter_frame_se(i, 0x1020, 0) == 20 && play(8) < 16);
    }
}

static void live_driver(void) {
    static uint8_t driver[65536], common[COMMON];
    const int mirror[] = {PL_MAKI, 0, PL_MAKI, 1, 2, PL_MAKI};
    const int base[] = {3, 4, 5, 6, 7, 8};
    const int mixed[] = {1, PL_MAKI, 2, 3, 4, 5};
    file_bytes("system/AICADRV.BIN", driver, sizeof driver);
    file_bytes("sounds/SE_COMN.BIN", common, sizeof common);
    registered = 1;
    defs[PL_MAKI - FIGHTER_FIRST].sound = &maki_sound;
    for (int pass = 0; pass < 2; ++pass) {
        assert(nlsndInit(driver, 0) == 0);
        for (int i = 0; i < 6; ++i) assert(!host_fighter_audio_ready(i));
        assert(nlsndPackLoad(common, 1) == 0);
        assert(nlsndStreamInit(0, 2, 0, 0) == 0);
        live_team(mirror);
        live_team(base);
        live_team(mixed);
        live_team(base);
        live_team(mirror);
        snd_free();
    }
    puts("Maki played on both sides after team changes and a driver restart");
}

static void test_music_peaks(void) {
    int16_t effects[2 * 512], music[2 * 512];
    for (int offset = 0; offset <= 256; offset += 256) {
        snd_mix_local(NULL, NULL, 0);
        memset(effects, 0, sizeof effects);
        for (int i = 0; i < 512; ++i) {
            music[2 * i] = INT16_MIN;
            music[2 * i + 1] = 24000;
        }
        snd_mix_local(effects, music, 512);
        assert(!memcmp(effects, music, sizeof music));
        memset(effects, 0, sizeof effects);
        effects[2 * offset] = INT16_MIN;
        snd_mix_local(effects, music, 512);
        assert(effects[2 * offset] < -32760 && effects[2 * offset] > INT16_MIN);
        /* A peak in the left channel must not make the right channel jump,
           even if the peak is the very first sample of this block. */
        int previous = 24000;
        for (int i = 0; i < 512; ++i) {
            assert(abs(effects[2 * i + 1] - previous) < 100);
            previous = effects[2 * i + 1];
        }
        assert(previous > 12000 && previous < 15000);
    }
    snd_mix_local(NULL, NULL, 0);
}

int main(int argc, char** argv) {
    test_music_peaks();
    static const char* const names[6] = {"a", "b", "c", "d", "e", "f"};
    const char* own[6] = {0};
    unsigned char same[6] = {0, 1, 2, 3, 4, 5};
    const void* pack[6];
    long size[6];
    int i;
    assert(argc == 1 || argc == 2);
    data_dir = argc == 2 ? argv[1] : NULL;
    setenv("MVC2_SOUND", data_dir ? "1" : "0", 1);
    unsetenv("MVC2_SNDRAM");
    unsetenv("MVC2_FIGHTER_ROOM");
    for (i = 0; i < FIGHTER_EXTRA_CAPACITY; i++) {
        defs[i].id = FIGHTER_FIRST + i;
        defs[i].sound = &sound;
    }
    if (data_dir) {
        live_driver();
        return 0;
    }

    /* netplay (nothing registered), or his files missing: the Dreamcast's RAM */
    for (i = 0; i < 2; i++) {
        registered = i;
        start();
        assert(host_snd_room() == nlsndRemainMem());
        host_snd_additions(1);
        assert(plain(2, CLASSIC - COMMON + 4) == -4);
    }

    /* installed: there is more, but a fight without him is held to the same limit */
    installed = 1;
    start();
    assert(host_snd_room() == LARGE - COMMON);
    assert(plain(2, CLASSIC - COMMON + 4) == -4 && plain(2, CLASSIC - COMMON) == 0 && nlsndPackFree(2) == 0);

    /* six different ones with the largest banks there can be, and a Capcom vs. SNK 2 stage */
    for (i = 0; i < 6; i++) team[i] = FIGHTER_FIRST + i;
    for (i = 0; i < 6; i++) host_fighter_audio_attach(i, -1);
    for (i = 0; i < 6; i++) {
        pack[i] = host_fighter_audio_pack(i, host_fighter_audio_room(i, own, same, 1), &size[i]);
        assert(pack[i] && size[i] == PACK);                     /* whole */
        host_fighter_audio_attach(i, i + 2);
        assert(!host_fighter_audio_ready(i));                   /* only queued */
    }
    for (i = 0; i < 6; i++) {
        assert(nlsndPackLoad(pack[i], i + 2) == 0);
        assert(host_fighter_audio_ready(i));
    }
    assert(plain(0, STAGE) == 0);
    assert(nlsndRemainMem() == CLASSIC - COMMON - 6 * PACK - STAGE && host_snd_room() > 0);
    /* a port taken from him is not his any more */
    assert(nlsndPackFree(7) == 0 && !host_fighter_audio_ready(5));
    assert(plain(7, PACK) == 0 && !host_fighter_audio_ready(5));  /* same size, different pack */
    assert(nlsndPackFree(7) == 0 && plain(7, 1000) == 0 && !host_fighter_audio_ready(5));
    for (i = 0; i < 8; i++) if (i != 1) assert(nlsndPackFree(i) == 0);

    /* the next fight has none: the old limit again */
    for (i = 0; i < 6; i++) team[i] = i;
    for (i = 0; i < 6; i++) host_fighter_audio_attach(i, -1);
    assert(plain(2, CLASSIC - COMMON + 4) == -4 && nlsndRemainMem() == CLASSIC - COMMON);

    /* asked to keep the Dreamcast's RAM, the bank is cut or turned down, never said to be in */
    setenv("MVC2_SNDRAM", "2", 1);
    start();
    team[0] = FIGHTER_FIRST;
    own[0] = NULL;
    for (i = 1; i < 6; i++) own[i] = names[i];
    long room = host_fighter_audio_room(0, own, same, 1);
    assert(room < PACK);
    pack[0] = host_fighter_audio_pack(0, room, &size[0]);
    assert(pack[0] && size[0] <= room);
    host_fighter_audio_attach(0, 2);
    assert(plain(3, CLASSIC - COMMON) == 0 && nlsndPackLoad(pack[0], 2) == -4 && !host_fighter_audio_ready(0));
    puts("snd_room ok");
    return 0;
}
