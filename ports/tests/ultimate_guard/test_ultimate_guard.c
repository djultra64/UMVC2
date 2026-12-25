/* Guard requests and Sentinel's beam driven by the native fight routines. */
#include <stdio.h>

#include "fixture.h"
#include "ultimate_combat.h"
#include "pl34_def.h"

extern const FRAME_BOX frame_box_34[];

static int failures;
static int side;
static int mode;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d (rules=%d, player=%d): %s\n", \
                __func__, __LINE__, mode, side + 1, #condition); \
        failures++; \
    } \
} while (0)

static Uint16 away(const PLAYER_WORK *p)
{
    return p->pos.x > p->target_w->pos.x ? KEY_RIGHT : KEY_LEFT;
}

static Uint16 toward(const PLAYER_WORK *p)
{
    return away(p) ^ (KEY_RIGHT | KEY_LEFT);
}

static PLAYER_WORK *entry(void)
{
    PLAYER_WORK *outgoing = &pl_work[side];
    PLAYER_WORK *incoming = &pl_work[side + 2];

    outgoing->vital_new = 0;
    outgoing->ko_flag = 1;
    fixture_ko_entry(outgoing);
    CHECK(incoming->be_flag && !incoming->team_no && incoming->pl_stance == STANCE_AIR);
    CHECK(incoming->act_st == N_JUMP_AIR);
    CHECK(incoming->sp_ng_timer == 22 && incoming->nml_catch_ng_timer == 30);
    CHECK(!outgoing->be_flag);
    return incoming;
}

static PLAYER_WORK *blocked_entry(void)
{
    PLAYER_WORK *p = entry();
    PLAYER_WORK *atk = p->target_w;

    fixture_body_threat(atk);
    fixture_input(p, 0);
    CHECK(!fixture_air_guard(p));
    fixture_input(p, toward(p));
    CHECK(!fixture_air_guard(p));
    fixture_input(p, away(p));
    CHECK(fixture_air_guard(p));
    CHECK(pl_guard_ok(p));

    atk->atck_no = ATCK_STAND_HP;
    CHECK(fixture_block_contact(p, atk));
    CHECK(p->air_guard_cnt == 1 && p->act_st == N_AIR_GUARD);
    CHECK(p->sp_ng_timer == 22 && p->nml_catch_ng_timer == 30);
    return p;
}

static void manual_reblock(void)
{
    fixture_reset(mode, side);
    PLAYER_WORK *p = blocked_entry();

    p->guard_timer = 0;
    fixture_input(p, 0);
    fixture_move_air_guard(p);
    CHECK(p->act_st == N_JUMP_AIR);
    CHECK(!fixture_jump_attack(p) && !pl_guard_ok(p));
    CHECK(!fixture_block_contact(p, p->target_w));
    CHECK(!fixture_air_guard(p));

    /* Cross the opponent and hold the direction that used to be correct. */
    Uint16 old_away = away(p);

    p->pos.x = p->target_w->pos.x + (old_away == KEY_RIGHT ? -80.0f : 80.0f);
    fixture_input(p, old_away);
    CHECK(!fixture_air_guard(p));
    fixture_input(p, away(p));
    CHECK(!!fixture_air_guard(p) == mode);
    if (mode) {
        CHECK(pl_guard_ok(p));
        CHECK(fixture_block_contact(p, p->target_w));
        CHECK(p->air_guard_cnt == 2);
    }
    CHECK(!fixture_jump_attack(p));
    CHECK(p->sp_ng_timer == 22 && p->nml_catch_ng_timer == 30);
}

static void entry_timers(void)
{
    fixture_reset(mode, side);
    PLAYER_WORK *p = entry(), *atk = p->target_w;

    CHECK(!sp_ok_ck(p));
    p->sp_ng_timer = 0;
    CHECK(sp_ok_ck(p));

    atk->pl_stance = STANCE_AIR;
    atk->target_w = p;
    atk->pos = p->pos;
    atk->frame_box = p->frame_box = (FRAME_BOX *)&frame_box_34[1];
    p->dm_flag = HIT_PL;
    CHECK(!pl_catch_ck(atk));
    p->nml_catch_ng_timer = 0;
    CHECK(pl_catch_ck(atk) == p);
}

static void pushblock(void)
{
    fixture_reset(mode, side);
    PLAYER_WORK *p = blocked_entry();

    fixture_input(p, away(p) | KEY_PUNCH);
    CHECK(!pl_dash_ck(p));
    CHECK(p->guard_back_flag < 0);
    fixture_move_air_guard(p);
    CHECK(p->act_st == N_AIR_GUARD && p->routine_2 == 2);
    CHECK(p->timer0 == 28 && p->air_guard_cnt == 1);
    for (int i = 0; i < 28; ++i) fixture_move_air_guard(p);
    CHECK(p->act_st == N_JUMP_AIR && !fixture_jump_attack(p));
    fixture_input(p, away(p));
    CHECK(!!fixture_air_guard(p) == mode);
}

static void cancelled_entry(void)
{
    static const Uint8 actions[] = {
        N_NML_ATCK, N_AIR_DASH, N_FLY, N_CAUGHT, N_DOWN, N_CHANGE
    };
    for (unsigned i = 0; i < sizeof actions / sizeof actions[0]; ++i) {
        fixture_reset(mode, side);
        PLAYER_WORK *p = blocked_entry();

        act_st_set(p, actions[i]);
        act_st_set(p, N_JUMP_AIR);
        fixture_input(p, away(p));
        CHECK(!fixture_air_guard(p));
    }

    fixture_reset(mode, side);
    PLAYER_WORK *p = blocked_entry();

    p->pos.y = p->ground_y;
    CHECK(pl_land_ck(p));
    pl_land_set(p);
    act_st_set(p, N_JUMP_AIR);
    p->pl_stance = STANCE_AIR;
    p->air_guard_cnt = 1;
    fixture_input(p, away(p));
    CHECK(!fixture_air_guard(p));

    fixture_reset(mode, side);
    p = blocked_entry();
    p->routine_1 = PL_DAMAGE;
    ultimate_hit(p, p->target_w);
    act_st_set(p, N_DAMAGE);
    CHECK(!fixture_air_guard(p));
    p->routine_1 = PL_NORM;
    act_st_set(p, N_JUMP_AIR);
    fixture_input(p, away(p));
    CHECK(!fixture_air_guard(p));

    fixture_reset(mode, side);
    p = blocked_entry();
    ultimate_tick();
    p->be_flag = 0;
    ultimate_tick();
    p->be_flag = 1;
    act_st_set(p, N_JUMP_AIR);
    fixture_input(p, away(p));
    CHECK(!fixture_air_guard(p));
}

static void alternate_entries(void)
{
    void (*const changes[])(PLAYER_WORK *) = {
        fixture_voluntary_tag, fixture_snapback, fixture_dhc
    };
    for (unsigned i = 0; i < sizeof changes / sizeof changes[0]; ++i) {
        fixture_reset(mode, side);
        PLAYER_WORK *outgoing = &pl_work[side], *p = &pl_work[side + 2];

        outgoing->partner_no = 1;
        changes[i](outgoing);
        CHECK(p->be_flag);
        /* Process the usual return to an air state after the team animation. */
        p->team_no = 0;
        p->pl_stance = STANCE_AIR;
        p->jump_atk_cnt = JATK_ONE;
        act_st_set(p, N_JUMP_AIR);
        p->air_guard_cnt = 1;
        fixture_body_threat(p->target_w);
        fixture_input(p, away(p));
        CHECK(!fixture_air_guard(p));
    }
}

static void no_other_air_exceptions(void)
{
    fixture_reset(mode, side);
    PLAYER_WORK *p = blocked_entry();
    PLAYER_WORK *atk = p->target_w;
    HIT_DATA unblockable = atk->hit_data_tbl[atk->atck_no];

    act_st_set(p, N_JUMP_AIR);
    fixture_input(p, away(p));
    p->jump_com_cnt = 1;
    CHECK(!fixture_air_guard(p));
    p->jump_com_cnt = 0;
    p->jump_atk_cnt &= ~JATK_P_MASK;
    CHECK(!fixture_air_guard(p));
    p->jump_atk_cnt = JATK_ONE;
    p->guard_ng_timer = 1;
    CHECK(!fixture_air_guard(p));
    p->guard_ng_timer = 0;
    p->armor_flag = ARMOR_HEAVY;
    CHECK(!fixture_air_guard(p));
    p->armor_flag = 0;
    p->fly_flag = 1;
    CHECK(!fixture_air_guard(p));
    p->fly_flag = 0;

    hit_work_init();
    CHECK(!fixture_air_guard(p));
    fixture_body_threat(atk);
    CHECK(!!fixture_air_guard(p) == mode);
    if (mode) {
        unblockable.atck_kind |= A_GUARD_NG;
        atk->hit_data_tbl = &unblockable;
        atk->atck_no = 0;
        CHECK(!fixture_block_contact(p, atk));
    }
}

static PLAYER_WORK *last_damaging_segment(int owner_side)
{
    PLAYER_WORK *last = NULL;

    for (int i = 0; i < hit_work_cnt[owner_side]; ++i) {
        PLAYER_WORK *p = hit_work_w[owner_side][i];

        if (p->ef_no == 0x3403 && p->type == 1 && p->sub_type &&
            p->frame_box && p->frame_box->atck_box) last = p;
    }
    return last;
}

static int visible_beam_boxes(void)
{
    int boxes = 0;
    PLAYER_WORK *segment;

    for (segment = Work_chain_top[CHAIN_SHL]; segment; segment = segment->work_next) {
        if (segment->ef_no == 0x3403 && segment->type == 1 &&
            segment->disp_flag && segment->routine_0 == 1 && segment->frame_box &&
            segment->frame_box->atck_box) boxes++;
    }
    return boxes;
}

static void contact_at_segment(PLAYER_WORK *p, PLAYER_WORK *segment)
{
    PLAYER_WORK sample = {0};
    VEC3 old_position = p->pos;
    const HIT_BOX *hit = &segment->hit_box_tbl[segment->frame_box->atck_box & BOX_MASK];
    const HIT_BOX *body = &p->hit_box_tbl[frame_box_34[4].body_box2 & BOX_MASK];

    /* Test the actual end segment at the height of a native airborne
       hurtbox, leaving the rest of the trace uninterrupted. */
    __builtin_memcpy(&sample, segment, WORK_SIZE);
    p->frame_box = (FRAME_BOX *)&frame_box_34[4];
    p->pos.x = segment->pos.x + DOT_X(hit->x) * (segment->disp_dir ? -1 : 1)
                             - DOT_X(body->x) * (p->disp_dir ? -1 : 1);
    p->pos.y = segment->pos.y - DOT_Y(hit->y) + DOT_Y(body->y);
    CHECK(p->pos.y > p->ground_y);
    CHECK(fixture_beam_reaches(&sample, p));
    CHECK(fixture_block_contact(p, &sample));
    p->pos = old_position;
}

static void sentinel_laser(int first_parity)
{
    int late_odd = 0, late_even = 0, terminal = 0, contacts = 0;
    int inactive_tail = 0, false_terminal_threat = 0;
    int missed_original_late = 0;
    int opposing_side = side ^ 1;

    fixture_reset(mode, side);
    PLAYER_WORK *p = &pl_work[side], *sentinel = &pl_work[opposing_side];

    p->pl_stance = STANCE_AIR;
    p->jump_atk_cnt = JATK_ONE;
    p->pos.y = DOT_Y(64.0f);
    act_st_set(p, N_JUMP_AIR);
    fixture_starts_crouch_hp(sentinel);
    for (int step = 0; step < 110; ++step) {
        int owner_is_late;
        int prior_threat;
        int boxes;
        int guarded = 0;
        PLAYER_WORK *segment;

        Sys->game_timer0 = step + first_parity;
        int parity = Sys->game_timer0 & 1;
        if (side == parity) fixture_move_crouch_hp(sentinel);
        owner_is_late = sentinel->act_st == N_NML_ATCK && sentinel->routine_3 == 3;
        prior_threat = fixture_threat(side);
        if (owner_is_late && parity && visible_beam_boxes()) {
            act_st_set(p, N_JUMP_AIR);
            fixture_input(p, toward(p));
            CHECK(!fixture_air_guard(p));
            fixture_input(p, away(p));
            guarded = fixture_air_guard(p);
        }
        if (side != parity) fixture_move_crouch_hp(sentinel);
        Work_move(CHAIN_SHL);
        segment = last_damaging_segment(opposing_side);
        boxes = visible_beam_boxes();
        if (segment) CHECK(parity);

        if (owner_is_late && boxes && !parity) {
            late_even++;
            if (mode) CHECK(prior_threat);
        }
        if (owner_is_late && segment) {
            late_odd++;
            CHECK(!ultimate_laser_threat(opposing_side));
            if (mode) CHECK(prior_threat);
            if (guarded) {
                contact_at_segment(p, segment);
                contacts++;
                p->air_guard_cnt = 0;
            } else {
                CHECK(!mode);
                missed_original_late++;
            }
        }
        if (owner_is_late && (Work_chain_top[CHAIN_SHL] &&
            Work_chain_top[CHAIN_SHL]->routine_0 == 1) && !boxes) {
            inactive_tail++;
            if (ultimate_laser_threat(side)) false_terminal_threat++;
            if (p->act_st == N_AIR_GUARD && p->guard_timer) {
                fixture_move_air_guard(p);
                CHECK(p->act_st == N_AIR_GUARD);
            }
        }

        hit_work_set(sentinel);
        fixture_record_hit_list();
        if (sentinel->act_st != N_NML_ATCK) break;
        if (owner_is_late && !ultimate_laser_threat(side)) terminal++;
    }
    CHECK(late_odd && late_even && terminal && inactive_tail);
    CHECK(!false_terminal_threat);
    if (mode) CHECK(contacts);
    else CHECK(missed_original_late);
}

int main(void)
{
    for (mode = 0; mode <= 1; ++mode) {
        for (side = 0; side < 2; ++side) {
            manual_reblock();
            entry_timers();
            pushblock();
            cancelled_entry();
            alternate_entries();
            no_other_air_exceptions();
            sentinel_laser(0);
            sentinel_laser(1);
            failures += fixture_test_fourth_starter(mode, side);
        }
    }
    return failures != 0;
}
