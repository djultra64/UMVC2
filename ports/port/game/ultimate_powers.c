
#include "player.h"
#include "hit_equ.h"
#include "pl00_def.h"
#include "pl01_def.h"
#include "pl12_def.h"
#include "pl1e_def.h"
#include "pl22_def.h"
#include "pl23_def.h"
#include "ultimate_combat.h"
#include "ultimate_powers.h"

enum { POWER_SLOTS = 6, TELEPORT_WINDOW = 150 };

typedef struct {
    unsigned step;
    unsigned start[2];
    unsigned count;
} TeleportHistory;

typedef struct {
    Uint8 cost;
    Uint8 move;
} DhcPayment;

static struct {
    TeleportHistory teleports[POWER_SLOTS];
    DhcPayment payments[POWER_SLOTS];
} ult_powers;

void ultimate_powers_reset(void)
{
    memset(&ult_powers, 0, sizeof(ult_powers));
}

void ultimate_powers_step(void)
{
    int i;

    if (!ultimate_active() || vs_sys_work.vs_st != VS_FIGHT) return;

    for (i = 0; i < POWER_SLOTS; ++i) {
        const PLAYER_WORK *fighter = &pl_work[i];
        int slot = ultimate_slot(fighter);
        if (slot < 0) continue;
        if (fighter->pl_type != PL_SAKURA || fighter->vital_new <= 0) {
            ult_powers.teleports[slot].count = 0;
        } else if (!vs_sys_work.game_stop && (!fighter->be_flag ||
                   (!fighter->hit_stop &&
                    (!fighter->target_w || !fighter->target_w->hyper_stop_flag)))) {
            ++ult_powers.teleports[slot].step;
        }
        if (!fighter->be_flag || fighter->vital_new <= 0 || fighter->team_type != 6 ||
            (fighter->act_st != N_CHANGE && fighter->act_st != N_SUPER)) {
            ult_powers.payments[slot].cost = 0;
        }
    }
}

int ultimate_sakura_teleport_start(const PLAYER_WORK *sakura)
{
    int slot = ultimate_slot(sakura);
    if (slot < 0) return 0;

    TeleportHistory *history = &ult_powers.teleports[slot];
    int repeated = history->count == 2 &&
                   history->step - history->start[0] < TELEPORT_WINDOW;
    if (history->count == 2) {
        history->start[0] = history->start[1];
        history->start[1] = history->step;
    } else {
        history->start[history->count++] = history->step;
    }
    return repeated;
}

/* Higher-cost moves accepted by the fighters' delayed-hyper command checks. */
static int dhc_cost(const PLAYER_WORK *in)
{
#ifdef TARGET_DC
    if (fighter_extra(in->pl_type)) {
        const FighterDef *def = host_fighter_def(in->pl_type);
        return def && def->hyper_cost ? def->hyper_cost(in->delay_sp_type) : 1;
    }
#endif
    switch (in->pl_type) {
    case PL_RYU:
        return in->delay_sp_type == pl00_sp_shin_shouryu ? 3 : 1;
    case PL_ZANGIEF:
        return in->delay_sp_type == pl01_sp_uab ? 3 : 1;
    case PL_HAYATO:
        return in->delay_sp_type == pl12_sp_black ? 3 : 1;
    case PL_AKUMA:
        return in->delay_sp_type == pl1e_sp_shungoku ? 3 : 1;
    case PL_SAKURA:
        return in->delay_sp_type == pl22_sp_shungoku ? 3 : 1;
    case PL_DAN:
        return in->delay_sp_type == pl23_sp_otoko ? 3 : 1;
    default:
        return 1;
    }
}

int ultimate_hayato_dhc_cost(PLAYER_WORK *out, const PLAYER_WORK *in)
{
    if (!ultimate_active() || out->pl_type != PL_HAYATO ||
        out->act_st != N_SUPER ||
        (out->pl_sp_type != pl12_sp_engetsu && out->pl_sp_type != pl12_sp_rasetsu) ||
        !pl12_free_ck(out)) return 0;
    return dhc_cost(in);
}

void ultimate_dhc_prepay(const PLAYER_WORK *in, int cost)
{
    int slot = ultimate_slot(in);
    if (slot < 0) return;
    ult_powers.payments[slot].cost = (Uint8)cost;
    ult_powers.payments[slot].move = in->delay_sp_type;
}

int ultimate_dhc_charge(const PLAYER_WORK *in, int cost)
{
    if (!cost || !ultimate_active() || in->team_type != 6 || in->act_st != N_SUPER) return cost;

    int slot = ultimate_slot(in);
    if (slot < 0) return cost;

    DhcPayment *payment = &ult_powers.payments[slot];
    if (payment->cost == cost && payment->move == in->pl_sp_type) {
        payment->cost = 0;
        return 0;
    }
    return cost;
}

/* Used by the caught routine as a separate hit record for this throw. */
static HIT_DATA thanos_air_throw = {
    .damage = 12,
    .damage_type = BU_O,
    .atck_kind = A_NOM | 0x40,
    .hit_stop = 8,
    .sandbag_time = 12,
    .vector = 24, /* horizontal, away from the thrower after catch_blow_spd_fix mirrors x */
    .power = 5,
    .atck_range = 0x80,
    .hit_mark = 0x80,
    .hit_flag = NO_WEIGHT,
};

HIT_DATA *ultimate_thanos_air_throw_data(const PLAYER_WORK *victim)
{
    const PLAYER_WORK *thrower = victim->catch_w;
    if (ultimate_active() && thrower && thrower->pl_type == PL_THANOS &&
        victim->catch_no == ULTIMATE_THANOS_AIR_THROW) {
        return &thanos_air_throw;
    }
    return 0;
}

/* caught_blow_fly enters air recovery as soon as its timer expires.
   caught_blow_down opens the roll window after the escape timer. */
int ultimate_caught_defense(const PLAYER_WORK *victim)
{
    if (victim->routine_1 != PL_CAUGHT ||
        victim->catch_type != ULTIMATE_THANOS_AIR_THROW_REACTION ||
        !ultimate_thanos_air_throw_data(victim)) return 0;

    if (victim->routine_2 == 2) {
        return !victim->fly_screen_flag && victim->ukemi_flag &&
               (!victim->escape_timer || (victim->escape_timer == 1 &&
                victim->routine_3 == 3 && !victim->catch_w->hit_stop));
    }

    if (victim->routine_2 != 3 &&
        (victim->routine_2 != 1 || victim->recover_timer > 0 || victim->dm_no == 2)) return 0;
    if ((victim->auto_guard_timer > 1 || victim->atck_ng_timer > 1) &&
        (victim->guard_ng_timer > 1 || (victim->armor_flag & ARMOR_HEAVY))) return 0;

    if (victim->pl_type != PL_DHALSIM) return 1;
    if (victim->routine_2 != 3) return 0;
    if (victim->cg_ctr != 1) return victim->cg_type != 0;

    /* Dhalsim checks cg_type after advancing Damage 30 by one step. */
    return !(victim->cg_end_flag & CG_END) && victim->cg_adrs &&
           victim->cg_adrs[sizeof(CHAR_DATA) + 1] != 0;
}
