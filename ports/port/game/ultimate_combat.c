/* Local Ultimate state is compiled into the game's own saved data span. No
   pointers into the six player records or the smaller shot pool are saved. */
#include <stdint.h>
#include "ultimate_combat.h"
#include "pl28_def.h"
#include "maki_moves.h"
#include "ultimate_routes.h"
#include "ultimate_landing.h"
#include "ultimate_projectiles.h"
#include "ultimate_powers.h"

typedef struct {
    unsigned activation, sequence;
    unsigned confirm_seq, normal_hit, last_beam;
    unsigned char present, arriving, super_jump, paid_normal, reserve;
    unsigned char confirm_slot, air, medium, lights, ken, dash_cancel;
    unsigned char curse, beams, charge, throw_target, wall_move, priority, timing, down_window;
} Fighter;

typedef struct {
    unsigned activation, beam;
} Shot;

static struct {
    Fighter fighter[6];
    Shot shot[WORK_MAX];
    unsigned serial;
    unsigned stepped, defended;
} ult_combat;

static unsigned next_id(void) {
    if (!++ult_combat.serial) ++ult_combat.serial;
    return ult_combat.serial;
}

void ultimate_reset(void) {
    memset(&ult_combat, 0, sizeof ult_combat);
    ultimate_routes_reset();
    ultimate_powers_reset();
    ultimate_landing_reset();
    ultimate_projectiles_reset();
}

void ultimate_end(void) {
    ultimate_reset();
    session_end();
}

void ultimate_round(void) {
    int boss = 0;
    ultimate_reset();
    if (session_rules() == RULE_ULTIMATE) {
        for (int i = 0; i < 6; ++i) {
            int id = pl_work[i].load_type;
            if (id >= PL_ABYSS1 && id <= PL_ABYSS3) boss = 1;
        }
    }
    /* Keep the selected rule for progression, including the post-boss menu. */
    session_set_boss(boss);
}

/* Physical slots remain stable through a tag. A projectile carries the
   slot of its owner, but only the prefix of PLAYER_WORK exists for it. */
int ultimate_slot(const PLAYER_WORK *p) {
    return p && p->work_no < 6 ? p->work_no : -1;
}

static Fighter *fighter(const PLAYER_WORK *p) {
    int i = ultimate_slot(p);
    return i < 0 ? NULL : &ult_combat.fighter[i];
}

static Shot *shot(const PLAYER_WORK *p) {
    uintptr_t d = (uintptr_t)p - (uintptr_t)Global_work;
    if (d >= sizeof Global_work || d % WORK_SIZE) return NULL;
    return &ult_combat.shot[d / WORK_SIZE];
}

void ultimate_spawn(PLAYER_WORK *effect) {
    Shot *s = shot(effect);
    if (s) *s = (Shot){ .activation = next_id() };
}

unsigned ultimate_activation(const PLAYER_WORK *p) {
    if (!p) return 0;
    if (p->chain_no != CHAIN_PL) {
        const Shot *s = shot(p);
        return s ? s->activation : 0;
    }
    const Fighter *f = fighter(p);
    return f ? f->activation : 0;
}

unsigned ultimate_sequence(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return f ? f->sequence : 0;
}

/* A defensive opportunity is a live input window, independent of combo
   counters. The recoverable launch itself is still hitstun. A grounded
   damage routine can accept a roll only in its actual landing phase. */
int ultimate_can_defend(const PLAYER_WORK *p) {
    if (!p || p->chain_no || !p->be_flag || p->team_no || p->ko_flag ||
        !p->vital_new || p->routine_0 != PL_FIGHT || p->hit_stop ||
        vs_sys_work.game_stop || (vs_sys_work.ctrl_flag & CTRL_NO_INPUT) ||
        (vs_sys_work.team_hyper_flag & (1 << p->pl_no))) return 0;
    if (p->routine_1 == PL_CAUGHT) return ultimate_caught_defense(p);
    if (p->routine_1 == PL_DAMAGE) {
        if (!p->ukemi_flag || p->pl_stance != STANCE_DOWN) return 0;
        /* dm_sweep_move checks its own landing without a fly-screen gate. */
        if (p->dm_no == 4) return !p->acc.y;
        if (p->fly_screen_flag) return 0;
        switch (p->dm_no) {
        case 1: case 2: case 10: case 14: case 21: case 22:
            return p->routine_2 == 2;   /* dm_buttobi_down or dm_away_down */
        case 7: case 8: case 17: case 18:
            return p->routine_2 == 3;   /* dm_07_3 or dm_slam_down */
        default: return 0;
        }
    }
    if (p->routine_1 != PL_NORM) return 0;
    switch (p->act_st) {
    case N_DASH: case N_BACK_DASH:
        if (p->act_st == N_BACK_DASH && p->pl_type == PL_SHUMA_GORATH) return 0;
        return p->pl_type != PL_BLACKHEART || p->cg_prm;
    case N_JUMP: case N_SJUMP:
    case N_STAND: case N_WALK: case N_CROUCH: case N_CROUCHING:
    case N_STAND_UP: case N_TURN: case N_CROUCH_TURN: case N_LAND:
        return 1;
    case N_GUARD: case N_AIR_GUARD:
        return !p->guard_timer;
    case N_AIR_RECOVER:
        if (p->pl_type == PL_DHALSIM && p->old_act_st == N_DAMAGE && !p->cg_type) return 0;
        /* fall through */
    case N_JUMP_AIR: case N_SJUMP_AIR: case N_FALL:
        return !p->guard_ng_timer && !(p->armor_flag & ARMOR_HEAVY) &&
               (p->sjump_flag || p->fly_flag || (!p->jump_com_cnt &&
                (!p->air_guard_cnt || ultimate_reblock(p)) &&
                (p->jump_atk_cnt & JATK_P_MASK) && (p->jump_atk_cnt & JATK_K_MASK)));
    default:
        return 0;
    }
}

static void clear_chain(Fighter *f) {
    f->confirm_slot = f->lights = f->ken = f->air = f->medium = 0;
    f->normal_hit = 0;
}

static void clear_jump(Fighter *f) {
    f->super_jump = f->paid_normal = f->reserve = f->arriving = 0;
}

static void defend(Fighter *f) {
    ++f->sequence;
    f->beams = f->curse = 0;
    f->last_beam = 0;
}

void ultimate_depart(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (!f) return;
    unsigned sequence = f->sequence + 1;
    int charge = p->vital_new && !p->ko_flag && f->charge;
    *f = (Fighter){ .sequence = sequence, .charge = charge };
}

void ultimate_arrive(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (f) f->arriving = 1;
}

int ultimate_reblock(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return ultimate_active() && f && f->arriving && p->be_flag && !p->team_no &&
           p->routine_1 == PL_NORM && p->pl_stance == STANCE_AIR && p->vital_new &&
           !p->ko_flag && !p->fly_flag && !p->jump_com_cnt && p->air_guard_cnt &&
           (p->jump_atk_cnt & JATK_P_MASK) && (p->jump_atk_cnt & JATK_K_MASK);
}

/* Called once per simulation update even when pl_act_set asks player_move
   to process the new action immediately in the same update. */
void ultimate_tick(void) {
    ult_combat.stepped = ult_combat.defended = 0;
    for (int i = 0; i < 6; ++i) {
        PLAYER_WORK *p = &pl_work[i];
        Fighter *f = &ult_combat.fighter[i];
        if (p->ko_flag || !p->vital_new || !p->be_flag) {
            if (f->present || (f->charge && (p->ko_flag || !p->vital_new)))
                ultimate_depart(p);
        } else {
            if (f->present == 1 && p->team_no) ultimate_depart(p);
            f->present = p->team_no ? 2 : 1;
        }
    }
}

/* Yoga Float uses active steps. A new edge during hit stop is ready on
   the first unfrozen step, even if the input history has since advanced. */
void ultimate_dive_input(const PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (!f) return;
    if (!p->fly_flag || p->team_no || !(p->pl_sw_new & KEY_DOWN))
        f->down_window = 0;
    else if (p->pl_sw_now & KEY_DOWN)
        f->down_window = p->hit_stop ? 4 : 3;
    else if (!p->hit_stop && f->down_window)
        --f->down_window;
}

int ultimate_dive_ready(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return f && f->down_window;
}

int ultimate_step(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (!f) return 0;
    /* Re-entry into a recovery action can open a window mid-update. */
    if (!(ult_combat.defended & (1u << p->work_no)) && ultimate_can_defend(p)) {
        defend(f);
        ult_combat.defended |= 1u << p->work_no;
    }
    if (ult_combat.stepped & (1u << p->work_no)) return 0;
    ult_combat.stepped |= 1u << p->work_no;
    if (p->pl_type == PL_DHALSIM) ultimate_dive_input(p);
    if (p->hit_stop) return 1;
    if (p->pl_stance != STANCE_AIR && p->act_st != N_SJUMP && !p->fly_flag) clear_jump(f);
    if (f->dash_cancel && p->act_st != N_DASH) --f->dash_cancel;
    if (f->throw_target) {
        const PLAYER_WORK *v = &pl_work[f->throw_target - 1];
        if (v->routine_1 != PL_CAUGHT || v->catch_w != p) f->throw_target = 0;
    }
    return 1;
}

static int confirmed(const PLAYER_WORK *p, const Fighter *f) {
    if (!f || !f->confirm_slot || p->team_no) return 0;
    const PLAYER_WORK *v = &pl_work[f->confirm_slot - 1];
    return v->be_flag && !v->team_no && !v->ko_flag && v->vital_new &&
           v->pl_no != p->pl_no && f->confirm_seq == ultimate_sequence(v);
}

int ultimate_air_confirm(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return ultimate_active() && confirmed(p, f) && f->air;
}

int ultimate_two_lights(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return ultimate_active() && confirmed(p, f) && f->lights >= 2;
}

/* Only Gambit's own horizontal camera override belongs to a wall move.
   Clear it on interruption too, before the next wall check can be skipped. */
static void gambit_action(PLAYER_WORK *p, Fighter *f, Uint8 action) {
    int wall = (action == N_SPECIAL || action == N_SUPER) &&
        (p->pl_sp_type == pl28_sp_strike || p->pl_sp_type == pl28_sp_escape ||
         p->pl_sp_type == pl28_sp_explosion || p->pl_sp_type == pl28_sp_explosion_f);
    if (f->wall_move && !wall) {
        if (scr_work.x_mode == 1 && scr_work.excep_side == p->pl_no) scr_excep_x_clr();
        p->wall_ng_timer = p->wall_wide_timer = 0;
        pl_wall_ck(p);
    }
    f->wall_move = wall;
}

void ultimate_action(PLAYER_WORK *p, Uint8 action) {
    Fighter *f = fighter(p);
    if (!f || p->chain_no) return;
    if (p->pl_type == PL_GAMBIT) gambit_action(p, f, action);
    if (action == N_LAND || action == N_DAMAGE || action == N_CAUGHT ||
        action == N_DOWN || action == N_CHANGE || action == N_JUMP || action == N_SJUMP)
        clear_jump(f);
    if (action == N_SJUMP) f->super_jump = 1;
    if (action == N_DASH || action == N_AIR_DASH || action == N_BACK_DASH ||
        action == N_FLY || action == N_NML_ATCK || action == N_CMD_ATCK ||
        action == N_SPECIAL || action == N_SUPER || action == N_CATCH)
        f->arriving = 0;

    if (action == N_DASH) f->dash_cancel = 2;
    else if (action != N_CROUCH && action != N_CROUCHING && action != N_NML_ATCK)
        f->dash_cancel = 0;
    if (action != N_NML_ATCK) f->reserve = 0;
    if (p->old_act_st != N_NML_ATCK ||
        (action != N_NML_ATCK && action != N_SPECIAL && action != N_SUPER))
        clear_chain(f);
    else if (f->normal_hit != f->activation || !confirmed(p, f))
        clear_chain(f);
    f->timing = action == N_SUPER && ultimate_two_lights(p);
    f->activation = next_id();
    ultimate_landing_action(p, action);
}

/* Transfer one step to recovery only once in the confirmed activation. */
void ultimate_advance(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (f && f->timing == 1 && p->cg_ctr > 1) {
        --p->cg_ctr;
        f->timing = 2;
    }
}

void ultimate_restore(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (f && f->timing == 2) {
        ++p->cg_ctr;
        f->timing = 0;
    }
}

int ultimate_startup(PLAYER_WORK *p, int units) {
    Fighter *f = fighter(p);
    if (!f || p->chain_no || p->team_no || p->act_st != N_NML_ATCK) return units;
    int n = p->atck_no & ATCK_NO_MASK;
    if (p->pl_type == PL_KEN) {
        if (n == ATCK_CROUCH_LK && (p->old_act_st == N_DASH || f->dash_cancel)) f->ken = 1;
        else if (n != ATCK_CROUCH_MK && n != ATCK_CROUCH_HP) f->ken = 0;
    }
    f->dash_cancel = 0;
    f->reserve = 0;
    if ((p->pl_type != PL_STORM && p->pl_type != PL_RUBY_HEART) ||
        p->pl_stance != STANCE_AIR || !f->super_jump || units <= 0) return units;
    if (!f->paid_normal) {
        f->paid_normal = 1;
        return units;
    }
    f->reserve = units - units / 2;
    return units / 2;
}

void ultimate_contact(PLAYER_WORK *victim, PLAYER_WORK *attack) {
    Fighter *f = fighter(attack);
    if (!f || !victim || victim->chain_no || attack->pl_no == victim->pl_no) return;
    if (!attack->chain_no && f->reserve && attack->act_st == N_NML_ATCK) {
        pl_gauge_add(attack, f->reserve);
        f->reserve = 0;
    }
    if (!victim->team_no && !attack->chain_no && attack->act_st == N_NML_ATCK &&
        f->normal_hit != f->activation) {
        /* An earlier link may be confirmed. Only a new clean reaction
           below may carry it into a further cancel. */
        if (f->confirm_slot && (f->confirm_slot != victim->work_no + 1 ||
            f->confirm_seq != ultimate_sequence(victim))) clear_chain(f);
        f->confirm_slot = 0;
    }
}

/* Called only on the path that actually enters PL_DAMAGE. */
void ultimate_hit(PLAYER_WORK *victim, PLAYER_WORK *attack) {
    Fighter *v = fighter(victim), *f = fighter(attack);
    if (!v || !f) return;
    clear_jump(v);
    if (victim->dm_no == 20) v->curse = 1;
    if (victim->team_no || attack->chain_no || attack->team_no ||
        attack->act_st != N_NML_ATCK || attack->pl_no == victim->pl_no ||
        f->normal_hit == f->activation) return;
    f->normal_hit = f->activation;
    f->confirm_slot = victim->work_no + 1;
    f->confirm_seq = v->sequence;
    f->air = attack->pl_stance == STANCE_AIR;
    f->medium = attack->nml_level == 1;
    if (!f->air && !attack->atck_level) {
        if (f->lights < 2) ++f->lights;
    } else f->lights = 0;
    if (attack->pl_type == PL_KEN && f->ken) {
        int n = attack->atck_no & ATCK_NO_MASK;
        if (n == ATCK_CROUCH_LK && f->ken == 1) f->ken = 2;
        else if (n != ATCK_CROUCH_MK || f->ken != 2) f->ken = 0;
    }
}

int ultimate_curse_locked(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return f && f->curse;
}

int ultimate_defense(int fighter_id, int original) {
    switch (fighter_id) {
    case PL_AKUMA: case PL_ROLL: case PL_SERVBOT: case PL_BONE_WOLVERINE:
    case PL_ANAKARIS: case PL_SPIDERMAN: case PL_STRIDER: case PL_WOLVERINE: return 38;
    case PL_SENTINEL: return 26;
    default: return original;
    }
}

static int beta(const PLAYER_WORK *p) {
    return p->team_no && p->team_type == 8 && p->pl_personal == 1;
}

void ultimate_beam(PLAYER_WORK *segment, const PLAYER_WORK *cable) {
    Shot *s = shot(segment);
    if (s && cable->pl_stance == STANCE_AIR) s->beam = ultimate_activation(cable);
}

int ultimate_base_damage(PLAYER_WORK *victim, PLAYER_WORK *attack, int base) {
    const PLAYER_WORK *owner = victim->dm_at_w;
    int n = victim->dm_atck_no & ATCK_NO_MASK;
    if (owner && owner->pl_type == PL_CAPTAIN_COMMANDO && beta(owner) && n == 0x4e && base == 22)
        return 18;
    if (owner && owner->pl_type == PL_CABLE && attack->chain_no && attack->ef_no == 0x1703 &&
        (n == 0x39 || n == 0x3a) && base > 0) {
        const Shot *s = shot(attack);
        Fighter *f = fighter(victim);
        if (f && s && s->beam) {
            if (s->beam != f->last_beam) {
                f->last_beam = s->beam;
                if (f->beams < 3) ++f->beams;
            }
            if (f->beams == 3 && base > 1) return base - 1;
        }
    }
    return base;
}

/* A throw consumes the charge as soon as it captures. Keep its single
   damage award tied to that victim, including a multi-hit throw. */
void ultimate_power_up(PLAYER_WORK *p) {
    Fighter *f = fighter(p);
    if (f) { f->charge = 1; f->priority = 0; }
}

int ultimate_charged(const PLAYER_WORK *p) {
    const Fighter *f = fighter(p);
    return f && p->pl_type == PL_JUGGERNAUT && f->charge;
}

void ultimate_capture(PLAYER_WORK *p, PLAYER_WORK *victim) {
    if (!ultimate_charged(p)) return;
    Fighter *f = fighter(p);
    f->charge = 0;
    f->throw_target = victim->work_no + 1;
}

/* Pick the highest-priority pending contact before processing any hits.
   Do not reorder the collision pass, its callbacks or its random draws. */
void ultimate_prioritize(void) {
    for (int i = 0; i < 6; ++i) ult_combat.fighter[i].priority = 0;
    for (int i = 0; i < 6; ++i) {
        const PLAYER_WORK *v = &pl_work[i];
        const PLAYER_WORK *a = v->dm_hit_w;
        if (!v->be_flag || !v->hit_box_no || !a || (a->atck_flag & HIT_TOUCH) ||
            ultimate_routes_protected(v)) continue;
        Fighter *f = fighter(a);
        if (f && f->charge && (!f->priority || v->team_no < pl_work[f->priority - 1].team_no))
            f->priority = i + 1;
    }
}

int ultimate_hit_power(PLAYER_WORK *p, PLAYER_WORK *victim) {
    Fighter *f = fighter(p);
    if (!f || p->pl_type != PL_JUGGERNAUT) return 0;
    if (f->throw_target == victim->work_no + 1 && victim->catch_w == p &&
        victim->routine_1 == PL_CAUGHT) {
        f->throw_target = 0;
        return 48;
    }
    if (!f->charge || (f->priority && f->priority != victim->work_no + 1)) return 0;
    f->charge = 0;
    return 48;
}

/* Work on a copy at the collision site. A negative x faces forward before
   hit_box_ck applies the owner's facing, scale and world translation. */
void ultimate_box(const PLAYER_WORK *p, const PLAYER_WORK *victim, int no, HIT_BOX *box) {
    if (p->chain_no || !p->frame_box_tbl) return;
    const Fighter *f = fighter(p);
    int hit = p->atck_no & ATCK_NO_MASK;
    int same = f && victim && victim->chain_no == CHAIN_PL && f->confirm_slot == victim->work_no + 1;
    int extend = 0;
    switch (p->pl_type) {
    case PL_MAKI:
        /* Include the low edge of the sweep into the snapback or the
           opening Ajisai swing. Keep the upper edge and the standing
           heavy punch that shares the snapback art unchanged. */
        if (hit == MK_AT_SNAP) {
            box->y += 5;
            box->h += 5;
        } else if (hit == MK_AT_BODY + 56 || hit == MK_AT_BODY + 57 || hit == MK_AT_BODY + 88) {
            box->y += 7;
            box->h += 7;
        }
        break;
    case PL_BB_HOOD:
        if (hit == ATCK_CROUCH_LP && p->frame_box == &p->frame_box_tbl[31] && no == 26) extend = 2;
        break;
    case PL_ROLL:
        if (hit == ATCK_CROUCH_LP && no == 26) extend = 3;
        break;
    case PL_CHARLIE:
        if (beta(p) && hit == 0x35 && p->frame_box == &p->frame_box_tbl[70] && no == 92) {
            box->y += 6;
            box->h += 6;
        }
        break;
    case PL_MARROW:
        if (beta(p) && hit == 0x31 && p->frame_box == &p->frame_box_tbl[63] && no == 85) extend = 2;
        break;
    case PL_KEN:
        if (hit == ATCK_CROUCH_HP && p->frame_box == &p->frame_box_tbl[47] && no == 20 &&
            same && confirmed(p, f) && f->ken == 2) extend = 3;
        break;
    case PL_RYU:
        if (p->act_st == N_SUPER && p->pl_sp_type == 11 && hit == 0x59 &&
            p->frame_box == &p->frame_box_tbl[69] && no == 58 && same && confirmed(p, f) && !f->air) extend = 3;
        break;
    case PL_MORRIGAN:
        if (p->act_st == N_SUPER && p->char_no.b.grp == Char_Super && p->char_no.b.no == 7 &&
            hit == 0x3b && p->frame_box == &p->frame_box_tbl[59] && no == 73 && same && confirmed(p, f) && f->air && f->medium)
            box->h += 4;
        break;
    }
    box->x -= extend;
    box->w += extend;
}
