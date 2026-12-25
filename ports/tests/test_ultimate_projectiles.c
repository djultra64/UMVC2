/* Ultimate's corrections for Jill's rockets, War Machine's Proton Cannon, Cammy's Killer Bee Assault,
   Colossus's Super Dive and Captain Commando's sword (docs/ULTIMATE_REBALANCE.md): who earns each,
   how long it lasts, what it leaves alone. The combat layer's own functions are stubs here. */
#include <stdio.h>
#include "player.h"
#define memcpy __builtin_memcpy
#define memcmp __builtin_memcmp
#define strcmp __builtin_strcmp
#include "pl32_def.h"
#include "ultimate_combat.h"
#include "ultimate_projectiles.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

PLAYER_WORK pl_work[6];

static int active;
static unsigned activation[6], sequence[6];

int ultimate_active(void) { return active; }
int ultimate_slot(const PLAYER_WORK *p) { return p >= pl_work && p < pl_work + 6 ? (int)(p - pl_work) : -1; }
unsigned ultimate_activation(const PLAYER_WORK *p) { int s = ultimate_slot(p); return s < 0 ? 0 : activation[s]; }
unsigned ultimate_sequence(const PLAYER_WORK *p) { int s = ultimate_slot(p); return s < 0 ? 0 : sequence[s]; }

enum { EF_ROCKET = 0x1102, EF_PROTON = 0x2e06, EF_SWORD = 0x3803 };

static PLAYER_WORK shells[16];

/* Slots 0, 2, 4 are one side's, 1, 3, 5 the other's; slot 0 attacks, slot 1 is the point fighter and 3 a
   partner. */
static PLAYER_WORK *setup(Uint8 fighter)
{
    memset(pl_work, 0, sizeof pl_work);
    memset(shells, 0, sizeof shells);
    memset(activation, 0, sizeof activation);
    memset(sequence, 0, sizeof sequence);
    for (int i = 0; i < 6; ++i) {
        pl_work[i].be_flag = 1;
        pl_work[i].vital_new = 144;
        pl_work[i].team_no = i / 2;
        pl_work[i].pl_no = (Uint8)(i & 1);
        pl_work[i].work_no = (Uint8)i;
        pl_work[i].scale.y = 1.0f;
    }
    pl_work[0].pl_type = fighter;
    pl_work[0].target_w = &pl_work[1];
    pl_work[1].pos.y = 50.0f;
    pl_work[1].size_top = 80;
    activation[0] = 1;
    sequence[1] = 7;
    sequence[3] = 9;
    ultimate_projectiles_reset();
    active = 1;
    return &pl_work[0];
}

static PLAYER_WORK *shell(int n, PLAYER_WORK *owner, unsigned ef, int type)
{
    PLAYER_WORK *s = &shells[n];
    memset(s, 0, sizeof *s);
    s->chain_no = CHAIN_SHL;
    s->ef_no = (Uint16)ef;
    s->type = (Uint8)type;
    s->master_w = owner;
    s->pl_no = owner->pl_no;
    return s;
}

static int near_to(Float a, Float b) { return a - b < 0.01f && b - a < 0.01f; }

/* where a rocket is aimed: the centre of the point fighter's body */
static Float centre(const PLAYER_WORK *foe) { return foe->pos.y + DOT_Y(foe->size_top * foe->scale.y * 0.5f); }

static int jill(void)
{
    PLAYER_WORK *me = setup(PL_JILL), *foe = &pl_work[1], *mate = &pl_work[3];
    PLAYER_WORK *first, *rocket, *other;
    Float high, low;

    ultimate_projectiles_begin_rocket(me);
    first = shell(0, me, EF_ROCKET, 1);
    first->pos.y = 400.0f;
    ultimate_projectiles_rocket(first);
    CHECK(first->pos.y == 400.0f && first->work3 != 0);    /* the first rocket's aim stays what it was */

    /* neither Jill's own body hit, nor a rocket on a partner, nor the same side, earns it */
    ultimate_projectiles_hit(foe, me);
    ultimate_projectiles_hit(mate, first);
    ultimate_projectiles_hit(&pl_work[2], first);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == 400.0f);

    /* the grenade, Tyrant's rocket and another fighter's shell cannot earn it, even stamped */
    other = shell(2, me, EF_ROCKET, 0);
    other->work3 = first->work3;
    ultimate_projectiles_hit(foe, other);
    other = shell(3, me, EF_ROCKET, 2);
    other->work3 = first->work3;
    ultimate_projectiles_hit(foe, other);
    other = shell(4, &pl_work[2], EF_ROCKET, 1);
    other->work3 = first->work3;
    ultimate_projectiles_hit(foe, other);
    other = shell(5, me, EF_PROTON, 1);
    other->work3 = first->work3;
    ultimate_projectiles_hit(foe, other);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == 400.0f);

    /* the first rocket's clean hit: later rockets move up to 6 units toward the centre of his body */
    ultimate_projectiles_hit(foe, first);
    high = centre(foe) + 100.0f;
    low = centre(foe) - 100.0f;
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = low;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, low + DOT_Y(6.0f)));
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = centre(foe) + 5.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, centre(foe)));            /* closer than 6: onto the centre, no further */
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = centre(foe);
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == centre(foe));
    foe->scale.y = 2.0f;                                    /* the body's own height counts */
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = centre(foe) + 100.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, centre(foe) + 100.0f - DOT_Y(6.0f)));
    foe->scale.y = 1.0f;

    /* only type 1 rockets are moved; a grenade or Tyrant's rocket keeps its height and is not stamped */
    other = shell(2, me, EF_ROCKET, 0);
    other->pos.y = high;
    ultimate_projectiles_rocket(other);
    CHECK(other->pos.y == high && other->work3 == 0);
    other = shell(3, me, EF_ROCKET, 2);
    other->pos.y = high;
    ultimate_projectiles_rocket(other);
    CHECK(other->pos.y == high && other->work3 == 0);

    /* the explosion is the same shell, a later hit on the same chain changes nothing */
    first->atck_no = 65;
    ultimate_projectiles_hit(foe, first);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));

    /* a partner's hit later does not take the correction over */
    ultimate_projectiles_hit(mate, first);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));

    /* he regains control: it stops, a stamped rocket from this activation earns it again in a new chain */
    sequence[1] = 8;
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == high);
    ultimate_projectiles_hit(foe, first);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));

    /* the owner may be what the combat layer hands over: the victim says which shell hit him */
    sequence[1] = 9;
    foe->dm_hit_w = first;
    ultimate_projectiles_hit(foe, me);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));

    /* a new Rocket Launcher starts clean: the old one's rockets cannot earn it, new ones can */
    activation[0] = 2;
    ultimate_projectiles_begin_rocket(me);
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == high);
    ultimate_projectiles_hit(foe, first);
    foe->dm_hit_w = NULL;
    ultimate_projectiles_hit(foe, rocket);
    rocket = shell(6, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, high - DOT_Y(6.0f)));

    /* an interruption: Jill is in another action, nothing is moved or stamped */
    activation[0] = 3;
    rocket = shell(7, me, EF_ROCKET, 1);
    rocket->pos.y = high;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == high && rocket->work3 == 0);

    /* Original: nothing moves, nothing is stamped */
    setup(PL_JILL);
    active = 0;
    ultimate_projectiles_begin_rocket(&pl_work[0]);
    active = 1;
    first = shell(0, &pl_work[0], EF_ROCKET, 1);
    ultimate_projectiles_hit(&pl_work[1], first);
    active = 0;
    rocket = shell(1, &pl_work[0], EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == 400.0f && rocket->work3 == 0);
    return 0;
}

static int machine(void)
{
    static const int table[16] = { 20, 24, 16, 12, 4, 0, 8, -4, -16, -8, -32, -24, -36, -40, -44, -48 };
    PLAYER_WORK *me = setup(PL_WAR_MACHINE), *foe = &pl_work[1], *shot, *head, *old;
    int low = 1000, high = -1000;

    ultimate_projectiles_begin_proton(me);
    shot = shell(0, me, EF_PROTON, 1);
    for (int i = 0; i < 16; ++i) CHECK(ultimate_projectiles_proton(shot, table[i]) == table[i]);
    CHECK(shot->work3 != 0);

    /* the cannon's head, a cannon shot of someone else's, a partner's hit and the same side earn nothing */
    head = shell(1, me, EF_PROTON, 0);
    head->work3 = shot->work3;
    ultimate_projectiles_hit(foe, head);
    old = shell(2, &pl_work[2], EF_PROTON, 1);
    old->work3 = shot->work3;
    ultimate_projectiles_hit(foe, old);
    ultimate_projectiles_hit(&pl_work[3], shot);
    ultimate_projectiles_hit(&pl_work[2], shot);
    ultimate_projectiles_hit(foe, me);
    CHECK(ultimate_projectiles_proton(shot, -48) == -48);

    ultimate_projectiles_hit(foe, shot);
    for (int i = 0; i < 16; ++i) {
        int y = ultimate_projectiles_proton(shot, table[i]);
        CHECK(y == -12 + 3 * (table[i] + 12) / 4);
        CHECK((table[i] + 12) % 4 == 0);                    /* exact: no rounding to argue about */
        if (y < low) low = y;
        if (y > high) high = y;
    }
    CHECK(low == -39 && high == 15);
    CHECK(ultimate_projectiles_proton(shot, -48) == -39 && ultimate_projectiles_proton(shot, 24) == 15);
    CHECK(ultimate_projectiles_proton(shot, 0) == -3 && ultimate_projectiles_proton(shot, -12) == -12);
    CHECK(ultimate_projectiles_proton(shot, table[5]) == ultimate_projectiles_proton(shot, table[5]));

    /* a hit by an old shot in a new volley earns nothing; the new volley's own shots do */
    old = shell(3, me, EF_PROTON, 1);
    ultimate_projectiles_proton(old, 0);
    sequence[1] = 8;
    CHECK(ultimate_projectiles_proton(shot, -48) == -48);   /* he regained control */
    ultimate_projectiles_hit(foe, old);
    CHECK(ultimate_projectiles_proton(shot, -48) == -39);
    activation[0] = 2;
    ultimate_projectiles_begin_proton(me);
    ultimate_projectiles_hit(foe, old);
    ultimate_projectiles_hit(foe, shot);
    CHECK(ultimate_projectiles_proton(shell(4, me, EF_PROTON, 1), -48) == -48);
    shot = shell(5, me, EF_PROTON, 1);
    ultimate_projectiles_proton(shot, 0);
    ultimate_projectiles_hit(foe, shot);
    CHECK(ultimate_projectiles_proton(shell(6, me, EF_PROTON, 1), -48) == -39);
    activation[0] = 3;                                      /* the move ended */
    CHECK(ultimate_projectiles_proton(shell(7, me, EF_PROTON, 1), -48) == -48);

    setup(PL_WAR_MACHINE);
    active = 0;
    CHECK(ultimate_projectiles_proton(shell(0, &pl_work[0], EF_PROTON, 1), -48) == -48);
    CHECK(shells[0].work3 == 0);
    return 0;
}

static int bee(void)
{
    PLAYER_WORK *me = setup(PL_CAMMY), *foe = &pl_work[1];

    ultimate_projectiles_begin_bee(me);
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);

    ultimate_projectiles_hit(&pl_work[3], me);              /* a partner's hit */
    ultimate_projectiles_hit(&pl_work[2], me);              /* the same side */
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);

    /* the first clean hit: every draw becomes 0 (the caller still draws) */
    ultimate_projectiles_hit(foe, me);
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == 0);
    ultimate_projectiles_hit(foe, me);                      /* the later hits keep it */
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == 0);

    /* The same slot is no longer a legal target after leaving play or a KO. */
    foe->team_no = 1;
    CHECK(ultimate_projectiles_bee(me, 2) == 2);
    foe->team_no = 0;
    foe->ko_flag = 1;
    CHECK(ultimate_projectiles_bee(me, 2) == 2);
    foe->ko_flag = 0;
    foe->vital_new = 0;
    CHECK(ultimate_projectiles_bee(me, 2) == 2);
    foe->vital_new = 144;

    /* against that victim only */
    me->target_w = &pl_work[3];
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);
    me->target_w = foe;
    CHECK(ultimate_projectiles_bee(me, 2) == 0);

    /* in that sequence only */
    sequence[1] = 8;
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);
    ultimate_projectiles_hit(foe, me);
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == 0);

    /* in that activation only */
    activation[0] = 2;
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);
    ultimate_projectiles_hit(foe, me);
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);
    ultimate_projectiles_begin_bee(me);
    for (int v = -1; v <= 2; ++v) CHECK(ultimate_projectiles_bee(me, v) == v);

    /* another fighter's record is not Cammy's */
    setup(PL_RYU);
    ultimate_projectiles_begin_bee(&pl_work[0]);
    ultimate_projectiles_hit(&pl_work[1], &pl_work[0]);
    CHECK(ultimate_projectiles_bee(&pl_work[0], 1) == 1);

    setup(PL_CAMMY);
    ultimate_projectiles_begin_bee(&pl_work[0]);
    ultimate_projectiles_hit(&pl_work[1], &pl_work[0]);
    active = 0;
    CHECK(ultimate_projectiles_bee(&pl_work[0], 2) == 2);
    return 0;
}

static int dive(void)
{
    PLAYER_WORK *me = setup(PL_COLOSSUS), *foe = &pl_work[1];

    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));
    me->pl_stance = STANCE_STAND;
    me->atck_no = pl32_at_dive;
    ultimate_projectiles_begin_dive(me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));       /* whiffed so far */

    ultimate_projectiles_hit(&pl_work[3], me);
    ultimate_projectiles_hit(&pl_work[2], me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));       /* a partner, the same side */

    ultimate_projectiles_hit(foe, me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(144.0f));
    sequence[1] = 8;
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));       /* he regained control */
    sequence[1] = 7;
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(144.0f));
    activation[0] = 2;
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));       /* the next move */
    activation[0] = 1;

    /* the drop is not "on the way up" */
    me->atck_no = pl32_at_dive_2;
    setup(PL_COLOSSUS);
    me = &pl_work[0];
    me->pl_stance = STANCE_STAND;
    me->atck_no = pl32_at_dive;
    ultimate_projectiles_begin_dive(me);
    me->atck_no = pl32_at_dive_2;
    ultimate_projectiles_hit(&pl_work[1], me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));

    /* begun in the air: Original's height, hit or not */
    setup(PL_COLOSSUS);
    me = &pl_work[0];
    me->pl_stance = STANCE_AIR;
    me->atck_no = pl32_at_dive;
    ultimate_projectiles_begin_dive(me);
    ultimate_projectiles_hit(&pl_work[1], me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));

    /* a second dive begins clean */
    setup(PL_COLOSSUS);
    me = &pl_work[0];
    me->pl_stance = STANCE_STAND;
    me->atck_no = pl32_at_dive;
    ultimate_projectiles_begin_dive(me);
    ultimate_projectiles_hit(&pl_work[1], me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(144.0f));
    activation[0] = 2;
    ultimate_projectiles_begin_dive(me);
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));

    /* Original, and another fighter */
    active = 0;
    CHECK(ultimate_projectiles_dive_height(me) == DOT_Y(192.0f));
    setup(PL_KEN);
    pl_work[0].atck_no = pl32_at_dive;
    ultimate_projectiles_begin_dive(&pl_work[0]);
    ultimate_projectiles_hit(&pl_work[1], &pl_work[0]);
    CHECK(ultimate_projectiles_dive_height(&pl_work[0]) == DOT_Y(192.0f));
    return 0;
}

static UltimateSwordGap gap_of(float push, float y_after)
{
    UltimateSwordGap gap = { push, 5.0f, 2.0f, y_after };
    return gap;
}

static int sword(void)
{
    PLAYER_WORK *me = setup(PL_CAPTAIN_COMMANDO), *foe = &pl_work[1], *mate = &pl_work[3];
    PLAYER_WORK *head, *link, *stray;
    const Float cap = DOT_Y(4.0f);
    UltimateSwordGap gap = gap_of(6.0f, -1.0f);
    Float total, relief;

    unsigned serial = ultimate_projectiles_begin_sword(me);
    head = shell(0, me, EF_SWORD, 0);
    link = shell(1, me, EF_SWORD, 1);
    head->work3 = link->work3 = serial;

    /* nothing is owed before a confirmed hit, nor for hits that are not his on the point fighter */
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    stray = shell(2, &pl_work[2], EF_SWORD, 1);
    ultimate_projectiles_hit(foe, stray);
    ultimate_projectiles_hit(mate, link);
    ultimate_projectiles_hit(&pl_work[2], link);
    ultimate_projectiles_hit(foe, shell(3, me, EF_ROCKET, 1));
    ultimate_projectiles_hit(foe, me);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);

    /* the head's hit confirms it as a link's does; the push is eased just enough to keep the next segment */
    ultimate_projectiles_hit(foe, head);
    relief = ultimate_projectiles_sword_relief(foe, link, &gap);
    CHECK(near_to(relief, 1.05f));
    total = relief;

    /* one confirmed hit gives back 4 units in all, over as many frames as it needs */
    gap = gap_of(9.0f, -4.0f);
    relief = ultimate_projectiles_sword_relief(foe, link, &gap);
    CHECK(near_to(relief, 4.05f));
    total += relief;
    gap = gap_of(9.0f, -3.5f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* 3.55 is more than is left */
    gap = gap_of(9.0f, -3.4f);
    relief = ultimate_projectiles_sword_relief(foe, link, &gap);
    CHECK(near_to(relief, 3.45f));
    total += relief;
    gap = gap_of(9.0f, -0.1f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    CHECK(total <= cap);

    /* the next confirmed hit gives 4 units again */
    ultimate_projectiles_hit(foe, link);
    gap = gap_of(6.0f, -1.0f);
    CHECK(near_to(ultimate_projectiles_sword_relief(foe, link, &gap), 1.05f));

    /* never more than 4 units, never more than the push moved him, and only if it would separate */
    ultimate_projectiles_hit(foe, link);
    gap = gap_of(20.0f, -8.6f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* not enough: the route drops */
    gap = gap_of(1.0f, -2.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* the push gave less */
    gap = gap_of(6.0f, 0.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* still touching the next one */
    gap = gap_of(6.0f, 3.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    gap = gap_of(0.0f, -1.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* the floor held him */
    gap = gap_of(-1.0f, -1.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    gap = gap_of(6.0f, -1.0f);
    gap.x_reach = -0.1f;
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* out of its reach across */
    gap.x_reach = 5.0f;
    gap.y_before = -0.1f;
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);      /* the push did not separate him */
    gap.y_before = 2.0f;
    CHECK(near_to(ultimate_projectiles_sword_relief(foe, link, &gap), 1.05f));

    /* the victim, the segment and the activation must be the ones that earned it */
    ultimate_projectiles_hit(foe, link);
    gap = gap_of(6.0f, -1.0f);
    CHECK(ultimate_projectiles_sword_relief(mate, link, &gap) == 0.0f);
    CHECK(ultimate_projectiles_sword_relief(&pl_work[5], link, &gap) == 0.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, stray, &gap) == 0.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, me, &gap) == 0.0f);
    link->ef_no = 0x3804;
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    link->ef_no = EF_SWORD;
    CHECK(ultimate_projectiles_sword_relief(NULL, link, &gap) == 0.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, NULL, &gap) == 0.0f);
    CHECK(ultimate_projectiles_sword_relief(foe, link, NULL) == 0.0f);
    sequence[1] = 8;                                                        /* he regained control */
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    ultimate_projectiles_hit(foe, link);
    CHECK(near_to(ultimate_projectiles_sword_relief(foe, link, &gap), 1.05f));
    activation[0] = 2;                                                      /* another move */
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    ultimate_projectiles_hit(foe, link);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    serial = ultimate_projectiles_begin_sword(me);
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    ultimate_projectiles_hit(foe, link);  /* delayed contact from an older sword */
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    link->work3 = serial;
    CHECK(ultimate_projectiles_sword_relief(foe, link, &gap) == 0.0f);
    ultimate_projectiles_hit(foe, link);
    CHECK(ultimate_projectiles_sword_relief(foe, head, &gap) == 0.0f);
    CHECK(near_to(ultimate_projectiles_sword_relief(foe, link, &gap), 1.05f));

    /* Original */
    setup(PL_CAPTAIN_COMMANDO);
    serial = ultimate_projectiles_begin_sword(&pl_work[0]);
    link = shell(1, &pl_work[0], EF_SWORD, 1);
    link->work3 = serial;
    ultimate_projectiles_hit(&pl_work[1], link);
    gap = gap_of(6.0f, -1.0f);
    active = 0;
    CHECK(ultimate_projectiles_sword_relief(&pl_work[1], link, &gap) == 0.0f);
    return 0;
}

/* A fighter that is not the move's own begins nothing; two owners keep their own records. */
static int owners(void)
{
    PLAYER_WORK *a = setup(PL_JILL), *b = &pl_work[1], *rocket, *other;

    ultimate_projectiles_begin_proton(a);                  /* not War Machine */
    ultimate_projectiles_begin_bee(a);
    ultimate_projectiles_begin_dive(a);
    ultimate_projectiles_begin_sword(a);
    ultimate_projectiles_begin_rocket(&shells[0]);         /* not a fighter */
    rocket = shell(1, a, EF_ROCKET, 1);
    ultimate_projectiles_hit(b, rocket);
    rocket = shell(2, a, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == 400.0f && rocket->work3 == 0);

    /* both sides play Jill: each one's rockets earn only her own correction */
    b->pl_type = PL_JILL;
    b->target_w = a;
    pl_work[0].pos.y = 50.0f;
    pl_work[0].size_top = 80;
    activation[1] = 5;
    sequence[0] = 3;
    ultimate_projectiles_begin_rocket(a);
    ultimate_projectiles_begin_rocket(b);
    rocket = shell(1, a, EF_ROCKET, 1);
    ultimate_projectiles_rocket(rocket);
    other = shell(2, b, EF_ROCKET, 1);
    ultimate_projectiles_rocket(other);
    CHECK(rocket->work3 != 0 && other->work3 != 0 && rocket->work3 != other->work3);
    ultimate_projectiles_hit(b, rocket);                   /* Jill 0's rocket on him: earns hers alone */
    {
        PLAYER_WORK *mine = shell(3, a, EF_ROCKET, 1), *hers = shell(4, b, EF_ROCKET, 1);
        mine->pos.y = 400.0f;
        hers->pos.y = 400.0f;
        ultimate_projectiles_rocket(mine);
        ultimate_projectiles_rocket(hers);
        CHECK(near_to(mine->pos.y, 400.0f - DOT_Y(6.0f)));
        CHECK(hers->pos.y == 400.0f);
        ultimate_projectiles_hit(a, other);                /* his rocket on her: now his too */
        hers = shell(4, b, EF_ROCKET, 1);
        hers->pos.y = 400.0f;
        ultimate_projectiles_rocket(hers);
        CHECK(near_to(hers->pos.y, 400.0f - DOT_Y(6.0f)));
    }
    return 0;
}

static const void *saved;
static size_t saved_size;
static int blocks;

static void locate(void *p, size_t n, const char *name)
{
    if (!strcmp(name, "ultimate_projectiles")) {
        saved = p;
        saved_size = n;
        ++blocks;
    }
}

/* Rollback saves the record whole and puts it back; a reset clears it. */
static int rollback(void)
{
    PLAYER_WORK *me = setup(PL_JILL), *foe = &pl_work[1], *rocket;
    unsigned char copy[512], zero[512] = { 0 };

    ultimate_projectiles_state(locate);
    CHECK(blocks == 1 && saved_size > 0 && saved_size <= sizeof copy);
    ultimate_projectiles_begin_rocket(me);
    rocket = shell(0, me, EF_ROCKET, 1);
    ultimate_projectiles_rocket(rocket);
    memcpy(copy, saved, saved_size);                       /* before the clean hit */
    ultimate_projectiles_hit(foe, rocket);
    CHECK(memcmp(copy, saved, saved_size) != 0);
    memcpy(copy, saved, saved_size);                       /* after it */
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, 400.0f - DOT_Y(6.0f)));

    ultimate_projectiles_reset();
    CHECK(!memcmp(saved, zero, saved_size));
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(rocket->pos.y == 400.0f && rocket->work3 == 0);

    memcpy((void *)saved, copy, saved_size);               /* rolled back to after the hit */
    rocket = shell(1, me, EF_ROCKET, 1);
    rocket->pos.y = 400.0f;
    ultimate_projectiles_rocket(rocket);
    CHECK(near_to(rocket->pos.y, 400.0f - DOT_Y(6.0f)));
    return 0;
}

int main(void)
{
    if (jill() || machine() || bee() || dive() || sword() || owners() || rollback()) return 1;
    puts("ultimate projectiles ok");
    return 0;
}
