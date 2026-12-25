/* Drive the native move and animation routines with the retail DAT sections.
   Rendering, audio and super flash stalls are outside these active-step tests. */
#include <stdio.h>
#include <stdlib.h>

#include "timing.h"
#include "ultimate_landing.h"

_Static_assert(sizeof(Uint32) == 4 && sizeof(CHAR_DATA) == 20 && sizeof(FRAME_BOX) == 16,
               "The fixture needs the port's 32-bit player data layout");

PLAYER_WORK pl_work[6];
WORK_BUFF Global_work[WORK_MAX];
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
OPTION_WORK option_w;
SCR_WORK scr_work;
const UltimateLandingMove pl10_landing_move = {0};
const UltimateLandingMove pl2d_landing_move = {0};
static Sint8 gauge;

void timing_fail(const char *function, int line, const char *condition)
{
    fprintf(stderr, "%s:%d: %s\n", function, line, condition);
    exit(EXIT_FAILURE);
}

PlayerData timing_load(const char *disc, const char *file)
{
    char path[4096];
    size_t size;
    FILE *stream;
    PlayerData data;
    int length;

    length = snprintf(path, sizeof path, "%s/%s", disc, file);
    CHECK(length >= 0 && length < (int)sizeof path);
    stream = fopen(path, "rb");
    if (!stream) {
        perror(path);
        exit(EXIT_FAILURE);
    }
    CHECK(fseek(stream, 0, SEEK_END) == 0);
    {
        long length = ftell(stream);
        CHECK(length > 56);
        size = (size_t)length;
    }
    CHECK(fseek(stream, 0, SEEK_SET) == 0);
    data.data = malloc(size);
    CHECK(data.data && fread(data.data, 1, size, stream) == size);
    CHECK(fclose(stream) == 0);
    data.size = size;
    return data;
}

/* The same DAT part indexes as pl_data_load in src/tex_load.c. */
void *timing_part(const PlayerData *data, int index)
{
    Uint32 offset;
    memcpy(&offset, data->data + index * sizeof offset, sizeof offset);
    CHECK(offset < data->size);
    return data->data + offset;
}

PLAYER_WORK *timing_fighter(const PlayerData *data, int rules, int side, int fighter)
{
    PLAYER_WORK *p = &pl_work[side];
    int slot;

    session_begin(HOME_VERSUS, rules);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    memset(pl_work, 0, sizeof pl_work);
    vs_sys_work.vs_st = VS_FIGHT;
    gauge = 1;
    for (slot = 0; slot < 6; ++slot) {
        PLAYER_WORK *w = &pl_work[slot];
        w->work_no = slot;
        w->pl_no = slot % 2;
        w->team_no = slot / 2;
        w->be_flag = slot < 2;
        w->chain_no = CHAIN_PL;
        w->routine_0 = PL_FIGHT;
        w->act_st = N_STAND;
        w->vital_new = 144;
        w->target_w = &pl_work[w->pl_no ^ 1];
        vs_sys_work.team_w[w->pl_no][w->team_no] = w;
    }
    p->pl_type = p->load_type = fighter;
    p->target_w->pos.x = side == 0 ? 48.0f : -48.0f;
    p->gauge_level = &gauge;
    p->char_adrs = timing_part(data, 5);
    p->char_ofs = 0x100;
    p->frame_box_tbl = timing_part(data, 6);
    p->hit_box_tbl = timing_part(data, 7);
    p->hit_data_tbl = timing_part(data, 8);
    ultimate_round();
    return p;
}

void timing_confirm(PLAYER_WORK *fighter, int hits)
{
    PLAYER_WORK *victim = fighter->target_w;
    int hit;

    for (hit = 0; hit < hits; ++hit) {
        act_st_set(fighter, N_NML_ATCK);
        fighter->pl_stance = STANCE_CROUCH;
        fighter->atck_level = 0; /* the second light input becomes a medium */
        fighter->nml_level = hit;
        fighter->atck_no = hit ? ATCK_CROUCH_MK : ATCK_CROUCH_LK;
        victim->routine_1 = PL_DAMAGE;
        if (ultimate_active()) ultimate_hit(victim, fighter);
    }
    CHECK(ultimate_two_lights(fighter) == (ultimate_active() && hits == 2));
}

void timing_input(PLAYER_WORK *p, Uint16 switches)
{
    p->pl_old2_lvbt = p->pl_old_lvbt;
    p->pl_old_lvbt = p->pl_last_lvbt;
    p->pl_last_lvbt = p->pl_sw_old = p->pl_new_lvbt;
    p->pl_new_lvbt = p->pl_sw_new = switches;
    p->pl_now_lvbt = p->pl_sw_now = switches & ~p->pl_last_lvbt;
}

void timing_record(Timing *timing, const PLAYER_WORK *fighter, int step)
{
    const FRAME_BOX *frame = fighter->frame_box;
    int active = (fighter->cg_atck_flag & CG_ATCK_ON) &&
                 (frame->atck_box > 0 || frame->atck_box2 > 0);
    if (!active) {
        if (timing->first_active && !timing->second_active) timing->second_active = -1;
        return;
    }
    if (!timing->first_active) timing->first_active = step;
    if (timing->second_active == -1) timing->second_active = step;
    if (!timing->second_active) ++timing->first_active_steps;
    ++timing->active_steps;
}

void timing_compare(const char *move, Timing original, Timing original_confirmed,
                    Timing ultimate, Timing ultimate_confirmed)
{
    printf("%s: Original raw %d/%d, Original confirm %d/%d, "
           "Ultimate raw %d/%d, Ultimate confirm %d/%d (first active/total)\n",
           move, original.first_active, original.total_steps,
           original_confirmed.first_active, original_confirmed.total_steps,
           ultimate.first_active, ultimate.total_steps,
           ultimate_confirmed.first_active, ultimate_confirmed.total_steps);
    CHECK(original.first_active > 0 && original.total_steps > original.first_active);
    CHECK(original.first_active == original_confirmed.first_active);
    CHECK(original.first_active == ultimate.first_active);
    CHECK(original.first_active == ultimate_confirmed.first_active + 1);
    CHECK(original.total_steps == original_confirmed.total_steps);
    CHECK(original.total_steps == ultimate.total_steps);
    CHECK(original.total_steps == ultimate_confirmed.total_steps);
}

int team_has_slot(int side, int slot)
{
    return side >= 0 && side < 2 && slot >= 0 && slot < 3;
}

void pl_gauge_add(PLAYER_WORK *p, Sint16 value) { (void)p; CHECK(!value); }
void cg_se_req(PLAYER_WORK *p) { (void)p; }
void pl_wall_ck(PLAYER_WORK *p) { (void)p; }
void scr_excep_x_clr(void) {}
void pl_sp_ef_set(PLAYER_WORK *p) { (void)p; }
void pl_hyper_start(PLAYER_WORK *p, VEC3 *offset, int cost)
{
    (void)offset;
    CHECK(*p->gauge_level >= cost);
    *p->gauge_level -= cost;
}

void __wrap_pl_stand_ret(PLAYER_WORK *p) { act_st_set(p, N_STAND); }

PLAYER_WORK *pls0b_00_set3(PLAYER_WORK *p, Uint8 a, Uint8 b)
{
    (void)p; (void)a; (void)b;
    return NULL;
}

void *shl1b_00_set(PLAYER_WORK *p, Uint8 a, Uint8 b)
{
    (void)p; (void)a; (void)b;
    return NULL;
}

int main(int argc, char **argv)
{
    const char *disc = argc == 2 ? argv[1] : getenv("MVC2_TIMING_DISC");
    PlayerData captain, chun_li;

    if (argc > 2 || !disc || !*disc) {
        fprintf(stderr, "Usage: %s DISC_DIRECTORY (or set MVC2_TIMING_DISC)\n", argv[0]);
        return argc > 2 ? EXIT_FAILURE : 77;
    }
    captain = timing_load(disc, "PL0B_DAT.BIN");
    chun_li = timing_load(disc, "PL1B_DAT.BIN");
    test_charging_star(&captain);
    test_senretsu(&chun_li);
    free(captain.data);
    free(chun_li.data);
    test_boxes(disc);
    test_trajectories(disc);
    test_venom(disc);
    test_megaman(disc);
    return EXIT_SUCCESS;
}
