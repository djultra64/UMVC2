/* Ultimate Mode's repetition limits, by victim and uninterrupted route. */
#include "ultimate_routes.h"

#include "pl_char.h"
#include "pl_color.h"
#include "pl01_def.h"
#include "pl15_def.h"
#include "pl1b_def.h"
#include "pl2c_def.h"
#include "pl2e_def.h"
#include "pl33_def.h"
#include "ultimate_combat.h"

enum Route {
    MAGNETO, IRON_MAN, WAR_MACHINE, BLACKHEART, SABRETOOTH, CHUN_LI, ZANGIEF, AMINGO,
    ROUTE_COUNT
};

enum { MAX_CYCLES = 3, FIGHTER_SLOTS = 6, MAX_DEMON_HOLDS = 32 };
enum { OPENED = 1, FOLLOWUP, COMPLETE };
enum { PROTECTED = 1, RELEASE_AT_END = 2 };

typedef struct {
    unsigned activation;
    Uint8 owner;
    Uint8 phase;
    Uint8 cycles;
    Uint8 corner;
} RouteProgress;

typedef struct {
    unsigned id;
    unsigned holders;
} DemonVolley;

typedef struct {
    RouteProgress route[ROUTE_COUNT];
    unsigned completed_volleys[MAX_CYCLES];
    DemonVolley active_volleys[MAX_DEMON_HOLDS];
    unsigned demon_holds;
    Uint8 protection;
} VictimRoutes;

static struct {
    VictimRoutes victim[FIGHTER_SLOTS];
    Uint8 jump[FIGHTER_SLOTS];
    Uint8 demon_generation[FIGHTER_SLOTS];
} ult_routes;

static int point_slot(const PLAYER_WORK *fighter)
{
    if (!fighter || fighter->chain_no != CHAIN_PL || !fighter->be_flag ||
        fighter->vital_new <= 0 || fighter->ko_flag || fighter->team_no) return -1;
    return ultimate_slot(fighter);
}

static int route_for_fighter(Uint8 fighter)
{
    switch (fighter) {
    case PL_MAGNETO: return MAGNETO;
    case PL_IRON_MAN: return IRON_MAN;
    case PL_WAR_MACHINE: return WAR_MACHINE;
    case PL_BLACKHEART: return BLACKHEART;
    case PL_SABRETOOTH: return SABRETOOTH;
    case PL_CHUN_LI: return CHUN_LI;
    case PL_ZANGIEF: return ZANGIEF;
    case PL_AMINGO: return AMINGO;
    default: return -1;
    }
}

static int corner(const PLAYER_WORK *victim)
{
    /* The camera stops 320 units from the stage end and the fighters stop
       285 units from camera center. A scrollable screen edge is not a corner. */
    if (victim->pos.x <= scr_work.stage_left + 35.0f) return WALL_LEFT;
    if (victim->pos.x >= scr_work.stage_right - 35.0f) return WALL_RIGHT;
    return 0;
}

static void clear_progress(RouteProgress *progress)
{
    progress->owner = 0;
    progress->activation = 0;
    progress->phase = 0;
    progress->corner = 0;
}

static void complete(RouteProgress *progress)
{
    if (progress->cycles < MAX_CYCLES) progress->cycles++;
    clear_progress(progress);
}

static int seen_volley(const VictimRoutes *victim, unsigned volley)
{
    unsigned i;

    for (i = 0; i < MAX_CYCLES; i++) {
        if (victim->completed_volleys[i] == volley) return 1;
    }
    return 0;
}

static int airborne_normal(const PLAYER_WORK *attack)
{
    return attack->act_st == N_NML_ATCK && !attack->fly_flag &&
           attack->pl_stance == STANCE_AIR;
}

static int magneto_kick(unsigned no)
{
    return (no >= ATCK_JUMP_LK && no <= ATCK_JUMP_HK) || no == pl2c_at_jdown_lk;
}

static int kaze(const PLAYER_WORK *attack)
{
    return attack->act_st == N_SPECIAL && attack->pl_sp_type == pl15_sp_kaze &&
           attack->pl_stance == STANCE_AIR;
}

static int lariat(const PLAYER_WORK *attack)
{
    unsigned no = attack->atck_no & ATCK_NO_MASK;

    return attack->act_st == N_SPECIAL &&
           (attack->pl_sp_type == pl01_sp_lariat || attack->pl_sp_type == pl01_sp_qlariat) &&
           no >= pl01_at_lariat && no <= pl01_at_jqlariat;
}

static int iron_jump_normal(int route, unsigned no)
{
    if (no >= ATCK_JUMP_LP && no <= ATCK_JUMP_HK) return 1;
    if (route == IRON_MAN) {
        return no == pl33_at_jup_hp || no == pl33_at_jdown_hp ||
               no == pl33_at_jup_hk || no == pl33_at_jdown_hk;
    }
    return no == pl2e_at_jup_hp || no == pl2e_at_jdown_hp ||
           no == pl2e_at_jup_hk || no == pl2e_at_jdown_hk;
}

static int route_starter(const PLAYER_WORK *victim, const PLAYER_WORK *attack,
                         const VictimRoutes *state, int owner, int route)
{
    const RouteProgress *progress = &state->route[route];
    unsigned no = attack->atck_no & ATCK_NO_MASK;
    unsigned volley;
    unsigned i;

    if (route == BLACKHEART) {
        if (attack->chain_no != CHAIN_SHL || attack->ef_no != 0x3504) return 0;
        volley = ultimate_demon_volley(attack);
        if (!volley || seen_volley(state, volley)) return 0;
        for (i = 0; i < MAX_DEMON_HOLDS; i++) {
            if (state->active_volleys[i].id == volley) return 0;
        }
        return 1;
    }
    if (attack->chain_no != CHAIN_PL) return 0;
    switch (route) {
    case MAGNETO:
        return !progress->phase && ult_routes.jump[owner] == N_SJUMP &&
               airborne_normal(attack) && magneto_kick(no);
    case IRON_MAN:
    case WAR_MACHINE:
        return !progress->phase && ult_routes.jump[owner] == N_JUMP &&
               airborne_normal(attack) && iron_jump_normal(route, no);
    case SABRETOOTH:
        return attack->act_st == N_NML_ATCK && attack->pl_stance == STANCE_CROUCH &&
               no == ATCK_CROUCH_LK && corner(victim);
    case CHUN_LI:
        return airborne_normal(attack) && no == pl1b_at_jdown_hk;
    case ZANGIEF:
        return lariat(attack) && progress->activation != ultimate_activation(attack);
    case AMINGO:
        return kaze(attack) && corner(victim) &&
               progress->activation != ultimate_activation(attack);
    }
    return 0;
}

static void knock_away(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    /* Use the existing recoverable knockback, with its normal air recovery
       and wall handling. The intercepted contact never enters damage setup. */
    victim->routine_1 = PL_DAMAGE;
    victim->routine_2 = victim->routine_3 = 0;
    victim->dm_no = 1;
    victim->dm_dir = 29;
    victim->timer0 = 0;
    victim->recover_timer = 4;
    victim->recover_ng_flag = 0;
    victim->fly_screen_flag = 0;
    victim->wall_hit_flag = 0;
    victim->fly_flag = victim->sjump_flag = 0;
    victim->dm_attr = 0;
    victim->blow_spd = victim->blow_acc = 0.0f;
    victim->guard_cnt = 0;
    victim->down_hit_flag = victim->down_lift_flag = 0;
    victim->snap_partner = 0;
    victim->hit_stop = 0;
    victim->disp_flag = 1;
    victim->rot[2] = 0;
    victim->scale = victim->pl_scale;
    victim->alpha = 1.0f;
    victim->pos.y = victim->pos.y < victim->ground_y ? victim->ground_y : victim->pos.y;
    victim->pl_stance = STANCE_AIR;
    victim->back_spd_x = attack->disp_dir ? DOT_X(5.0f) : -DOT_X(5.0f);
    victim->back_spd_y = DOT_Y(5.0f);
    attack->hit_flag |= HR_ONCE;
    act_st_set(victim, N_DAMAGE);
    pl_char_set(victim, Char_Damage, 10);
    pl_color_set(victim, 1);
}

int ultimate_routes_intercept(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    const PLAYER_WORK *owner;
    VictimRoutes *state;
    int target, source, route;

    if (!ultimate_active()) return 0;
    target = point_slot(victim);
    if (attack->chain_no != CHAIN_PL &&
        (attack->chain_no != CHAIN_SHL || attack->ef_no != 0x3504)) return 0;
    owner = attack->chain_no == CHAIN_PL ? attack : attack->master_w;
    source = attack->chain_no == CHAIN_PL ? point_slot(owner) : ultimate_slot(owner);
    if (target < 0 || source < 0 || victim->pl_no == owner->pl_no) return 0;
    route = route_for_fighter(owner->pl_type);
    if (route < 0) return 0;
    state = &ult_routes.victim[target];
    if (state->route[route].cycles < MAX_CYCLES ||
        !route_starter(victim, attack, state, source, route)) return 0;

    knock_away(victim, attack);
    ultimate_routes_protect(victim);
    return 1;
}

void ultimate_routes_hit(PLAYER_WORK *victim, PLAYER_WORK *attack)
{
    VictimRoutes *state;
    RouteProgress *progress;
    int target, owner, route, hit_corner;
    unsigned no, activation;

    if (!ultimate_active() || attack->chain_no != CHAIN_PL) return;
    target = point_slot(victim);
    owner = point_slot(attack);
    if (target < 0 || owner < 0 || victim->pl_no == attack->pl_no) return;
    route = route_for_fighter(attack->pl_type);
    if (route < 0) return;
    state = &ult_routes.victim[target];
    progress = &state->route[route];
    if (progress->cycles == MAX_CYCLES) return;
    no = attack->atck_no & ATCK_NO_MASK;
    activation = ultimate_activation(attack);

    if (route == MAGNETO && ult_routes.jump[owner] == N_SJUMP && airborne_normal(attack)) {
        if (!progress->phase && (no == ATCK_JUMP_LK || no == pl2c_at_jdown_lk)) {
            progress->phase = OPENED;
        } else if (progress->phase == FOLLOWUP && activation != progress->activation &&
                   magneto_kick(no)) {
            progress->phase = COMPLETE;
        } else {
            return;
        }
    } else if ((route == IRON_MAN || route == WAR_MACHINE) && ult_routes.jump[owner] == N_JUMP &&
               airborne_normal(attack) && iron_jump_normal(route, no)) {
        if (!progress->phase) {
            progress->phase = OPENED;
        } else if (progress->phase == OPENED && activation != progress->activation &&
                   no == (route == IRON_MAN ? pl33_at_jup_hp : pl2e_at_jup_hp)) {
            progress->phase = COMPLETE;
        } else {
            return;
        }
    } else if (route == SABRETOOTH && attack->act_st == N_NML_ATCK &&
               attack->pl_stance == STANCE_CROUCH && (hit_corner = corner(victim))) {
        if (no == ATCK_CROUCH_LK) {
            progress->phase = OPENED;
            progress->corner = hit_corner;
        } else if (progress->phase == OPENED && no == ATCK_CROUCH_MK &&
                   progress->corner == hit_corner && activation != progress->activation) {
            progress->phase = FOLLOWUP;
        } else {
            return;
        }
    } else if ((route != CHUN_LI && route != ZANGIEF && route != AMINGO) ||
               !route_starter(victim, attack, state, owner, route)) {
        return;
    } else {
        progress->phase = COMPLETE;
    }
    progress->owner = owner + 1;
    progress->activation = activation;
}

void ultimate_routes_action(PLAYER_WORK *fighter, Uint8 action)
{
    int owner, route, target;
    RouteProgress *progress;

    if (!ultimate_active()) return;
    owner = point_slot(fighter);
    if (owner < 0) return;
    route = route_for_fighter(fighter->pl_type);
    if (route < 0) return;

    switch (action) {
    case N_JUMP:
    case N_SJUMP:
        ult_routes.jump[owner] = action;
        if (route != MAGNETO && route != IRON_MAN && route != WAR_MACHINE && route != AMINGO) return;
        break;
    case N_AIR_DASH:
        if (route != MAGNETO || !(fighter->dir & (KEY_DOWN >> 10)) ||
            ((fighter->dir & 3) != 1 && (fighter->dir & 3) != 2)) return;
        for (target = 0; target < FIGHTER_SLOTS; target++) {
            progress = &ult_routes.victim[target].route[route];
            if (progress->owner == owner + 1 && progress->phase == OPENED) {
                progress->phase = FOLLOWUP;
            }
        }
        return;
    case N_LAND:
    case N_FLY:
    case N_CAUGHT:
    case N_DAMAGE:
    case N_CHANGE:
        ult_routes.jump[owner] = 0;
        break;
    default:
        return;
    }
    if (route == BLACKHEART) return;
    for (target = 0; target < FIGHTER_SLOTS; target++) {
        progress = &ult_routes.victim[target].route[route];
        if (progress->owner != owner + 1) continue;
        if (action == N_LAND && (route == MAGNETO || route == IRON_MAN ||
                                 route == WAR_MACHINE || route == AMINGO) &&
            progress->phase == COMPLETE) {
            complete(progress);
        } else if (action != N_LAND || route != SABRETOOTH) {
            clear_progress(progress);
        }
    }
}

void ultimate_routes_fang_capture(PLAYER_WORK *owner, PLAYER_WORK *victim)
{
    RouteProgress *progress;
    int source, target;

    if (!ultimate_active()) return;
    source = point_slot(owner);
    target = point_slot(victim);
    if (source < 0 || target < 0) return;
    progress = &ult_routes.victim[target].route[SABRETOOTH];
    if (progress->owner == source + 1 && progress->phase == FOLLOWUP &&
        progress->corner == corner(victim)) {
        progress->phase = COMPLETE;
        progress->activation = ultimate_activation(owner);
    }
}

void ultimate_routes_fang_release(PLAYER_WORK *owner, PLAYER_WORK *victim)
{
    RouteProgress *progress;
    int source, target;

    if (!ultimate_active()) return;
    source = point_slot(owner);
    target = point_slot(victim);
    if (source < 0 || target < 0) return;
    progress = &ult_routes.victim[target].route[SABRETOOTH];
    if (progress->owner == source + 1 && progress->phase == COMPLETE &&
        progress->activation == ultimate_activation(owner) &&
        victim->routine_1 == PL_CAUGHT && victim->catch_w == owner) complete(progress);
}

static void finish_activation(PLAYER_WORK *owner, int route)
{
    int source, target;
    unsigned activation;

    if (!ultimate_active()) return;
    source = point_slot(owner);
    if (source < 0) return;
    activation = ultimate_activation(owner);
    for (target = 0; target < FIGHTER_SLOTS; target++) {
        RouteProgress *progress = &ult_routes.victim[target].route[route];

        if (progress->owner == source + 1 && progress->phase == COMPLETE &&
            progress->activation == activation) complete(progress);
    }
}

void ultimate_routes_stomp_bounce(PLAYER_WORK *owner)
{
    finish_activation(owner, CHUN_LI);
}

void ultimate_routes_lariat_end(PLAYER_WORK *owner)
{
    finish_activation(owner, ZANGIEF);
}

Uint8 ultimate_routes_demon_capture(PLAYER_WORK *victim, unsigned volley)
{
    VictimRoutes *state;
    DemonVolley *free_hold = NULL;
    unsigned i;
    int target;

    if (!ultimate_active() || !volley || (target = point_slot(victim)) < 0) return 0;
    state = &ult_routes.victim[target];
    if (seen_volley(state, volley)) return 0;
    if (!ult_routes.demon_generation[target]) ult_routes.demon_generation[target] = 1;
    for (i = 0; i < MAX_DEMON_HOLDS; i++) {
        DemonVolley *hold = &state->active_volleys[i];

        if (hold->id == volley) {
            hold->holders++;
            state->demon_holds++;
            return ult_routes.demon_generation[target];
        }
        if (!free_hold && !hold->id) free_hold = hold;
    }
    if (!free_hold || state->route[BLACKHEART].cycles == MAX_CYCLES) return 0;
    free_hold->id = volley;
    free_hold->holders = 1;
    state->demon_holds++;
    return ult_routes.demon_generation[target];
}

void ultimate_routes_demon_release(PLAYER_WORK *victim, unsigned volley, Uint8 generation)
{
    VictimRoutes *state;
    unsigned i;
    int target;

    if (!ultimate_active() || !volley || !generation || (target = point_slot(victim)) < 0 ||
        generation != ult_routes.demon_generation[target]) return;
    state = &ult_routes.victim[target];
    for (i = 0; i < MAX_DEMON_HOLDS; i++) {
        DemonVolley *hold = &state->active_volleys[i];

        if (hold->id != volley) continue;
        state->demon_holds--;
        if (!--hold->holders) {
            RouteProgress *progress = &state->route[BLACKHEART];

            hold->id = 0;
            if (progress->cycles < MAX_CYCLES) {
                state->completed_volleys[progress->cycles] = volley;
                complete(progress);
            }
        }
        return;
    }
}

void ultimate_routes_protect(PLAYER_WORK *victim)
{
    int target;

    if (ultimate_active() && (target = point_slot(victim)) >= 0) {
        ult_routes.victim[target].protection = PROTECTED;
    }
}

int ultimate_routes_protected(const PLAYER_WORK *victim)
{
    int target;

    return ultimate_active() && (target = point_slot(victim)) >= 0 &&
           ult_routes.victim[target].protection;
}

static void clear_victim(int slot)
{
    VictimRoutes *state = &ult_routes.victim[slot];

    /* Stale release callbacks from before a defensive opportunity must
       never close a capture that started after that opportunity. */
    if (state->demon_holds) {
        if (!++ult_routes.demon_generation[slot]) ult_routes.demon_generation[slot] = 1;
    }
    memset(state, 0, sizeof(*state));
}

static void clear_attacker(const PLAYER_WORK *fighter, int slot)
{
    int route = route_for_fighter(fighter->pl_type);
    int target;

    ult_routes.jump[slot] = 0;
    if (route < 0 || route == BLACKHEART) return;
    for (target = 0; target < FIGHTER_SLOTS; target++) {
        RouteProgress *progress = &ult_routes.victim[target].route[route];

        if (progress->owner == slot + 1) clear_progress(progress);
    }
}

void ultimate_routes_step(PLAYER_WORK *fighter)
{
    int slot = ultimate_slot(fighter);
    VictimRoutes *state;

    if (!ultimate_active() || slot < 0) return;
    state = &ult_routes.victim[slot];
    if (point_slot(fighter) < 0) {
        clear_victim(slot);
        clear_attacker(fighter, slot);
    } else if (ultimate_can_defend(fighter)) {
        Uint8 protection = state->protection;

        clear_victim(slot);
        /* Collisions and delayed grabs still run after the fighter can act. */
        if (protection) state->protection = PROTECTED | RELEASE_AT_END;
    }
}

void ultimate_routes_end_step(void)
{
    int slot;

    if (!ultimate_active()) return;
    for (slot = 0; slot < FIGHTER_SLOTS; slot++) {
        VictimRoutes *state = &ult_routes.victim[slot];

        if (state->protection & RELEASE_AT_END) state->protection = 0;
        if (point_slot(&pl_work[slot]) < 0) {
            clear_victim(slot);
            clear_attacker(&pl_work[slot], slot);
        }
    }
}

void ultimate_routes_reset(void)
{
    memset(&ult_routes, 0, sizeof(ult_routes));
}

