/* Maki Genryusai. PL24 is the disc's hexadecimal index. In Ultimate
   sel_globe_slot places her in Servbot's usual spot on the bottom row. */
#include "fighter_art.h"
#include "maki_audio.h"
#include "maki_moves.h"

#if defined(MVC2_SDL3) && defined(MVC2_DC)
extern void maki_tbl_set(struct PLAYER_WORK*);
extern const FighterCpu maki_cpu;

/* PL24's illustration runs off the top and left edges. Follow the outer
   curls, glove and tonfa when the score board exposes the whole rectangle. */
static float inset(const uint8_t points[][2], float t) {
    if (t < 0 || t >= 255) return 0;
    while (t > points[1][0]) ++points;
    return points[0][1] + (t - points[0][0]) * (points[1][1] - points[0][1]) /
                               (points[1][0] - points[0][0]);
}

static float win_edge(float x, float y) {
    static const uint8_t top[][2] = {
        {0, 31}, {12, 18}, {25, 12}, {36, 4}, {43, 3}, {53, 8}, {62, 3}, {73, 2},
        {80, 4}, {88, 10}, {104, 5}, {116, 6}, {132, 1}, {141, 3}, {149, 0},
        {178, 0}, {189, 3}, {197, 6}, {200, 3}, {210, 1}, {214, 5}, {255, 0}
    };
    static const uint8_t left[][2] = {
        {0, 32}, {19, 16}, {31, 12}, {38, 4}, {48, 1}, {61, 2}, {72, 8}, {86, 2},
        {99, 2}, {113, 6}, {128, 5}, {137, 0}, {155, 1}, {165, 5}, {176, 7},
        {191, 2}, {200, 3}, {210, 9}, {220, 0}, {255, 0}
    };
    float a = y - inset(top, x), b = x - inset(left, y);
    return a < b ? a : b;
}

/* In the upright illustration her eyes are at y=100. The two fingers
   start at y=130 and the wrist ends at y=232. Keep the gesture in the
   large panels. The small portraits centre on the eyes and fringe. */
static const FighterPortrait layout = {
    .part = 1,
    .head = {80, 55, 84, 92}, .card = {160, 38, -82, 218},
    .versus = {189, 5, -171, 171},
    .hyper = {182, 23, -133, 162}, .sleeves = {182, 185, -133, 71},
    .win_top = {-24, -3, 324, 178}, .win_bottom = {-24, 175, 324, 81}, .win_edge = win_edge,
    .shadow_lift = 16, .highlight_cut = 24,
    /* AMINGO's M, A and I share the stem weight of SAKURA's K. */
    .letters = {{0x15, 1}, {0x15, 0}, {0x20, 2}, {0x15, 2}}
};

const FighterDef maki_fighter = {
    .id = PL_MAKI, .key = "maki", .name = "MAKI", .pixel = {1, 1},
    .files = {{"PL24PAK.BIN", 817280}, {"PL24_TBL.BIN", 28168}, {"PL24_HIT.BIN", 26886}},
    .face_file = "PL24_FAC.BIN",
    .build = maki_pack_build, .install = maki_tbl_set, .hyper_cost = maki_hyper_cost,
    .art = &fighter_cvs2_pictures, .portrait = &layout, .sound = &maki_sound, .cpu = &maki_cpu,
    .lines = FIGHTER_LINES, .sets = 0, .assist = 0, .glow = {1, 4, 3},
    .weight = 3, .size = {100, 0, 54, 46}, .priority = 3, .shadow = {7.0f, 11.0f},
    .defense = 33, .gauge = 32, .armor = {50, 60}, .command = 0,
    .tag = {-36, 64, 8}, .walk = {896, -640}, .brake = -160, .air_dash_y = 0x3000,
    /* Convert pl36_jump_spd from 16.16 to 8.8. The second row is the
       steerable super jump used by Marvel's air combos. */
    .jump = {
        {2112, -88, 0, 0, 2080, -88, -1280, 5, 2080, -88, 1312, -5},
        {4096, -100, 0, 0, 4096, -100, -1280, 2, 4096, -100, 1280, -2}
    },
    .limit = {{-1280, 1312}, {-1280, 1280}},
    .steer = {{-64, 8}, {-64, 8}, {-64, 8}}, .fall = -88
};
#endif
