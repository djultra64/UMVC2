/* Exercise the real loader with two synthetic profiles and in-memory source
   files. No ROM, game art, sound bank, display or actual player is needed. */
#include "dc_vfs.h"
#include "fighter_mods.h"
#include "naomi_host.h"
#include "options_host.h"
#include "port_session.h"
#include "stage_audio.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int rules, online, missing, bad_art, invalid;
static int ids[FIGHTER_WORKS] = {59, 66, 59, 66, 0, 58};
static int32_t pic[FIGHTER_EXTRA_CAPACITY];
static unsigned prepared, released;

void host_log(const char* fmt, ...) { (void)fmt; }
int session_rules(void) { return rules; }
int host_opt_on(void) { return !online; }
int host_fighter_id(int work) { return (unsigned)work < FIGHTER_WORKS ? ids[work] : -1; }
DC_OTHER* dc_other_open(const char* path) { (void)path; return NULL; }
void dc_other_close(DC_OTHER* d) { assert(!d); }
long dc_other_size(DC_OTHER* d, const char* n) { (void)d; (void)n; return -1; }
long dc_other_read(DC_OTHER* d, const char* n, void* buf, long max) {
    (void)d; (void)n; (void)buf; (void)max; return -1;
}
long vfs_size(int game, const char* n) { (void)game; (void)n; return -1; }
const char* vfs_path(int game, const char* n, char* buf, size_t size) {
    (void)game; (void)n; (void)buf; (void)size; return NULL;
}
long stage_audio_vfs_size(const char* game, const char* name) {
    assert(!strcmp(game, "cvs2"));
    return missing && !strcmp(name, "B.tbl") ? -1 : 1;
}
long stage_audio_vfs_read(const char* game, const char* name, void* out, long max) {
    assert(max == 1 && stage_audio_vfs_size(game, name) == 1);
    *(uint8_t*)out = name[0];
    return 1;
}

static int build(const FighterSrc* src, uint8_t* out, size_t cap, FighterStats* stats, char* err, size_t n) {
    (void)err; (void)n;
    assert(cap >= 16 && src->pak_size == 1 && src->tbl[0] == src->pak[0] && src->hit[0] == src->pak[0]);
    if (invalid && src->pak[0] == 'A') return -1;
    memset(out, src->pak[0], 16);
    stats->size = 16;
    return 0;
}
static void install(struct PLAYER_WORK* work) { (void)work; }
static void begin(int id) { prepared |= fighter_bit(id); }
static void release(int id) { released |= fighter_bit(id); }
static int32_t* picture(int id) {
    assert(prepared & fighter_bit(id));
    return id == bad_art ? NULL : &pic[id - FIGHTER_FIRST];
}
static int* tile(int id, const int* model, const void* atlas) { (void)model; (void)atlas; return picture(id); }
static void face(int id, uint8_t* tex, int q) { (void)id; (void)tex; (void)q; }
static int name(int id, const uint8_t* src, uint8_t* tex) { (void)id; (void)src; (void)tex; return 1; }
static int small(int id, uint8_t* dst) { (void)id; (void)dst; return 1; }
static int win(int id, uint16_t* dst) { (void)id; (void)dst; return 1; }
static void icon(int id, float x, float y, float z, float size) {
    (void)id; (void)x; (void)y; (void)z; (void)size;
}
static FighterPictures art = {begin, release, tile, face, name, small, picture, win, icon};
#define TEST_PROFILE(id_, key_, ch, height_) { .id = id_, .key = key_, .name = ch, .pixel = {1, height_}, \
    .build = build, .install = install, \
    .files = {{ch ".pak", 1}, {ch ".tbl", 1}, {ch ".hit", 1}}, .lines = 2, .defense = 32, .art = &art }
const FighterDef first_fighter = TEST_PROFILE(59, "first", "A", 1);
const FighterDef last_fighter = TEST_PROFILE(66, "last", "B", 2);

static void scan(void) {
    prepared = released = 0;
    host_fighter_scan(NULL, NULL);
    host_fighter_prepare_art();
}

int main(void) {
    unsigned both = fighter_bit(59) | fighter_bit(66);
    setenv("MVC2_CVS2_FILES", "mock", 1);
    setenv("MVC2_FIGHTER", "last:0,2", 1);
    art.icon = NULL;
    scan();
    assert(!host_fighter_available());
    art.icon = icon;
    scan();
    assert(prepared == both && host_fighter_available() == both);
    for (rules = RULE_ORIGINAL; rules <= RULE_JWONG; ++rules) {
        host_fighter_select(1, both);
        assert(!host_fighter_cells() && host_fighter_pick(0, 19) == 19);
        assert(!host_fighter_work(0) && !host_fighter_data(0));
    }
    rules = RULE_ULTIMATE;
    host_fighter_select(1, 0);
    assert(!host_fighter_cells() && host_fighter_pick(0, 19) == 19);
    host_fighter_select(1, fighter_bit(59));
    assert(host_fighter_cells() == fighter_bit(59) && host_fighter_pick(0, 19) == 19);
    host_fighter_select(0, both);
    assert(!host_fighter_cells() && !host_fighter_work(0));
    host_fighter_select(1, both);
    assert(host_fighter_cells() == both && host_fighter_pick(0, 19) == 66);
    assert(!host_fighter_work(-1) && !host_fighter_work(6) && !host_fighter_data(4));
    assert(!host_fighter_data(5) && !host_fighter_owns(NULL));
    uint8_t *a = host_fighter_data(0), *b = host_fighter_data(1), *mirror = host_fighter_data(2);
    assert(a && b && mirror && a != mirror && a != b && host_fighter_owns(a + 8));
    /* Effects copy the sprite pointer, even if the effect's own ID differs. */
    assert(!host_fighter_source(NULL) && !host_fighter_source(&rules));
    assert(host_fighter_source(a + 8) == &first_fighter);
    assert(host_fighter_source(mirror + 4) == &first_fighter);
    assert(host_fighter_source(b + 8) == &last_fighter);
    a[2] = 0;
    assert(mirror[2] == 'A' && b[2] == 'B');
    ids[0] = 66;
    assert(host_fighter_data(0)[2] == 'B');
    assert(host_fighter_source(a + 8) == &last_fighter);
    assert(host_fighter_source(mirror + 4) == &first_fighter);
    ids[0] = 59;
    assert(host_fighter_data(0)[2] == 'A');
    rules = RULE_ORIGINAL;
    assert(!host_fighter_cells() && !host_fighter_work(0) && !host_fighter_data(1));
    rules = RULE_ULTIMATE;
    online = 1;
    assert(!host_fighter_cells() && !host_fighter_work(0) && !host_fighter_data(1));
    online = 0;
    bad_art = 66;
    assert(host_fighter_available() == fighter_bit(59));
    host_fighter_select(1, both);
    assert(host_fighter_cells() == fighter_bit(59) && !host_fighter_work(1));
    bad_art = 0;
    missing = 1;
    scan();
    host_fighter_select(1, both);
    assert(released == both && prepared == fighter_bit(59) && host_fighter_cells() == fighter_bit(59));
    missing = 0;
    invalid = 1;
    scan();
    host_fighter_select(1, both);
    assert(host_fighter_cells() == fighter_bit(66) && !host_fighter_data(0) && host_fighter_data(1));
    puts("fighter_loader ok");
}
