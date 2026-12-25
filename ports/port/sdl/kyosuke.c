/* Kyosuke's host profile. All picture, animation and sound files are local
   inputs. Motion is in engine units (8.8), independent of the disc roster. */
#include "fighter_roster.h"
#include "fighter_art.h"
#include "fighter_audio.h"
#include "kyosuke_moves.h"

#if defined(MVC2_SDL3) && defined(MVC2_DC)
extern void kyosuke_tbl_set(struct PLAYER_WORK*);
extern const FighterCpu kyosuke_cpu;

/* 108-109 source pixels in guard, against Ken's 93-98. Two game pixels per
   texel keep Kyosuke taller. The kick arcs follow his feet. Ground impacts,
   projectiles and the two partners use their own positions and size. */
static float sprite_scale(int group, int animation) {
    if (group == 23) return 1.0f;
    if (group == 22 && animation != KY_EF_GENEI && animation != KY_EF_DOUBLE_FIRST && animation != KY_EF_DOUBLE_RISE)
        return 1.0f;
    return 14.0f / 15.0f;
}

/* Use the upright illustration for the portrait and the two cut-ins.
   The hyper stretches vertically, so the sleeves occupy its last 96 rows. */
static const FighterPortrait layout = {
    .part = 1,
    .head = {77, 15, 99, 116}, .card = {167, 0, -79, 256}, .versus = {213, -8, -172, 182},
    .hyper = {218, -27, -164, 200}, .sleeves = {218, 173, -164, 83},
    .win_top = {-34, -20, 320, 168}, .win_bottom = {-34, 148, 320, 108},
    /* Match SAKURA's two K strokes to CAMMY, SONSON and VENOM. */
    .letters = {{0x20, 2}, {0x22, 4}, {0x14, 1}, {0x20, 0}, {0x20, 3}, {0x20, 2}, {0x0e, 1}}
};
static const FighterSound sounds = {
    "SND_PL25.BIN", 0x25, fighter_audio_row, fighter_audio_mvc2_voice, fighter_audio_event_row, fighter_audio_decode, NULL, NULL, 0
};

const FighterDef kyosuke_fighter = {
    .id = PL_KYOSUKE, .key = "kyosuke", .name = "KYOSUKE", .pixel = {1, 1}, .sprite_scale = sprite_scale,
    .files = {{"PL25PAK.BIN", 1164032}, {"PL25_TBL.BIN", 34468}, {"PL25_HIT.BIN", 12718}},
    .face_file = "PL25_FAC.BIN",
    .build = kyosuke_pack_build, .install = kyosuke_tbl_set, .hyper_cost = kyosuke_hyper_cost,
    .art = &fighter_cvs2_pictures, .portrait = &layout, .sound = &sounds, .cpu = &kyosuke_cpu,
    .lines = FIGHTER_LINES, .sets = 0, .assist = 1, .glow = {4, 0, 2},
    .weight = 3, .size = {98, 0, 56, 48}, .priority = 3, .shadow = {7.2f, 11.5f},
    .defense = 34, .gauge = 32, .armor = {50, 60}, .command = 0,
    .tag = {-36, 64, 8}, .walk = {1152, -960}, .brake = -160, .air_dash_y = 0x3000,
    /* neutral, back, forward. Each has vertical speed and gravity, horizontal speed and drag. */
    .jump = {
        {2347, -97, 0, 0, 2378, -97, -960, 6, 2470, -97, 1056, -6},
        {4096, -100, 0, 0, 4096, -100, -1024, 2, 4096, -100, 1024, -2}
    },
    .limit = {{-1280, 1280}, {-1024, 1024}},
    .steer = {{-64, 8}, {-64, 8}, {-64, 8}}, .fall = -80
};
#endif
