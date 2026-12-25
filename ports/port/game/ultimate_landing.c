/* Ultimate Mode landing buffers and confirmed air cancels.
   Tron Bonne and Shuma-Gorath store one grounded command finished in the last three steps before
   landing and start it on the first legal grounded step. Omega Red and SonSon only remember,
   for the hyper just started, that it was canceled from a confirmed air normal.
   The native reader supplies completed commands, including its regular lever and button timing. */
#include "ultimate_landing.h"

#include "ultimate_combat.h"

enum { SLOTS = 6, WINDOW = 3 };

typedef struct {
    unsigned activation;  /* the attacker's attack that opened the buffer */
    unsigned sequence;    /* the victim's, sampled on the first step after the hit */
    Uint16 sw;            /* the buttons that finished the stored command */
    Uint8 armed;          /* a clean hit opened the buffer */
    Uint8 sampled;        /* sequence is the victim's */
    Uint8 victim;         /* the victim's slot */
    Uint8 stored;         /* a command finished in the air is held */
    Sint8 age;            /* zero on the command step, -1 until hit stop ends */
    Uint8 pending;        /* it landed and waits for the first legal grounded step */
    Uint8 falling;        /* the fighter has stopped rising since the hit */
} Landing;

typedef struct {
    Uint8 on;             /* the hyper began from a confirmed air normal */
    Uint8 fighter;
    Uint8 hyper;
} Cancel;

static struct {
    Landing landing[SLOTS];
    Cancel cancel[SLOTS];
    unsigned hsmash_paid[SLOTS];
} ult_landing;

void ultimate_landing_reset(void)
{
    memset(&ult_landing, 0, sizeof ult_landing);
}

void ultimate_landing_state(STATE_ADD add)
{
    add(&ult_landing, sizeof ult_landing, "ultimate_landing");
}

static const UltimateLandingMove *move_for(Uint8 fighter)
{
    switch (fighter) {
    case PL_TRON: return &pl10_landing_move;
    case PL_SHUMA_GORATH: return &pl2d_landing_move;
    default: return NULL;
    }
}

static int point_slot(const PLAYER_WORK *p)
{
    if (!p || p->chain_no != CHAIN_PL || !p->be_flag || !p->vital_new || p->team_no) return -1;
    return ultimate_slot(p);
}

static void clear(Landing *b)
{
    memset(b, 0, sizeof *b);
}

/* com_ok calls here only after the normal motion, simultaneous-button and timing checks.
   Claim exactly the grounded command belonging to this fighter and this confirmed descent.
   Do not spend meter or draw another random input window. */
int ultimate_landing_input(PLAYER_WORK *p, const Uint16 *com, Uint16 sw)
{
    const UltimateLandingMove *m;
    int slot;
    if (!ultimate_active() || vs_sys_work.game_stop || p->pl_stance != STANCE_AIR ||
        !(m = move_for(p->pl_type)) || m->com != com || (slot = point_slot(p)) < 0) return 0;
    Landing *b = &ult_landing.landing[slot];
    if (!b->armed || b->activation != ultimate_activation(p) || b->pending) return 0;
    b->stored = 1;
    b->age = p->hit_stop ? -1 : 0;
    b->sw = sw;
    return 1;
}

/* The normal chain reader also sees the presses consumed by com_ok, including
   pl_stop_now from hit stop. Reserve just those buttons when the current fall
   reaches the floor within the window. An earlier motion still chains normally.
   Use the same vertical integration as pl_jump_move, without moving the fighter. */
Uint16 ultimate_landing_buttons(const PLAYER_WORK *p)
{
    int slot = ultimate_slot(p);
    if (slot < 0 || !ultimate_active() || p->pl_stance != STANCE_AIR) return 0;
    const Landing *b = &ult_landing.landing[slot];
    if (!b->stored || b->pending || p->spd.y > 0.0f) return 0;
    Float y = p->pos.y, speed = p->spd.y;
    for (int step = b->age > 0 ? b->age : 0; step < WINDOW; ++step) {
        y += speed;
        if (y <= p->ground_y) {
            /* A new press on a subsequent step is an independent input. */
            return b->age > 0 ? b->sw & ~p->pl_now_lvbt : b->sw;
        }
        speed += p->acc.y;
    }
    return 0;
}

/* The acts a descent that began from a hit may be in. Any other is a different action. */
static int descent_act(Uint8 act)
{
    switch (act) {
    case N_JUMP: case N_JUMP_AIR: case N_SJUMP: case N_SJUMP_AIR:
    case N_NML_ATCK: case N_SPECIAL: case N_LAND: case N_STAND: case N_FALL:
        return 1;
    default:
        return 0;
    }
}

/* The engine calls act_st_set for the end of a normal and for landing,
   too. Only these neutral transitions belong to the same descent. */
void ultimate_landing_action(PLAYER_WORK *p, Uint8 action)
{
    int slot = ultimate_slot(p);
    if (slot < 0 || !move_for(p->pl_type)) return;
    ult_landing.hsmash_paid[slot] = 0;
    Landing *b = &ult_landing.landing[slot];
    if (!b->armed) return;
    switch (action) {
    case N_JUMP_AIR: case N_SJUMP_AIR: case N_FALL: case N_LAND: case N_STAND:
        b->activation = ultimate_activation(p);
        break;
    default:
        clear(b);
        break;
    }
}

/* Whether the opened buffer still belongs to the descent that followed the hit. */
static int descent_valid(const PLAYER_WORK *p, Landing *b)
{
    const PLAYER_WORK *victim = p->target_w;

    if (p->routine_1 != PL_NORM || p->ko_flag || p->fly_flag || !descent_act(p->act_st)) return 0;
    if (vs_sys_work.ctrl_flag & (CTRL_NO_INPUT | CTRL_WALK)) return 0;
    if (vs_sys_work.team_hyper_flag & (1 << p->pl_no)) return 0;
    if (ultimate_activation(p) != b->activation) return 0;
    if (point_slot(victim) != b->victim || victim->ko_flag) return 0;
    if (!b->sampled) {
        b->sequence = ultimate_sequence(victim);
        b->sampled = 1;
    } else if (ultimate_sequence(victim) != b->sequence) {
        return 0;
    }
    if (p->pl_stance == STANCE_AIR) {
        if (p->spd.y <= 0.0f) b->falling = 1;
        else if (b->falling) return 0;
    }
    return 1;
}

/* pl_com.c's com_ok and the move's own state check, for a move done on the ground. */
static int may_start(PLAYER_WORK *p, Uint16 attr)
{
    if (p->team_no || p->routine_1 != PL_NORM) return 0;
    if (p->pl_stance == STANCE_AIR || p->pos.y > p->ground_y) return 0;
    if (vs_sys_work.ctrl_flag & (CTRL_NO_INPUT | CTRL_WALK)) return 0;
    if (vs_sys_work.team_hyper_flag & 1 << p->pl_no) return 0;
    if (attr & COM_FREE) return 1;
    if ((attr & COM_ATCK_NG) && (p->cg_atck_flag & CG_ATCK_ALL)) return 0;
    return (attr & COM_HYPER) ? sp_ok_hyper_ck(p) : sp_ok_ck(p);
}

static void land(PLAYER_WORK *p, Landing *b, const UltimateLandingMove *m)
{
    Uint16 sw;

    if (!may_start(p, m->com[1])) return;
    sw = b->sw;
    clear(b);
    if (m->start(p, sw) && m == &pl2d_landing_move)
        ult_landing.hsmash_paid[ultimate_slot(p)] = ultimate_activation(p);
}

int ultimate_hsmash_paid(const PLAYER_WORK *p)
{
    int slot = ultimate_slot(p);
    return slot >= 0 && ultimate_active() && p->pl_type == PL_SHUMA_GORATH &&
           ult_landing.hsmash_paid[slot] &&
           ult_landing.hsmash_paid[slot] == ultimate_activation(p);
}

void ultimate_landing_step(PLAYER_WORK *p)
{
    const UltimateLandingMove *m;
    Cancel *c;
    Landing *b;
    int slot;

    if (!ultimate_active() || !p || p->chain_no != CHAIN_PL || (slot = ultimate_slot(p)) < 0) return;
    c = &ult_landing.cancel[slot];
    if (c->on && (c->fighter != p->pl_type || c->hyper != p->pl_sp_type || p->act_st != N_SUPER ||
                  p->routine_1 != PL_NORM)) c->on = 0;
    if (!(m = move_for(p->pl_type))) return;
    b = &ult_landing.landing[slot];
    if (point_slot(p) < 0) {
        clear(b);
        return;
    }
    if (b->pending) {
        if (!descent_valid(p, b)) clear(b);
        else if (!p->hit_stop) land(p, b, m);
        return;
    }
    if (b->armed && !descent_valid(p, b)) clear(b);
    if (p->pl_stance == STANCE_AIR) {
        if (b->stored && !p->hit_stop && ++b->age >= WINDOW) b->stored = b->age = 0;
        return;
    }
    if (b->armed && b->stored) {
        b->pending = 1;
        if (!p->hit_stop) land(p, b, m);
        return;
    }
    clear(b);
}

void ultimate_landing_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker)
{
    const UltimateLandingMove *m;
    Landing *b;
    int target, owner;

    if (!ultimate_active() || !victim || !attacker) return;
    if ((target = ultimate_slot(victim)) >= 0) clear(&ult_landing.landing[target]);
    if (attacker->chain_no != CHAIN_PL || victim->chain_no != CHAIN_PL || attacker->target_w != victim ||
        point_slot(victim) < 0 || victim->ko_flag || victim->pl_no == attacker->pl_no ||
        (owner = point_slot(attacker)) < 0 || attacker->pl_stance != STANCE_AIR ||
        !(m = move_for(attacker->pl_type)) || !m->arms(attacker)) return;
    b = &ult_landing.landing[owner];
    clear(b);
    b->armed = 1;
    b->victim = (Uint8)target;
    b->activation = ultimate_activation(attacker);
}

void ultimate_landing_cancel(PLAYER_WORK *p)
{
    Cancel *c;
    int slot;

    if (!ultimate_active() || !p || p->chain_no != CHAIN_PL || (slot = ultimate_slot(p)) < 0) return;
    c = &ult_landing.cancel[slot];
    c->fighter = p->pl_type;
    c->hyper = p->pl_sp_type;
    c->on = p->pl_stance == STANCE_AIR && ultimate_air_confirm(p) ? 1 : 0;
}

int ultimate_landing_confirmed(const PLAYER_WORK *p)
{
    const Cancel *c;
    int slot;

    if (!ultimate_active() || !p || p->chain_no != CHAIN_PL || (slot = ultimate_slot(p)) < 0) return 0;
    c = &ult_landing.cancel[slot];
    return c->on && c->fighter == p->pl_type && c->hyper == p->pl_sp_type && p->act_st == N_SUPER &&
           p->routine_1 == PL_NORM;
}
