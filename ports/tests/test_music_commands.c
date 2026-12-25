/* Exercise the ADX command boundary and mixer with a synthetic disc and local PCM. */
#include "../port/dc/dc_adx.c"

#include <stdarg.h>

#define CHECK(condition) do { if (!(condition)) fail(__LINE__, #condition); } while (0)

static void fail(int line, const char* condition) {
    fprintf(stderr, "line %d: %s\n", line, condition);
    exit(1);
}

static const uint8_t adx_file[0x38 + 36] = {
    0x80, 0, 0, 0x34, 3, 18, 4, 1, 0, 0, 0xac, 0x44, 0, 0, 0, 64,
    1, 0xf4, 3, 0,
    [0x1b] = 1, [0x23] = 0x38, [0x27] = 64, [0x2b] = 0x38 + 36,
    [0x32] = '(', 'c', ')', 'C', 'R', 'I',
    [0x3a] = 0x23, 0x34, 0x45, 0x56,
    [0x4c] = 0x32, 0x43, 0x54, 0x65
};

struct GDS_FS_HANDLE { int open; };
static struct GDS_FS_HANDLE disc;
static char last_file[32];
static unsigned frame;
static int sound_enabled = 1;
static int active_target = -1;
static int available, expected;
static int ranking_file;
static unsigned announcements;
static SND_MIXER mixer;
static struct {
    unsigned starts, stops, reads, opens, closes;
} calls;

int board_resim;
FRAME_LOG fl;

unsigned host_frame(void) { return frame; }
int snd_enabled(void) { return sound_enabled; }
void snd_set_mixer(SND_MIXER fn) { mixer = fn; }
int32_t snd_stream_request(uint32_t request) {
    if (request == 0x00013ea9) ++announcements;
    else CHECK(request == 0x07402abf);
    return 0;
}

void host_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}

/* The CvS2 stage in play, and no disc image behind stage_audio_vfs.c. */
static int stage_kind;
int host_stage_kind(void) { return stage_kind; }
DC_OTHER* dc_other_open(const char* path) { (void)path; return NULL; }
long dc_other_size(DC_OTHER* image, const char* name) { (void)image; (void)name; return -1; }
long dc_other_read(DC_OTHER* image, const char* name, void* buf, long max) { (void)image; (void)name; (void)buf; (void)max; return -1; }
void dc_other_close(DC_OTHER* image) { (void)image; }
const char* host_save_path(const char* name) { return name; }

GDFS dc_gd_open_host(const char* name) {
    CHECK(!disc.open);
    snprintf(last_file, sizeof last_file, "%s", name);
    ++calls.opens;
    disc.open = 1;
    return &disc;
}

void gdFsClose(GDFS handle) {
    CHECK(handle == &disc && disc.open);
    disc.open = 0;
    ++calls.closes;
}

Sint32 gdFsSeek(GDFS handle, Sint32 sector, Sint32 origin) {
    CHECK(handle == &disc && disc.open && sector == 0 && origin == 0);
    return 0;
}

Sint32 gdFsRead(GDFS handle, Sint32 sectors, void* out) {
    CHECK(handle == &disc && disc.open && sectors >= 1);
    memset(out, 0, (size_t)sectors * GDD_SCT_SIZE);
    memcpy(out, adx_file, sizeof adx_file);
    return 0;
}

void stage_music_start(int target) {
    CHECK(target >= 0 && target < STAGE_MUSIC_TARGETS);
    active_target = target;
    ++calls.starts;
}

void stage_music_stop(void) {
    active_target = -1;
    ++calls.stops;
}

int stage_music_expected(void) { return expected; }
int stage_music_has(int target) { return target == STAGE_MUSIC_RANKING && ranking_file; }

static int disc_tail;

int stage_music_read(int16_t* stereo, int frames, int* local_frames) {
    CHECK(active_target >= 0);
    ++calls.reads;
    int count = available < frames ? available : frames;
    *local_frames = count - disc_tail;
    for (int i = 0; i < count; ++i) {
        stereo[i * 2] = 12000;
        stereo[i * 2 + 1] = -12000;
    }
    return count;
}

static char airship[] = "ADX_S000.BIN";
static char desert[] = "ADX_S010.BIN";
static char abyss2[] = "ADX_S090.BIN";
static char abyss3[] = "ADX_S0A0.BIN";
static char menu[] = "ADX_MENU.BIN";
static char select_bgm[] = "ADX_SELC.BIN";
static char intro[] = "ADX_OPEN.BIN";

static void request(ADXT adxt, int number, char* name, unsigned at) {
    frame = at;
    host_music_request(number);
    ADXT_StartFname(adxt, name);
}

static void test_targets(ADXT adxt) {
    for (int target = 0; target < STAGE_MUSIC_TITLE; ++target) {
        unsigned starts = calls.starts;
        request(adxt, target, airship, 10 + (unsigned)target);
        CHECK(active_target == target && calls.starts == starts + 1);
        CHECK(ADXT_GetStat(adxt) == ADXT_STAT_PLAYING);
    }
    request(adxt, 28, menu, 30);
    CHECK(active_target == STAGE_MUSIC_MENU && strcmp(last_file, menu) == 0);
    unsigned menu_starts = calls.starts, menu_opens = calls.opens;
    host_ranking_music(1);
    CHECK(calls.starts == menu_starts && active_target == STAGE_MUSIC_MENU);
    ranking_file = 1;
    host_ranking_music(1);
    host_ranking_music(1);
    CHECK(calls.starts == menu_starts + 1 && active_target == STAGE_MUSIC_RANKING);
    host_ranking_music(0);
    CHECK(calls.starts == menu_starts + 2 && active_target == STAGE_MUSIC_MENU);
    host_ranking_music(1);
    ranking_file = 0;        /* Decoder rejected the file. Restore the user's menu music. */
    host_ranking_music(1);
    host_ranking_music(0);
    CHECK(calls.starts == menu_starts + 4 && active_target == STAGE_MUSIC_MENU && calls.opens == menu_opens);
    request(adxt, 22, select_bgm, 31);
    CHECK(active_target == STAGE_MUSIC_SELECT && strcmp(last_file, select_bgm) == 0);
    request(adxt, 27, "ADX_WINS.BIN", 32);
    CHECK(active_target == STAGE_MUSIC_RESULTS && strcmp(last_file, "ADX_WINS.BIN") == 0);
    request(adxt, 26, "ADX_RANK.BIN", 33);
    CHECK(active_target == STAGE_MUSIC_RANKING && strcmp(last_file, "ADX_RANK.BIN") == 0);
    request(adxt, 20, "ADX_STAF.BIN", 34);
    CHECK(active_target == STAGE_MUSIC_CREDITS && strcmp(last_file, "ADX_STAF.BIN") == 0);
    unsigned starts = calls.starts;
    ADXT_StartFname(adxt, intro);
    CHECK(active_target == -1 && calls.starts == starts);
    const int other[] = {-5, 19, 21, 23, 24, 25, 29, 99};
    for (unsigned i = 0; i < sizeof other / sizeof other[0]; ++i) {
        request(adxt, other[i], intro, 32);
        CHECK(active_target == -1 && calls.starts == starts && ADXT_GetStat(adxt) == ADXT_STAT_PLAYING);
    }
    host_music_request(9);
    ADXT_Stop(adxt);
    CHECK(!disc.open && ADXT_GetStat(adxt) == ADXT_STAT_STOP);
    ADXT_StartFname(adxt, intro);
    CHECK(active_target == -1 && calls.starts == starts);
    ADXT_Stop(adxt);

    host_title_music();
    host_title_music();
    CHECK(active_target == STAGE_MUSIC_TITLE && calls.starts == starts + 1);
    ADXT_Stop(adxt);    /* Start, over the opening or the title */
    CHECK(active_target == -1);
    request(adxt, -1, intro, 33);
    host_title_music();
    CHECK(active_target == STAGE_MUSIC_TITLE && calls.starts == starts + 2 && disc.open);
    request(adxt, 28, menu, 34);
    CHECK(active_target == STAGE_MUSIC_MENU && strcmp(last_file, menu) == 0);

    sound_enabled = 0;
    starts = calls.starts;
    request(adxt, 0, airship, 35);
    host_title_music();
    CHECK(active_target == -1 && calls.starts == starts && !disc.open);
    sound_enabled = 1;
}

/* 12000 scaled by the truncated Q15 gain 20675 (-4 dB). */
enum { MIX_FRAMES = 4, MUTE_GAIN = -959, LOCAL_LEVEL = 7571 };

static void mix(int16_t pcm[MIX_FRAMES * 2]) {
    memset(pcm, 0, MIX_FRAMES * 2 * sizeof *pcm);
    mixer(pcm, MIX_FRAMES);
}

static void check_pause_and_gain(ADXT adxt, int full) {
    const int16_t silent[MIX_FRAMES * 2] = { 0 };
    int16_t pcm[MIX_FRAMES * 2];
    unsigned starts = calls.starts, reads = calls.reads;
    available = MIX_FRAMES;
    ADXT_Pause(adxt, 1);
    mix(pcm);
    CHECK(calls.reads == reads && memcmp(pcm, silent, sizeof pcm) == 0);
    ADXT_Pause(adxt, 0);
    ADXT_SetOutVol(adxt, -200);
    mix(pcm);
    CHECK(calls.starts == starts && calls.reads == reads + 1);
    CHECK(abs(pcm[0] - full / 10) <= 1 && abs(pcm[1] + full / 10) <= 1);
    ADXT_SetOutVol(adxt, MUTE_GAIN);
    mix(pcm);
    CHECK(calls.reads == reads + 2 && memcmp(pcm, silent, sizeof pcm) == 0);
    ADXT_SetOutVol(adxt, 0);
}

static void test_levels(ADXT adxt) {
    int16_t pcm[MIX_FRAMES * 2];
    expected = 1;
    available = MIX_FRAMES;
    host_music_volume(adxt, -70, 0);
    for (int target = 0; target < STAGE_MUSIC_TITLE; ++target) {
        request(adxt, target, airship, 35);
        mix(pcm);
        CHECK(pcm[0] == LOCAL_LEVEL);
    }
    const int screens[] = { 28, 22, 27, 26, 20 }; /* menu, select, results, ranking, credits */
    for (unsigned i = 0; i < sizeof screens / sizeof screens[0]; ++i) {
        request(adxt, screens[i], menu, 36);
        mix(pcm);
        CHECK(pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1);
    }
    host_title_music();
    mix(pcm);
    CHECK(pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1);
    stage_kind = 1;
    request(adxt, 11, airship, 37);
    disc_tail = 2;   /* custom audio runs out halfway through a CvS2 buffer */
    mix(pcm);
    CHECK(pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1 && pcm[4] == 5359 && pcm[5] == -5360);
    host_music_volume(adxt, -270, -200);
    mix(pcm);
    /* Local -4 dB plus the -20 dB fade (Q15 2067); the disc tail uses -27 dB (Q15 1463). */
    CHECK(pcm[0] == 756 && pcm[1] == -757 && pcm[4] == 535 && pcm[5] == -536);
    stage_kind = disc_tail = expected = available = 0;
    ADXT_Stop(adxt);
    ADXT_SetOutVol(adxt, 0);
}

static void test_title_fade(ADXT adxt) {
    int16_t pcm[MIX_FRAMES * 2];
    host_title_music();
    expected = available = 0;
    title_position = -1;
    mix(pcm);
    CHECK(announcements == 0);
    ADXT_Stop(adxt);

    host_title_music();
    expected = 1;
    available = MIX_FRAMES;
    title_position = -1;
    mix(pcm);
    mix(pcm);
    CHECK(announcements == 1 && pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1);
    title_position = TITLE_NAME + TITLE_FADE / 2;
    mix(pcm);
    CHECK(pcm[0] == 3785 && pcm[1] == -3786); /* Q15 10337 at the midpoint */
    title_position = TITLE_NAME + TITLE_FADE;
    mix(pcm);
    CHECK(pcm[0] == 0 && pcm[1] == 0);
    ADXT_Stop(adxt);
    expected = available = 0;
}

static void test_mixer(ADXT adxt) {
    int16_t native[MIX_FRAMES * 2], pcm[MIX_FRAMES * 2];
    request(adxt, -1, airship, 40);
    unsigned reads = calls.reads;
    mix(native);
    CHECK(calls.reads == reads && native[0] == 2 && native[0] == native[1]);

    request(adxt, 11, airship, 41);
    mix(pcm);
    CHECK(memcmp(pcm, native, sizeof pcm) == 0 && calls.reads == reads + 1);

    const int16_t silent[MIX_FRAMES * 2] = { 0 };
    request(adxt, 11, airship, 42);
    expected = 1;
    mix(pcm);
    CHECK(memcmp(pcm, silent, sizeof pcm) == 0);
    available = 2;
    mix(pcm);
    CHECK(pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1 && pcm[2] == pcm[0] && pcm[3] == pcm[1]);
    CHECK(memcmp(pcm + 4, silent, 4 * sizeof *pcm) == 0);
    /* Exhausted invalid candidates resume the running disc without rewinding. */
    expected = available = 0;
    mix(pcm);
    CHECK(memcmp(pcm, silent, sizeof pcm) != 0 && memcmp(pcm, native, sizeof pcm) != 0);

    check_pause_and_gain(adxt, LOCAL_LEVEL);
    /* A local loop belongs to the scene. A short or nonlooping disc rip must
       still finish naturally for the game without cutting off the local loop. */
    request(adxt, 28, menu, 43);
    adxt->loop = 0;
    expected = 1;
    available = MIX_FRAMES;
    for (int n = 0; n < 20; ++n) {
        mix(pcm);
        CHECK(pcm[0] == LOCAL_LEVEL && pcm[1] == -LOCAL_LEVEL - 1);
    }
    CHECK(ADXT_GetStat(adxt) == ADXT_STAT_PLAYEND);
    ADXT_Stop(adxt);
    expected = 0;
    mix(pcm);
    CHECK(memcmp(pcm, silent, sizeof pcm) == 0);
    host_title_music();
    CHECK(ADXT_GetStat(adxt) == ADXT_STAT_STOP && active_target == STAGE_MUSIC_TITLE);
    check_pause_and_gain(adxt, LOCAL_LEVEL);
    ADXT_Stop(adxt);
}

typedef struct { unsigned char bytes[128]; } MusicState;
static void* state_region;
static size_t state_size_bytes;

static void capture_region(void* region, size_t size, const char* name) {
    CHECK(state_region == NULL && strcmp(name, "adx") == 0 && size <= sizeof(MusicState));
    state_region = region;
    state_size_bytes = size;
}

static MusicState capture(void) {
    MusicState state = { 0 };
    memcpy(state.bytes, state_region, state_size_bytes);
    return state;
}

static void restore(const MusicState* state) {
    memcpy(state_region, state->bytes, state_size_bytes);
}

static void test_rollback(ADXT adxt) {
    const int16_t silent[MIX_FRAMES * 2] = { 0 };
    int16_t pcm[MIX_FRAMES * 2];
    ADXT_Stop(adxt);
    MusicState before = capture();
    request(adxt, 0, airship, 100);
    MusicState started = capture();
    available = 0;
    mix(pcm);
    CHECK(pcm[0] == 2);
    MusicState advanced = capture();
    CHECK(memcmp(&started, &advanced, sizeof started) == 0);

    unsigned starts = calls.starts, opens = calls.opens, stops = calls.stops, closes = calls.closes;
    restore(&before);
    board_resim = 1;
    request(adxt, 0, airship, 100);
    board_resim = 0;
    dc_adx_settle();
    CHECK(calls.starts == starts && calls.opens == opens && calls.stops == stops && calls.closes == closes);
    MusicState replayed = capture();
    CHECK(memcmp(&started, &replayed, sizeof started) == 0);
    mix(pcm);
    CHECK(pcm[0] != 2);          /* The original ADX cursor also carries on. */
    available = MIX_FRAMES;

    const struct { int target; unsigned frame; char* file; } changed[] = {
        { 9, 100, airship }, { 9, 101, airship }, { 9, 101, desert },
        { 17, 101, abyss2 }, { 18, 101, abyss3 },
    };
    for (size_t i = 0; i < sizeof changed / sizeof changed[0]; ++i) {
        restore(&before);
        board_resim = 1;
        request(adxt, changed[i].target, changed[i].file, changed[i].frame);
        CHECK(calls.starts == starts && calls.opens == opens && calls.stops == stops && calls.closes == closes);
        board_resim = 0;
        dc_adx_settle();
        ++starts;
        ++opens;
        ++closes;
        CHECK(active_target == changed[i].target && strcmp(last_file, changed[i].file) == 0);
        CHECK(calls.starts == starts && calls.opens == opens && calls.stops == stops && calls.closes == closes);
    }

    restore(&before);
    board_resim = 1;
    request(adxt, 17, abyss2, 110);
    ADXT_Stop(adxt);
    request(adxt, 18, abyss3, 111);
    ADXT_SetOutVol(adxt, MUTE_GAIN);
    ADXT_Pause(adxt, 1);
    CHECK(calls.starts == starts && calls.opens == opens && calls.stops == stops && calls.closes == closes);
    mix(pcm);
    CHECK(pcm[0] == LOCAL_LEVEL);
    board_resim = 0;
    dc_adx_settle();
    CHECK(active_target == 18 && calls.starts == starts + 1 && calls.opens == opens + 1 && calls.stops == stops);
    unsigned reads = calls.reads;
    mix(pcm);
    CHECK(calls.reads == reads && memcmp(pcm, silent, sizeof pcm) == 0);
    ADXT_Pause(adxt, 0);
    mix(pcm);
    CHECK(calls.reads == reads + 1 && memcmp(pcm, silent, sizeof pcm) == 0);

    board_resim = 1;
    request(adxt, 17, abyss2, 112);
    ADXT_Stop(adxt);
    CHECK(calls.starts == starts + 1 && calls.stops == stops && disc.open);
    board_resim = 0;
    dc_adx_settle();
    CHECK(active_target == -1 && calls.starts == starts + 1 && calls.stops == stops + 1 && !disc.open);
    CHECK(ADXT_GetStat(adxt) == ADXT_STAT_STOP);

    host_music_request(9);
    MusicState pending = capture();
    ADXT_Stop(adxt);
    restore(&pending);
    ADXT_StartFname(adxt, airship);
    CHECK(active_target == 9);
}

/* A CvS2 stage is fought as Training: its request 11 takes that stage's slot. */
static void test_cvs2_slots(ADXT adxt) {
    static const int slot[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
    unsigned at = 600;
    char training[] = "ADX_S0B0.BIN";
    ADXT_Init();
    adxt = ADXT_Create(1, NULL, 0);
    for (stage_kind = 1; stage_kind <= 9; ++stage_kind) {
        request(adxt, 11, training, ++at);
        CHECK(active_target == STAGE_MUSIC_CVS2 + slot[stage_kind - 1] && strcmp(last_file, training) == 0);
    }
    stage_kind = 11;
    request(adxt, 11, training, ++at);
    CHECK(active_target == STAGE_MUSIC_CVS2 + 10);
    /* the fire stage's tracks take turns; other stages don't use up a turn */
    stage_kind = 10;
    request(adxt, 11, training, ++at);
    CHECK(active_target == STAGE_MUSIC_CVS2 + 9);
    stage_kind = 1;
    request(adxt, 11, training, ++at);
    stage_kind = 10;
    request(adxt, 11, training, ++at);
    CHECK(active_target == STAGE_MUSIC_CVS2 + 11);
    /* a frame run again asks for the same track */
    board_resim = 1;
    request(adxt, 11, training, at);
    board_resim = 0;
    dc_adx_settle();
    CHECK(active_target == STAGE_MUSIC_CVS2 + 11);
    request(adxt, 11, training, ++at);
    CHECK(active_target == STAGE_MUSIC_CVS2 + 9);
    /* only Training's request; no stage mod (as in netplay), Training's own music */
    request(adxt, 28, menu, ++at);
    CHECK(active_target == STAGE_MUSIC_MENU);
    request(adxt, 7, airship, ++at);
    CHECK(active_target == 7);
    stage_kind = 0;
    request(adxt, 11, training, ++at);
    CHECK(active_target == 11);
    ADXT_Finish();
    CHECK(active_target == -1 && calls.opens == calls.closes);
}

int main(void) {
    unsetenv("MVC2_SNDLOG");
    ADXT_Init();
    ADXT adxt = ADXT_Create(1, NULL, 0);
    CHECK(adxt != NULL && mixer != NULL);
    dc_adx_state(capture_region);
    CHECK(state_region != NULL && state_size_bytes != 0);
    test_targets(adxt);
    test_mixer(adxt);
    test_title_fade(adxt);
    test_levels(adxt);
    test_rollback(adxt);
    ADXT_Finish();
    CHECK(active_target == -1 && calls.opens == calls.closes);
    ADXT_Init();
    adxt = ADXT_Create(1, NULL, 0);
    request(adxt, 22, select_bgm, 500);
    CHECK(active_target == STAGE_MUSIC_SELECT);
    ADXT_Finish();
    CHECK(active_target == -1 && calls.opens == calls.closes);
    test_cvs2_slots(adxt);
    return 0;
}
