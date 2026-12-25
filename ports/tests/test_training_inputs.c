/* The Training's input history, from the pads' words to the picture. Every line is compared with the same line drawn alone,
   so what is checked is the order, the counts and the places, never the look. */
#include <stdio.h>
#include <stdlib.h>

#include "player.h"     /* has its own memset, so no string.h */
#include "key.h"
#include "menu_type.h"
#include "training_inputs.h"

extern int memcmp(const void *a, const void *b, size_t n);
extern void *memcpy(void *to, const void *from, size_t n);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

/* the game's side */
PLAYER_WORK pl_work[6];
VS_SYS_WORK vs_sys_work;
SYSTEM_WORK system_work;
SYSTEM_WORK *Sys = &system_work;
PAUSE_WORK pause_work;
TRAINING_WORK training_work;
Sint8 net_play_flag;
Uint8 pl_taunt_sw[2];

/* No disc here: the counts are in the port's own font. */
int type_ready(void) { return 0; }
float type_width(float cap, const char *s) { (void)s; return cap; }
float type_fit(float cap, float maxw, const char *s) { (void)maxw; (void)s; return cap; }
void type_draw(unsigned *pixels, int w, int h, float scale, float x, float y, float cap, const TypeStyle *style, const char *s) {
    (void)pixels; (void)w; (void)h; (void)scale; (void)x; (void)y; (void)cap; (void)style; (void)s;
    CHECK(!"no disc letters without a disc");
}

enum { ROW = 21, FULL = 15, SHORT = 11, GUARD = 4096 };
#define UNTOUCHED 0x5A5AA5A5u

typedef struct { int w, h; uint32_t *px, *memory; } Layer;

static Layer draw(int w, int h, int sides, int damage) {
    size_t n = (size_t)w * h;
    Layer l = { w, h, NULL, malloc((n + 2 * GUARD) * sizeof(uint32_t)) };
    CHECK(l.memory);
    for (size_t i = 0; i < n + 2 * GUARD; ++i) l.memory[i] = UNTOUCHED;
    l.px = l.memory + GUARD;
    memset(l.px, 0, n * sizeof *l.px);
    host_training_inputs_draw(l.px, w, h, sides, damage);
    for (int i = 0; i < GUARD; ++i) CHECK(l.memory[i] == UNTOUCHED && l.px[n + i] == UNTOUCHED);
    return l;
}

static void hold(int side, unsigned inputs, int frames) {
    while (frames-- > 0) host_training_inputs_add(side, inputs);
}

/* the column's line n, from the first player's edge or the second's */
static int same_line(const Layer *a, int side_a, int top_a, int line_a, const Layer *b, int side_b, int top_b, int line_b) {
    for (int y = 0; y < ROW; ++y) {
        const uint32_t *p = a->px + (top_a + 2 + line_a * ROW + y) * a->w + (side_a ? a->w - TRAINING_INPUTS_W : 0);
        const uint32_t *q = b->px + (top_b + 2 + line_b * ROW + y) * b->w + (side_b ? b->w - TRAINING_INPUTS_W : 0);
        if (memcmp(p, q, TRAINING_INPUTS_W * sizeof *p)) return 0;
    }
    return 1;
}

/* Line n of a history is the stretch (inputs, frames), as it looks when it is the only one. */
static void check_line(const Layer *l, int side, int top, int n, unsigned inputs, int frames) {
    host_training_inputs_reset();
    hold(side, inputs, frames);
    Layer alone = draw(l->w, l->h, 1 << side, 0);
    CHECK(same_line(l, side, top, n, &alone, side, TRAINING_INPUTS_TOP, 0));
    free(alone.memory);
}

static void lines(void) {
    /* the stick's eight ways, the middle, each button and several at once */
    static const struct { unsigned inputs; int frames; } pressed[] = {
        { 0, 216 }, { TRAINING_IN_DOWN, 2 }, { TRAINING_IN_DOWN | TRAINING_IN_RIGHT, 3 }, { TRAINING_IN_RIGHT, 2 },
        { TRAINING_IN_RIGHT | TRAINING_IN_LP | TRAINING_IN_HP, 1 }, { 0, 1 }, { TRAINING_IN_LK, 10 }, { TRAINING_IN_HK, 99 },
        { TRAINING_IN_A1, 100 }, { TRAINING_IN_A1 | TRAINING_IN_A2, 7 }, { TRAINING_IN_UP | TRAINING_IN_LEFT, 40 },
        { TRAINING_IN_UP, 5 }, { TRAINING_IN_UP | TRAINING_IN_RIGHT, 6 }, { TRAINING_IN_LEFT, 8 },
        { TRAINING_IN_DOWN | TRAINING_IN_LEFT, 9 }, { TRAINING_IN_ALL & ~(TRAINING_IN_UP | TRAINING_IN_RIGHT), 11 }, { 0, 4 },
    };
    enum { COUNT = sizeof pressed / sizeof *pressed };
    for (int damage = 0; damage < 2; ++damage) {
        for (int side = 0; side < 2; ++side) {
            int top = damage ? TRAINING_INPUTS_UNDER_DAMAGE : TRAINING_INPUTS_TOP, shown = damage ? SHORT : FULL;
            host_training_inputs_reset();
            for (int i = 0; i < COUNT; ++i) {
                hold(side, pressed[i].inputs, pressed[i].frames);
                hold(side ^ 1, TRAINING_IN_HP, 1);      /* the other side's never show up here */
            }
            Layer l = draw(854, 480, 1 << side, damage << side);
            for (int n = 0; n < shown; ++n)
                check_line(&l, side, top, n, pressed[COUNT - 1 - n].inputs, pressed[COUNT - 1 - n].frames);
            free(l.memory);
        }
    }

    /* Every stretch looks different from every other, and from one a frame longer. */
    Layer look[COUNT + 1];
    for (int i = 0; i < COUNT; ++i) {
        host_training_inputs_reset();
        hold(0, pressed[i].inputs, 12);
        look[i] = draw(854, 480, 1, 0);
        for (int j = 0; j < i; ++j)
            CHECK(same_line(&look[i], 0, TRAINING_INPUTS_TOP, 0, &look[j], 0, TRAINING_INPUTS_TOP, 0) ==
                  (pressed[i].inputs == pressed[j].inputs));
        hold(0, pressed[i].inputs, 1);
        look[COUNT] = draw(854, 480, 1, 0);
        CHECK(!same_line(&look[i], 0, TRAINING_INPUTS_TOP, 0, &look[COUNT], 0, TRAINING_INPUTS_TOP, 0));
        free(look[COUNT].memory);
    }
    for (int i = 0; i < COUNT; ++i) free(look[i].memory);

    /* the count stops at what three digits hold */
    host_training_inputs_reset();
    hold(0, TRAINING_IN_LP, 5000);
    Layer l = draw(854, 480, 1, 0);
    check_line(&l, 0, TRAINING_INPUTS_TOP, 0, TRAINING_IN_LP, 999);
    free(l.memory);
}

static void places(void) {
    static const int size[][2] = { { 640, 480 }, { 854, 480 }, { 1280, 960 }, { 1708, 960 }, { 1280, 720 }, { 160, 120 }, { 40, 480 } };
    host_training_inputs_reset();
    Layer l = draw(854, 480, 3, 0);
    for (int i = 0; i < 854 * 480; ++i) CHECK(!l.px[i]);    /* nothing held yet: not even the panel */
    free(l.memory);
    for (int i = 0; i < 40; ++i) hold(i & 1, i % 3 ? TRAINING_IN_ALL & ~TRAINING_IN_UP & ~TRAINING_IN_LEFT : 0, 999);

    for (unsigned n = 0; n < sizeof size / sizeof *size; ++n) {
        int w = size[n][0], h = size[n][1];
        for (int sides = 0; sides < 4; ++sides) {
            for (int damage = 0; damage < 4; ++damage) {
                l = draw(w, h, sides, damage);
                float k = h / 480.0f;
                int drawn[2] = { 0 };
                for (int y = 0; y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        if (!l.px[y * w + x]) continue;
                        int left = x < TRAINING_INPUTS_W * k + .5f, right = x >= w - TRAINING_INPUTS_W * k - .5f;
                        CHECK((sides & 1 && left) || (sides & 2 && right));
                        if (w >= 2 * TRAINING_INPUTS_W * k) {
                            int top = damage >> right & 1 ? TRAINING_INPUTS_UNDER_DAMAGE : TRAINING_INPUTS_TOP;
                            CHECK(y >= top * k - 1 && y <= TRAINING_INPUTS_BOTTOM * k + 1);
                            drawn[right]++;
                        }
                    }
                }
                if (w >= 2 * TRAINING_INPUTS_W * k) CHECK(!drawn[0] == !(sides & 1) && !drawn[1] == !(sides & 2));
                free(l.memory);
            }
        }
    }

    /* The panel is see-through and its symbols are not, over a picture as over nothing. */
    int solid = 0, clear = 0;
    l = draw(854, 480, 1, 0);
    for (int i = 0; i < 854 * 480; ++i) solid += l.px[i] >> 24 == 255, clear += l.px[i] && l.px[i] >> 24 < 200;
    CHECK(solid > 2000 && clear > 20000);
    for (int i = 0; i < 854 * 480; ++i) l.px[i] = 0xFF808080u;
    host_training_inputs_draw(l.px, 854, 480, 1, 0);
    for (int i = 0; i < 854 * 480; ++i) CHECK(l.px[i] >> 24 == 255);
    free(l.memory);

    host_training_inputs_draw(NULL, 854, 480, 3, 0);
    host_training_inputs_add(-1, TRAINING_IN_LP);
    host_training_inputs_add(2, TRAINING_IN_LP);
}

/* What the game's words add to the history, seen as the first player's picture. */
static void expect(int side, unsigned inputs, int frames) {
    Layer l = draw(854, 480, 1 << side, 0), empty = draw(854, 480, 0, 0);
    if (!frames) CHECK(!memcmp(l.px, empty.px, 854 * 480 * sizeof *l.px));
    else check_line(&l, side, TRAINING_INPUTS_TOP, 0, inputs, frames);
    free(l.memory);
    free(empty.memory);
    host_training_inputs_reset();
}

static void fight(void) {
    memset(pl_work, 0, sizeof pl_work);
    memset(&pause_work, 0, sizeof pause_work);
    memset(&training_work, 0, sizeof training_work);
    net_play_flag = 0;
    Sys->home_mode = HOME_TRAINING;
    vs_sys_work.vs_st = VS_FIGHT;
    host_training_inputs_reset();
}

static void reading(void) {
    static const struct { Uint16 key; unsigned input; } map[] = {
        { KEY_UP, TRAINING_IN_UP }, { KEY_DOWN, TRAINING_IN_DOWN }, { KEY_LEFT, TRAINING_IN_LEFT },
        { KEY_RIGHT, TRAINING_IN_RIGHT }, { KEY_LP, TRAINING_IN_LP }, { KEY_HP, TRAINING_IN_HP }, { KEY_LK, TRAINING_IN_LK },
        { KEY_HK, TRAINING_IN_HK }, { KEY_A1, TRAINING_IN_A1 }, { KEY_A2, TRAINING_IN_A2 },
        { KEY_PUNCH | KEY_ASSIST, TRAINING_IN_LP | TRAINING_IN_HP | TRAINING_IN_A1 | TRAINING_IN_A2 }, { KEY_START, 0 },
    };
    for (unsigned i = 0; i < sizeof map / sizeof *map; ++i) {
        for (int side = 0; side < 2; ++side) {
            fight();
            /* the raw pad says something else: the button config's answer is the one that counts */
            pl_work[side].side_sw.now = KEY_HK | KEY_UP;
            pl_work[side].pad_sw.now = map[i].key;
            pl_work[side].pl_dir = 1;                   /* nor does the facing turn it */
            pl_work[side ^ 1].pad_sw.now = KEY_A1;
            PLAYER_WORK before[6];
            memcpy(before, pl_work, sizeof before);
            for (int t = 0; t < 3; ++t) host_training_inputs_tick();
            CHECK(!memcmp(before, pl_work, sizeof before));
            expect(side, map[i].input, 3);
        }
    }

    fight();
    pl_work[0].pad_sw.now = KEY_START;
    pl_taunt_sw[0] = 1;
    host_training_inputs_tick();
    expect(0, TRAINING_IN_TAUNT, 1);
    pl_taunt_sw[0] = 0;

    /* A held fight adds no line and no frame to the one there is. */
    fight();
    pl_work[0].pad_sw.now = KEY_LP;
    host_training_inputs_tick();
    host_training_inputs_tick();
    pl_work[0].pad_sw.now = KEY_HK;
    pause_work.pause_flag = 1;
    host_training_inputs_tick();
    pause_work.pause_flag = 4;
    host_training_inputs_tick();
    pause_work.pause_flag = 0;
    training_work.menu_on = 1;
    host_training_inputs_tick();
    training_work.menu_on = 0;
    pl_work[0].pad_sw.now = KEY_LP;
    host_training_inputs_tick();
    expect(0, TRAINING_IN_LP, 3);

    /* No other mode, moment or player. */
    for (int mode = HOME_ARCADE; mode <= HOME_RECORDS; ++mode) {
        fight();
        Sys->home_mode = mode;
        host_training_inputs_tick();
        expect(0, 0, mode == HOME_TRAINING);
    }
    fight();
    net_play_flag = 1;
    host_training_inputs_tick();
    expect(0, 0, 0);
    for (int step = VS_INIT; step <= VS_EXIT; ++step) {
        fight();
        vs_sys_work.vs_st = step;
        host_training_inputs_tick();
        expect(0, 0, step == VS_FIGHT);
    }
    fight();
    pl_work[1].cpu_flag = 1;
    host_training_inputs_tick();
    expect(1, 0, 0);
}

int main(void) {
    lines();
    places();
    reading();
    puts("Training inputs: lines, counts, places and what is left out");
    return 0;
}
