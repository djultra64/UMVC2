/* The game's globals and the few calls the Ultimate motion tests reach, with the real animation stepper. */
#include "um_common.h"

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
CPU_LEVEL_WORK cpu_level_work;
OPTION_WORK option_w;
TRAINING_WORK training_work;
SCR_WORK scr_work;

int um_ultimate;
int um_failures;
int um_stand_ret;
int um_char_set_group, um_char_set_no, um_char_sets;
int um_catch_ck;
int um_catch_calls;
PLAYER_WORK um_victim;
int um_work_calls;
PLAYER_WORK um_pool[4];
Sint16 work_rest_cnt = 99;
Uint8 pl_taunt_sw[2];

static Uint32 rnd;
static Sint8 anim_buf[40][sizeof(CHAR_DATA)];

int ultimate_active(void) { return um_ultimate; }
Uint32 Rnd(void) { return rnd; }
void act_st_set(PLAYER_WORK *p, Uint8 act) { p->act_st = act; }
void score_add(PLAYER_WORK *p, Uint32 hi, Uint32 lo) { (void)p; (void)hi; (void)lo; }
int team_call_allowed(PLAYER_WORK *p, int no) { (void)p; (void)no; return 1; }
int team_has_slot(PLAYER_WORK *p, int no) { (void)p; (void)no; return 1; }
void pl_stand_ret(PLAYER_WORK *p) { (void)p; ++um_stand_ret; }
void pl_dir_set(PLAYER_WORK *p) { (void)p; }
void pl_char_set(PLAYER_WORK *p, Uint8 group, Uint8 no)
{
    (void)p;
    um_char_set_group = group;
    um_char_set_no = no;
    ++um_char_sets;
}
PLAYER_WORK *pl_catch_ck(PLAYER_WORK *p) { (void)p; ++um_catch_calls; return um_catch_ck ? &um_victim : 0; }
void pl_catch_set(PLAYER_WORK *p, PLAYER_WORK *em) { (void)p; (void)em; }
PLAYER_WORK *work_get(PLAYER_WORK *near, Uint8 chain, Uint8 where)
{
    (void)near; (void)chain; (void)where;
    return &um_pool[um_work_calls++ & 3];
}

/* pl_char_move of src/pl_char.c, without the draw calls it makes on a new frame */
Sint8 pl_char_move(PLAYER_WORK *w)
{
    Sint8 end = 0;

    if (!--w->cg_ctr) {
        do {
            w->cg_adrs += sizeof(CHAR_DATA);
            if ((end = w->cg_end_flag & CG_END))
                w->cg_adrs = (Sint8 *)(w->char_adrs + ((CHAR_DATA *)w->cg_adrs)->loop_ofs);
            *(CHAR_DATA *)&w->cg_prm = *(CHAR_DATA *)w->cg_adrs;
        } while (!w->cg_ctr);
    }
    return end;
}

void um_anim(PLAYER_WORK *w, const int *steps, int n)
{
    int i;

    memset(anim_buf, 0, sizeof anim_buf);
    for (i = 0; i < n; ++i) {
        anim_buf[i][2] = steps[i];               /* cg_ctr */
        anim_buf[i][3] = i == n - 1 ? CG_END : 0; /* cg_end_flag */
    }
    w->char_adrs = (Uint8 *)anim_buf;
    w->cg_adrs = anim_buf[0];
    *(CHAR_DATA *)&w->cg_prm = *(CHAR_DATA *)w->cg_adrs;
}

void um_fighter(PLAYER_WORK *w, PLAYER_WORK *target)
{
    memset(w, 0, sizeof *w);
    w->target_w = target;
    w->act_st = N_STAND;
    w->routine_1 = PL_NORM;
    w->pl_stance = STANCE_STAND;
}

void um_pad(PLAYER_WORK *w, Uint16 held)
{
    w->pl_old2_lvbt = w->pl_old_lvbt;
    w->pl_old_lvbt = w->pl_last_lvbt;
    w->pl_last_lvbt = w->pl_sw_old = w->pl_new_lvbt;
    w->pl_new_lvbt = w->pl_sw_new = held;
    w->pl_now_lvbt = w->pl_sw_now = w->pl_new_lvbt & ~w->pl_last_lvbt;
}

int pl_far_ck(PLAYER_WORK *p, Float range) { (void)p; (void)range; return 0; }
int pl_far_xy_ck(PLAYER_WORK *p, Float x, Float y) { (void)p; (void)x; (void)y; return 0; }
void pl_se_req(PLAYER_WORK *p, Uint8 no) { (void)p; (void)no; }

void pl_voice_req(PLAYER_WORK *p, Uint8 no) { (void)p; (void)no; }
void hit_work_set(PLAYER_WORK *w) { (void)w; }
