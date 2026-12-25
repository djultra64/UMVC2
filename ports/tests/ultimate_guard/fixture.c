/* State, stage perimeter and audiovisual sinks for the native guard code. */
#include <stddef.h>
#include "fixture.h"
#include "pl_char.h"
#include "ultimate_combat.h"
#include "ultimate_projectiles.h"
#include "ultimate_routes.h"
#include "ultimate_landing.h"
#include "ultimate_powers.h"

SYSTEM_WORK SystemWork;
SYSTEM_WORK *Sys = &SystemWork;
VS_SYS_WORK vs_sys_work;
VS_SYS_WORK *vs_sys_w = &vs_sys_work;
OPTION_WORK option_w;
TRAINING_WORK training_work;
SCR_WORK scr_work;
FOG_WORK fog_work;
BRIGHT_WORK bright_work;
STAGE_WORK stage_work;
FLASH_WORK flash_work;
Sint8 tex_req_flag, tex_req_no;

PLAYER_WORK pl_work[6];
WORK_BUFF Global_work[WORK_MAX];
PLAYER_WORK *Work_free_top, *Work_free_end;
PLAYER_WORK *Work_chain_top[LIST_MAX], *Work_chain_end[LIST_MAX];
Sint16 Work_chain_ctr[LIST_MAX], Work_free_ctr, work_rest_cnt;
PLAYER_WORK *hit_work_w[2][HIT_W_MAX];
Sint8 hit_work_cnt[2], hit_work_old[2];
COL_WORK col_work[64];
const Sint8 col_no_tbl[8] = { 16, 24, 32, 40, 48, 56, 16, 24 };
static Uint16 neutral_palette[128];
static void (*fighter_routines[32])(PLAYER_WORK *);
static void (*stomp_routines[32])(PLAYER_WORK *);
static void (*recovery_routines[32])(PLAYER_WORK *);
static Sint16 meter[2];
static Sint8 bars[2];

extern const Sint32 pl34_crouch_p_02[], pl34_crouch_p_02_loop[], pl34_crouch_p_03[], pl34_effect_00[];
extern const Sint32 pl34_damage_30[], pl1b_jump_k_03[];
extern const HIT_BOX hit_34[];
extern const FRAME_BOX frame_box_34[];
extern const HIT_DATA hit_dt_34[];
extern const HIT_BOX hit_1b[];
extern const FRAME_BOX frame_box_1b[];
extern const HIT_DATA hit_dt_1b[];

static struct {
    Uint32 groups[40];
    Uint32 default_group[64];
    Uint32 crouch_punch[4];
    Uint32 effects[1];
    Uint32 damage[64];
    Uint32 jump_kick[8];
    CHAR_DATA baseline;
    Uint32 baseline_loop;
    CHAR_DATA start[25];
    Uint32 start_loop;
    CHAR_DATA finish[13];
    Uint32 finish_loop;
    CHAR_DATA beam[11];
    CHAR_DATA air_recovery[5];
    Uint32 air_recovery_loop;
    CHAR_DATA stomp;
    Uint32 stomp_loop;
} animation;

static int ultimate;

static PLAYER_WORK *no_normal_throw(PLAYER_WORK *p)
{
    (void)p;
    return NULL;
}

static void pack_animations(void)
{
    unsigned i;

    /* Provide the decompressed offset tables read by the native animation
       routines. The relevant frames are copied from Sentinel's disc data. */
    for (i = 0; i < 40; ++i)
        animation.groups[i] = offsetof(typeof(animation), default_group);
    for (i = 0; i < 64; ++i)
        animation.default_group[i] = offsetof(typeof(animation), baseline);
    animation.baseline.loop_ofs = 1u << 16 | (unsigned)CG_END << 24;
    animation.baseline.frame_box_no = 0;
    animation.baseline_loop = offsetof(typeof(animation), baseline);

    animation.groups[Char_Crouch_P] = offsetof(typeof(animation), crouch_punch);
    animation.groups[Char_Effect] = offsetof(typeof(animation), effects);
    animation.groups[Char_Damage] = offsetof(typeof(animation), damage);
    animation.groups[Char_Jump_K] = offsetof(typeof(animation), jump_kick);
    animation.crouch_punch[2] = offsetof(typeof(animation), start);
    animation.crouch_punch[3] = offsetof(typeof(animation), finish);
    animation.effects[0] = offsetof(typeof(animation), beam);
    for (i = 0; i < 21; ++i)
        animation.start[i] = ((const CHAR_DATA *)pl34_crouch_p_02)[i];
    for (i = 0; i < 4; ++i)
        animation.start[21 + i] = ((const CHAR_DATA *)pl34_crouch_p_02_loop)[i];
    animation.start_loop = offsetof(typeof(animation), start) + 21 * sizeof(CHAR_DATA);
    for (i = 0; i < 13; ++i)
        animation.finish[i] = ((const CHAR_DATA *)pl34_crouch_p_03)[i];
    animation.finish_loop = offsetof(typeof(animation), finish);
    for (i = 0; i < 11; ++i)
        animation.beam[i] = ((const CHAR_DATA *)pl34_effect_00)[i];
    for (i = 0; i < 64; ++i) animation.damage[i] = animation.default_group[i];
    for (i = 0; i < 8; ++i) animation.jump_kick[i] = animation.default_group[i];
    animation.damage[30] = offsetof(typeof(animation), air_recovery);
    animation.jump_kick[6] = offsetof(typeof(animation), stomp);
    for (i = 0; i < 5; ++i)
        animation.air_recovery[i] = ((const CHAR_DATA *)pl34_damage_30)[i];
    animation.air_recovery_loop = offsetof(typeof(animation), air_recovery);
    animation.stomp = *(const CHAR_DATA *)pl1b_jump_k_03;
    animation.stomp_loop = offsetof(typeof(animation), stomp);
}

void fixture_reset(int mode, int side)
{
    unsigned i;

    ultimate = mode;
    ultimate_reset();
    memset(pl_work, 0, sizeof pl_work);
    memset(&vs_sys_work, 0, sizeof vs_sys_work);
    memset(Sys, 0, sizeof *Sys);
    memset(meter, 0, sizeof meter);
    memset(bars, 0, sizeof bars);
    work_init();
    hit_work_init();
    pack_animations();

    vs_sys_work.vs_st = VS_FIGHT;
    Sys->damage_level = 1;
    scr_work.scr_left = -1000.0f;
    scr_work.scr_right = 1000.0f;
    scr_work.stage_top = 1800.0f;
    for (i = 0; i < 6; ++i) {
        PLAYER_WORK *p = &pl_work[i];

        p->work_no = i;
        p->pl_no = i % 2;
        p->team_no = i / 2;
        p->target_w = &pl_work[p->pl_no ^ 1];
        p->pl_tbl = fighter_routines;
        p->be_flag = !p->team_no;
        p->routine_0 = PL_FIGHT;
        p->vital_new = p->vital_red = 144;
        p->stun_cnt = 80;
        p->handicap = 2;
        p->gauge = &meter[p->pl_no];
        p->gauge_level = &bars[p->pl_no];
        p->pl_type = p->pl_no == side ? PL_RYU : PL_SENTINEL;
        p->pos.x = p->pl_no ? 250.0f : -250.0f;
        p->pl_dir = p->disp_dir = !p->pl_no;
        p->pl_scale.x = p->scale.x = 1.0f;
        p->pl_scale.y = p->scale.y = 1.0f;
        p->char_adrs = (Uint8 *)&animation;
        p->col_adrs = (Uint8 *)neutral_palette;
        p->frame_box_tbl = (FRAME_BOX *)frame_box_34;
        p->hit_box_tbl = (HIT_BOX *)hit_34;
        p->hit_data_tbl = (HIT_DATA *)hit_dt_34;
        pl_char_set(p, Char_Stand, 0);
        vs_sys_work.team_w[p->pl_no][p->team_no] = p;
    }
}

void fixture_prepare_stomp(PLAYER_WORK *p)
{
    stomp_routines[TBL_ATCK_SET] = fixture_chun_jump_kick;
    stomp_routines[TBL_CATCH_CK] = (void (*)(PLAYER_WORK *))no_normal_throw;
    p->pl_tbl = stomp_routines;
    p->pl_type = PL_CHUN_LI;
    p->frame_box_tbl = (FRAME_BOX *)frame_box_1b;
    p->hit_box_tbl = (HIT_BOX *)hit_1b;
    p->hit_data_tbl = (HIT_DATA *)hit_dt_1b;
}

void fixture_prepare_defender(PLAYER_WORK *p)
{
    recovery_routines[TBL_ATCK_SET] = fixture_sentinel_jump_punch;
    recovery_routines[TBL_CATCH_CK] = (void (*)(PLAYER_WORK *))no_normal_throw;
    p->pl_tbl = recovery_routines;
    p->pl_type = PL_SENTINEL;
}

void fixture_input(PLAYER_WORK *p, Uint16 input)
{
    p->pl_last_lvbt = p->pl_new_lvbt;
    p->pl_new_lvbt = p->pl_sw_new = input;
    p->pl_now_lvbt = p->pl_sw_now = input & ~p->pl_last_lvbt;
}

void fixture_starts_crouch_hp(PLAYER_WORK *p)
{
    act_st_set(p, N_NML_ATCK);
    p->nml_no = 2;
    p->pl_stance = STANCE_CROUCH;
    p->atck_no = ATCK_CROUCH_HP;
    pl_char_set(p, Char_Crouch_P, 2);
}

void fixture_body_threat(PLAYER_WORK *p)
{
    p->cg_atck_flag = CG_ATCK_ON;
    hit_work_set(p);
    fixture_record_hit_list();
}

/* The rules and lineup selected before the fixture enters a fight. */
int ultimate_active(void) { return ultimate; }
int team_has_slot(int side, int slot) { return (unsigned)side < 2 && (unsigned)slot < 3; }
int team_size(int side) { return (unsigned)side < 2 ? 3 : 0; }
int team_call_allowed(int side, int id, int type)
{
    (void)id;
    return (unsigned)side < 2 && (unsigned)type < 3;
}
int scr_in_ck(PLAYER_WORK *p) { return p->pos.x >= scr_work.scr_left && p->pos.x <= scr_work.scr_right; }

void ultimate_projectiles_reset(void) {}
void ultimate_landing_reset(void) {}
void ultimate_powers_reset(void) {}
void ultimate_landing_action(PLAYER_WORK *p, Uint8 action) { (void)p; (void)action; }
void ultimate_landing_hit(PLAYER_WORK *p, PLAYER_WORK *attack) { (void)p; (void)attack; }
void ultimate_projectiles_hit(PLAYER_WORK *p, PLAYER_WORK *attack) { (void)p; (void)attack; }
int ultimate_caught_defense(const PLAYER_WORK *p) { (void)p; return 0; }
unsigned ultimate_demon_volley(const PLAYER_WORK *p) { (void)p; return 0; }

void pl_se_req(PLAYER_WORK *p, Uint8 no) { (void)p; (void)no; }
void pl_voice_req(PLAYER_WORK *p, Uint8 no) { (void)p; (void)no; }
void cg_se_req(PLAYER_WORK *p) { (void)p; }
void fall_se_req(PLAYER_WORK *p) { (void)p; }
void dash_ef_set(PLAYER_WORK *p) { (void)p; }
void land_ef_set(VEC3 *p, Sint8 no) { (void)p; (void)no; }
void guard_wave_set(VEC3 *p, int dir) { (void)p; (void)dir; }
void guard_mark_ef_set(VEC3 *p, int dir) { (void)p; (void)dir; }
void Vib_req(int player, int no) { (void)player; (void)no; }
void em_round_init(PLAYER_WORK *p) { (void)p; }
int em_guard_ck(PLAYER_WORK *p) { (void)p; return 0; }
int em_rate_ck(PLAYER_WORK *p, int a, int b) { (void)p; (void)a; (void)b; return 0; }
Uint32 Rnd(void) { return 0; }
void scr_excep_x_clr(void) {}

void down_se_req(PLAYER_WORK *p) { (void)p; }
void land_se_req(PLAYER_WORK *p) { (void)p; }
void dm_voice_req(PLAYER_WORK *p) { (void)p; }
void dm_se_req(PLAYER_WORK *p) { (void)p; }
void flash_ko_set(void) {}
void land_dust_set(VEC3 *p, int no) { (void)p; (void)no; }
void wall_dust_set(PLAYER_WORK *p) { (void)p; }
void clash_ef_set(VEC3 *p, int dir) { (void)p; (void)dir; }
void hit_flash_set(VEC3 *p, int no) { (void)p; (void)no; }
void hitmark_set(VEC3 *p, Uint16 dir, int no, Uint8 flags)
{
    (void)p;
    (void)dir;
    (void)no;
    (void)flags;
}
void shl04_04_set(PLAYER_WORK *p) { (void)p; }
PLAYER_WORK *dm00_02_set(PLAYER_WORK *p) { (void)p; return NULL; }
PLAYER_WORK *dm00_03_set(PLAYER_WORK *p) { (void)p; return NULL; }
PLAYER_WORK *dm00_04_set(PLAYER_WORK *p) { (void)p; return NULL; }
PLAYER_WORK *dm00_07_set(PLAYER_WORK *p) { (void)p; return NULL; }
PLAYER_WORK *hyper_ef_set(PLAYER_WORK *p, Uint8 no) { (void)p; (void)no; return NULL; }
void pls1a_00_set2(PLAYER_WORK *p, VEC3 *pos, Uint8 no) { (void)p; (void)pos; (void)no; }
PLAYER_WORK *pls19_00_set2(PLAYER_WORK *p, VEC3 *pos, Uint8 no)
{
    (void)p;
    (void)pos;
    (void)no;
    return NULL;
}
