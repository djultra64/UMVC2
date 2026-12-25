/* Ultimate Mode's corrections for Jill, War Machine, Cammy, Colossus and Captain Commando. See
   ultimate_projectiles.h. One record per fighter slot says which of the five activations is running,
   which opposing point fighter earned its correction and that fighter's sequence at the time. Nothing
   here is a pointer: the record is saved and restored whole by rollback. */

#include "player.h"
#include "pl32_def.h"
#include "ultimate_combat.h"
#include "ultimate_projectiles.h"

enum { RUN_SLOTS = 6 };

enum { KIND_NONE, KIND_ROCKET, KIND_PROTON, KIND_BEE, KIND_DIVE, KIND_SWORD };

/* the shells' modules: shl11_02, shl2e_06 and the chain Shl38_02_set makes (stamped 0x3803) */
enum { EF_ROCKET = 0x1102, EF_PROTON = 0x2e06, EF_SWORD = 0x3803 };

#define ROCKET_SHIFT    6.0f    /* units: up to this far toward the centre of the victim's body */
#define SWORD_BUDGET    4.0f    /* units of vertical push given back by one confirmed hit */
#define DIVE_HEIGHT     144.0f  /* units: Original's DOT_Y(192) after a clean hit on the way up */
#define DIVE_ORIGINAL   192.0f
#define SWORD_MARGIN    0.05f   /* what keeps the victim just inside the next segment's reach */

typedef struct {
    Uint8 kind;         /* the activation running, KIND_NONE until its begin */
    Uint8 victim;       /* 1 + the slot of the point fighter whose clean hit earned the correction, 0 none */
    Uint8 grounded;     /* Colossus: the dive began on the ground */
    Uint8 pad;
    unsigned serial;    /* this activation's number: what its shells are stamped with */
    unsigned activation;/* ultimate_activation of the fighter when it began */
    unsigned sequence;  /* ultimate_sequence of the victim at the clean hit */
    float budget;       /* the sword: vertical push still to be given back for the last confirmed hit */
} Run;

static struct {
    unsigned serial;
    Run run[RUN_SLOTS];
} ult_projectiles;

void ultimate_projectiles_reset(void)
{
    memset(&ult_projectiles, 0, sizeof(ult_projectiles));
}

void ultimate_projectiles_state(STATE_ADD add)
{
    add(&ult_projectiles, sizeof(ult_projectiles), "ultimate_projectiles");
}

/* A fighter's work and its slot, or no slot for anything else. */
static int fighter_slot(const PLAYER_WORK *p)
{
    int slot;

    if (!p || p->chain_no != CHAIN_PL || !p->be_flag || p->team_no ||
        p->ko_flag || p->vital_new <= 0) return -1;
    slot = ultimate_slot(p);
    return slot >= 0 && slot < RUN_SLOTS ? slot : -1;
}

/* The fighter's record, started afresh for a new activation. */
static Run *begin(PLAYER_WORK *owner, int kind, Uint8 fighter)
{
    Run *r;
    int slot;

    if (!ultimate_active() || !owner || owner->pl_type != fighter) return NULL;
    if ((slot = fighter_slot(owner)) < 0) return NULL;
    r = &ult_projectiles.run[slot];
    memset(r, 0, sizeof(*r));
    if (!++ult_projectiles.serial) ++ult_projectiles.serial;
    r->kind = (Uint8)kind;
    r->serial = ult_projectiles.serial;
    r->activation = ultimate_activation(owner);
    return r;
}

/* The record of the activation the fighter is in now, or none: an earlier one, another kind, or
   Original. */
static Run *current(const PLAYER_WORK *owner, int kind)
{
    Run *r;
    int slot;

    if (!ultimate_active() || (slot = fighter_slot(owner)) < 0) return NULL;
    r = &ult_projectiles.run[slot];
    if (r->kind != kind || r->activation != ultimate_activation(owner)) return NULL;
    return r;
}

/* The point fighter who earned the correction, while his sequence is the one that did. */
static const PLAYER_WORK *held(const Run *r)
{
    const PLAYER_WORK *victim;

    if (!r->victim || r->victim > RUN_SLOTS) return NULL;
    victim = &pl_work[r->victim - 1];
    if (fighter_slot(victim) != r->victim - 1 || ultimate_sequence(victim) != r->sequence) return NULL;
    return victim;
}

/* The first clean hit binds the activation to its victim; a later one on the same chain changes
   nothing, and the same activation can earn it again only once the earlier chain has ended. */
static void earn(Run *r, int slot, const PLAYER_WORK *victim)
{
    if (held(r)) return;
    r->victim = (Uint8)(slot + 1);
    r->sequence = ultimate_sequence(victim);
}

static void stamp(PLAYER_WORK *shell, unsigned serial)
{
    shell->work3 = (Sint32)serial;
}

static int stamped(const PLAYER_WORK *shell, unsigned serial)
{
    return serial && (unsigned)shell->work3 == serial;
}

static int shell_of(const PLAYER_WORK *w, const PLAYER_WORK *owner, unsigned ef, int type)
{
    return w->chain_no != CHAIN_PL && w->ef_no == ef && w->master_w == owner &&
           (type < 0 || w->type == type);
}

void ultimate_projectiles_begin_rocket(PLAYER_WORK *jill)
{
    begin(jill, KIND_ROCKET, PL_JILL);
}

void ultimate_projectiles_begin_proton(PLAYER_WORK *machine)
{
    begin(machine, KIND_PROTON, PL_WAR_MACHINE);
}

void ultimate_projectiles_begin_bee(PLAYER_WORK *cammy)
{
    begin(cammy, KIND_BEE, PL_CAMMY);
}

void ultimate_projectiles_begin_dive(PLAYER_WORK *colossus)
{
    Run *r = begin(colossus, KIND_DIVE, PL_COLOSSUS);
    if (r) r->grounded = colossus->pl_stance != STANCE_AIR;
}

unsigned ultimate_projectiles_begin_sword(PLAYER_WORK *captain)
{
    Run *r = begin(captain, KIND_SWORD, PL_CAPTAIN_COMMANDO);
    return r ? r->serial : 0;
}

void ultimate_projectiles_hit(PLAYER_WORK *victim, PLAYER_WORK *attacker)
{
    PLAYER_WORK *owner, *striker;
    Run *r;
    int slot, victim_slot;

    if (!ultimate_active() || !victim || !attacker) return;
    victim_slot = fighter_slot(victim);
    if (victim_slot < 0) return;

    /* The striking work: the shell given, or the one the victim says hit him when the owner is given. */
    if (attacker->chain_no != CHAIN_PL) {
        owner = attacker->master_w;
        striker = attacker;
    } else {
        owner = attacker;
        striker = attacker;
        if (victim->dm_hit_w && victim->dm_hit_w != attacker &&
            victim->dm_hit_w->chain_no != CHAIN_PL && victim->dm_hit_w->master_w == attacker) {
            striker = victim->dm_hit_w;
        }
    }
    if ((slot = fighter_slot(owner)) < 0 || owner->pl_no == victim->pl_no) return;
    if (owner->target_w != victim) return;      /* the opposing point fighter, not a partner */

    r = &ult_projectiles.run[slot];
    if (!r->kind || r->activation != ultimate_activation(owner)) return;

    switch (r->kind) {
    case KIND_ROCKET:   /* a rocket or its explosion, not Jill's own body hit, a grenade or Tyrant's */
        if (!shell_of(striker, owner, EF_ROCKET, 1) || !stamped(striker, r->serial)) return;
        break;
    case KIND_PROTON:
        if (!shell_of(striker, owner, EF_PROTON, 1) || !stamped(striker, r->serial)) return;
        break;
    case KIND_BEE:
        if (striker != owner) return;
        break;
    case KIND_DIVE:     /* a grounded dive, struck on the way up: not the drop */
        if (striker != owner || !r->grounded ||
            (owner->atck_no & ATCK_NO_MASK) != pl32_at_dive) return;
        break;
    case KIND_SWORD:    /* the head or a link of the chain */
        if (!shell_of(striker, owner, EF_SWORD, -1) || !stamped(striker, r->serial)) return;
        break;
    default:
        return;
    }

    earn(r, victim_slot, victim);
    if (r->kind == KIND_SWORD && held(r) == victim) r->budget = DOT_Y(SWORD_BUDGET);
}

void ultimate_projectiles_rocket(PLAYER_WORK *rocket)
{
    const PLAYER_WORK *victim;
    Run *r;
    Float centre, shift, limit;

    if (!rocket || !(r = current(rocket->master_w, KIND_ROCKET))) return;
    if (!shell_of(rocket, rocket->master_w, EF_ROCKET, 1)) return;
    stamp(rocket, r->serial);
    if (!(victim = held(r))) return;

    centre = victim->pos.y + DOT_Y(victim->size_top * victim->scale.y * 0.5f);
    shift = centre - rocket->pos.y;
    limit = DOT_Y(ROCKET_SHIFT);
    if (shift > limit) shift = limit;
    else if (shift < -limit) shift = -limit;
    rocket->pos.y += shift;
}

int ultimate_projectiles_proton(PLAYER_WORK *shot, int y)
{
    Run *r;

    if (!shot || !(r = current(shot->master_w, KIND_PROTON))) return y;
    if (!shell_of(shot, shot->master_w, EF_PROTON, 1)) return y;
    stamp(shot, r->serial);
    return held(r) ? -12 + 3 * (y + 12) / 4 : y;
}

int ultimate_projectiles_bee(const PLAYER_WORK *cammy, int variation)
{
    Run *r;
    const PLAYER_WORK *victim;

    if (!cammy || !(r = current(cammy, KIND_BEE))) return variation;
    victim = held(r);
    return victim && victim == cammy->target_w ? 0 : variation;
}

Float ultimate_projectiles_dive_height(const PLAYER_WORK *colossus)
{
    Run *r = current(colossus, KIND_DIVE);

    return r && r->grounded && held(r) ? DOT_Y(DIVE_HEIGHT) : DOT_Y(DIVE_ORIGINAL);
}

Float ultimate_projectiles_sword_relief(const PLAYER_WORK *victim, const PLAYER_WORK *segment,
                                        const UltimateSwordGap *gap)
{
    Run *r;
    Float need;

    if (!victim || !segment || !gap || segment->chain_no == CHAIN_PL) return 0.0f;
    if (!(r = current(segment->master_w, KIND_SWORD)) || segment->ef_no != EF_SWORD) return 0.0f;
    if (!stamped(segment, r->serial) || held(r) != victim) return 0.0f;

    /* only a push that takes the victim out of a next segment he was within reach of */
    if (gap->push <= 0.0f || gap->x_reach < 0.0f || gap->y_before < 0.0f || gap->y_after >= 0.0f) return 0.0f;

    need = -gap->y_after + SWORD_MARGIN;
    if (need > gap->push || need > r->budget) return 0.0f;
    r->budget -= need;
    return need;
}
