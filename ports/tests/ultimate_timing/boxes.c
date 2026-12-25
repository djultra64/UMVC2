/* Sweep the actual collision function with retail PLxx_DAT boxes. The
   fighter poses are placed at the contact boundary, independently of the
   movement required to reach those positions in a match. */
#include <stdio.h>
#include <stdlib.h>
#include "timing.h"
#include "hit.c"
#include "pl00_def.h"
#include "pl03_def.h"
#include "pl16_def.h"

enum { FORWARD, DOWNWARD, BOTH_VERTICAL };
typedef struct {
    int id, attack, pose, box, direction, extension;
} Change;

static const Change changes[] = {
    {PL_BB_HOOD, ATCK_CROUCH_LP, 31, 26, FORWARD, 4},
    {PL_ROLL, ATCK_CROUCH_LP, 26, 26, FORWARD, 6},
    {PL_CHARLIE, 0x35, 70, 92, DOWNWARD, 12},
    {PL_MARROW, pl16_at_spine, 63, 85, FORWARD, 4},
    {PL_KEN, ATCK_CROUCH_HP, 47, 20, FORWARD, 6},
    {PL_RYU, pl00_at_shin_shouryu, 69, 58, FORWARD, 6},
    {PL_MORRIGAN, pl03_at_illusion, 59, 73, BOTH_VERTICAL, 4}
};

static PLAYER_WORK *attacker(const PlayerData *data, const Change *c, int side, int trial)
{
    PLAYER_WORK *p = timing_fighter(data, trial ? RULE_ULTIMATE : RULE_ORIGINAL, side, c->id);
    PLAYER_WORK *v = p->target_w;
    p->scale.x = p->scale.y = v->scale.x = v->scale.y = 1.0f;
    p->disp_dir = !side;
    v->disp_dir = side;
    if (c->id == PL_KEN || c->id == PL_RYU || c->id == PL_MORRIGAN) {
        if (c->id == PL_KEN) act_st_set(p, N_DASH);
        act_st_set(p, N_NML_ATCK);
        p->pl_stance = c->id == PL_MORRIGAN ? STANCE_AIR : STANCE_CROUCH;
        p->nml_level = c->id == PL_MORRIGAN;
        p->atck_no = c->id == PL_MORRIGAN ? ATCK_JUMP_MP : ATCK_CROUCH_LK;
        if (trial) {
            ultimate_startup(p, 8);
            ultimate_contact(v, p);
            if (trial == 2) {
                v->routine_1 = PL_DAMAGE;
                ultimate_hit(v, p);
            }
        }
        act_st_set(p, c->id == PL_KEN ? N_NML_ATCK : N_SUPER);
        if (c->id == PL_RYU) p->pl_sp_type = pl00_sp_shin_shouryu;
        if (c->id == PL_MORRIGAN) {
            p->char_no.b.grp = Char_Super;
            p->char_no.b.no = 7;
        }
    } else if (c->id == PL_CHARLIE || c->id == PL_MARROW) {
        p->team_no = 1;
        p->team_type = trial == 1 ? 3 : 8;
        p->pl_personal = 1;
    } else {
        p->act_st = N_NML_ATCK;
        p->pl_stance = STANCE_CROUCH;
    }
    p->atck_no = trial == 1 && (c->id == PL_BB_HOOD || c->id == PL_ROLL) ? ATCK_STAND_LP : c->attack;
    p->frame_box = p->frame_box_tbl + c->pose;
    CHECK((p->frame_box->atck_box & BOX_MASK) == c->box);
    return p;
}

/* Align centers on one axis. Sweep the other axis across each edge in
   half-dot increments, checking unchanged contacts and the new band. */
static int sweep(PLAYER_WORK *p, const Change *c, int trial, int body, float origin)
{
    PLAYER_WORK *v = p->target_w;
    HIT_BOX a = p->hit_box_tbl[c->box], b = v->hit_box_tbl[body];
    float facing = p->disp_dir ? 1.0f : -1.0f;
    float dx = (a.x + b.x) * facing;
    int vertical = c->direction != FORWARD;
    int radius = vertical ? a.h + b.h : a.w + b.w;
    int saved = 0;
    for (int edge = -1; edge <= 1; edge += 2) {
        int growth = (edge == 1 || c->direction == BOTH_VERTICAL) ? c->extension : 0;
        for (int i = -1; i <= 2 * c->extension + 1; i += 2) {
            float gap = edge * (radius + i * 0.5f);
            float len = 0.0f;
            p->pos.x = origin;
            v->pos.x = origin + DOT_X((vertical ? 0.0f : facing * gap) - dx);
            p->pos.y = 0.0f;
            v->pos.y = DOT_Y((float)b.y - a.y - (vertical ? gap : 0.0f));
            v->hit_box_no = 0;
            hit_box_ck(p, v, c->box, body, &len);
            int want = i < (trial == 2 ? 2 * growth : 0);
            if (!!v->hit_box_no != want) {
                fprintf(stderr, "fighter %02X vs %02X body %d edge %d step %d trial %d side %d\n",
                    c->id, v->pl_type, body, edge, i, trial, p->pl_no);
                CHECK(!!v->hit_box_no == want);
            }
            if (i > 0 && v->hit_box_no) ++saved;
        }
    }
    CHECK(!__builtin_memcmp(&a, p->hit_box_tbl + c->box, sizeof a));
    CHECK(!__builtin_memcmp(&b, v->hit_box_tbl + body, sizeof b));
    return saved;
}

void test_boxes(const char *disc)
{
    PlayerData roster[PL_SERVBOT + 1] = {0};
    const float origins[] = {-925, 0, 925};
    int pairs = 0, sweeps = 0, additions = 0;
    for (int id = 0; id <= PL_SERVBOT; ++id) {
        char name[24];
        if (id >= PL_ABYSS1 && id <= PL_ABYSS3) continue;
        snprintf(name, sizeof name, "PL%02X_DAT.BIN", id);
        roster[id] = timing_load(disc, name);
    }
    for (unsigned m = 0; m < sizeof changes / sizeof changes[0]; ++m) {
        const Change *c = &changes[m];
        for (int side = 0; side < 2; ++side) {
            for (int trial = 0; trial < 3; ++trial) {
                PLAYER_WORK *p = attacker(&roster[c->id], c, side, trial);
                PLAYER_WORK *v = p->target_w;
                for (int id = 0; id <= PL_SERVBOT; ++id) {
                    if (!roster[id].data) continue;
                    v->pl_type = id;
                    v->frame_box_tbl = timing_part(&roster[id], 6);
                    v->hit_box_tbl = timing_part(&roster[id], 7);
                    /* Enumerate every body box referenced by the fighter's pose
                       table. Some fighters have no body on the first poses. */
                    unsigned char seen[BOX_MASK + 1] = {0};
                    int poses = ((Uint8 *)v->hit_box_tbl - (Uint8 *)v->frame_box_tbl) / sizeof(FRAME_BOX);
                    int count = ((Uint8 *)timing_part(&roster[id], 8) - (Uint8 *)v->hit_box_tbl) / sizeof(HIT_BOX);
                    CHECK(poses > 0 && count > 0);
                    int changed = 0;
                    for (int pose = 0; pose < poses; ++pose) {
                        v->frame_box = v->frame_box_tbl + pose;
                        FRAME_BOX f = *v->frame_box;
                        const int boxes[] = {f.body_box0, f.body_box1, f.body_box2, f.body_box3};
                        for (int i = 0; i < 4; ++i) {
                            int box = boxes[i] & BOX_MASK;
                            CHECK(box < count);
                            if (!box || seen[box] || !v->hit_box_tbl[box].w || !v->hit_box_tbl[box].h) continue;
                            seen[box] = 1;
                            for (int o = 0; o < 3; ++o) {
                                changed += sweep(p, c, trial, box, origins[o]);
                                ++sweeps;
                            }
                        }
                    }
                    CHECK((changed > 0) == (trial == 2));
                    if (trial == 2) ++pairs;
                    additions += changed;
                }
            }
        }
    }
    CHECK(pairs == 7 * 56 * 2);
    for (int i = 0; i <= PL_SERVBOT; ++i) free(roster[i].data);
    printf("Native boxes: %d attack/target/facing combinations, %d sweeps, %d added contacts\n",
           pairs, sweeps, additions);
}
