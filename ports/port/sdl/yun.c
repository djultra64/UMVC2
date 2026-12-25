/* Yun's PL2C profile. Yang's pictures, attacks and samples come from the
   same source files and always use their owner's palette and sound port. */
#include "fighter_art.h"
#include "yun_audio.h"
#include "yun_moves.h"

#if defined(MVC2_SDL3) && defined(MVC2_DC)
extern void yun_tbl_set(struct PLAYER_WORK*);
extern const FighterCpu yun_cpu;

/* Centre the small crops on Yun's cap. The full illustration brings
   Yang into the wider panels. The name uses RYU and VENOM. */
static const FighterPortrait layout = {
    .part = 1,
    .head = {56, 16, 92, 119}, .card = {145, 0, -81, 256}, .versus = {171, 14, -131, 131},
    .hyper = {180, 0, -140, 172}, .sleeves = {180, 172, -140, 84},
    .win_top = {-32, -12, 313, 166}, .win_bottom = {-32, 154, 313, 102},
    .shadow_lift = 9, .highlight_cut = 20,
    .letters = {{0x00, 1}, {0x00, 2}, {0x0e, 2}}
};

const FighterDef yun_fighter = {
    .id = PL_YUN, .key = "yun", .name = "YUN", .pixel = {1, 1},
    .files = {{"PL2CPAK.BIN", 1064096}, {"PL2C_TBL.BIN", 33672}, {"PL2C_HIT.BIN", 11722}},
    .face_file = "PL2C_FAC.BIN",
    .build = yun_pack_build, .install = yun_tbl_set, .hyper_cost = yun_hyper_cost,
    .art = &fighter_cvs2_pictures, .portrait = &layout, .sound = &yun_sound, .cpu = &yun_cpu,
    .lines = FIGHTER_LINES, .sets = 0, .assist = 0, .glow = {4, 1, 2},
    .weight = 3, .size = {94, 0, 54, 46}, .priority = 3, .shadow = {7.0f, 11.0f},
    .defense = 35, .gauge = 32, .armor = {50, 60}, .command = 0,
    .tag = {-36, 64, 8}, .walk = {992, -736}, .brake = -160, .air_dash_y = 0x3000,
    /* pl44_jump_spd is 16.16 in CvS2. The host reads 8.8. */
    .jump = {
        {1920, -80, 0, 0, 1872, -80, -896, 5, 1936, -80, 1024, -5},
        {4096, -100, 0, 0, 4096, -100, -1024, 2, 4096, -100, 1024, -2}
    },
    .limit = {{-1280, 1280}, {-1024, 1024}},
    .steer = {{-64, 8}, {-64, 8}, {-64, 8}}, .fall = -80
};
#endif
