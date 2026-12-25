/* The American name of the claw fighter, PL08 on the Japanese CvS2 disc. */
#include "fighter_art.h"
#include "vega_audio.h"
#include "vega_moves.h"

#if defined(MVC2_SDL3) && defined(MVC2_DC)
extern void vega_tbl_set(struct PLAYER_WORK*);
extern const FighterCpu vega_cpu;

/* The illustration looks left. Mirror the globe and victory panels, keep
   the braid and shoulder on the outside of the two opposing cut-ins. */
static const FighterPortrait layout = {
    .part = 1, .faces_left = 1, .layers = vega_frame_layers,
    .head = {184, 6, -125, 129}, .card = {76, 0, 84, 256}, .versus = {17, -1, 211, 211},
    .hyper = {33, -25, 172, 196}, .sleeves = {33, 171, 172, 85},
    .win_top = {279, -18, -310, 168}, .win_bottom = {279, 150, -310, 106},
    .shadow_lift = 17, .highlight_cut = 32, .ribbon = 0x24
};

const FighterDef vega_fighter = {
    .id = PL_VEGA, .key = "vega", .name = "VEGA", .pixel = {1, 1},
    .files = {{"PL08PAK.BIN", 834560}, {"PL08_TBL.BIN", 40784}, {"PL08_HIT.BIN", 27558}},
    .face_file = "PL08_FAC.BIN",
    .build = vega_pack_build, .install = vega_tbl_set, .hyper_cost = vega_hyper_cost,
    .art = &fighter_cvs2_pictures, .portrait = &layout, .sound = &vega_sound, .cpu = &vega_cpu,
    .lines = FIGHTER_LINES, .sets = 0, .assist = 0, .glow = {4, 1, 2},
    .weight = 3, .size = {98, 0, 56, 48}, .priority = 3, .shadow = {7.2f, 11.5f},
    .defense = 34, .gauge = 32, .armor = {50, 60}, .command = 0,
    .tag = {-36, 64, 8}, .walk = {1056, -832}, .brake = -160, .air_dash_y = 0x3000,
    /* CvS2 normal jumps in 8.8, then the longer, steerable Marvel super jump. */
    .jump = {
        {3104, -168, 0, 0, 3072, -168, -1280, 16, 3136, -168, 1408, -16},
        {4096, -100, 0, 0, 4096, -100, -1280, 2, 4096, -100, 1280, -2}
    },
    .limit = {{-1536, 1536}, {-1280, 1280}},
    .steer = {{-64, 8}, {-64, 8}, {-64, 8}}, .fall = -80
};
#endif
