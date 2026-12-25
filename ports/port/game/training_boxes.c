/* The boxes the hit check compares, for Training's display. Only reads the game: whatever has to last
   is kept on the screen's side, so the saved state is the same with the display on or off. */
#include "player.h"
#include "dm.h"
#include "training_boxes.h"
#include "ultimate_combat.h"
#include "ultimate_routes.h"

/* as hit_box_ck and box_ck place it */
static void add(const PLAYER_WORK *w, const HIT_BOX *box, int kind) {
    float x = box->x * w->scale.x * 1.6666666f;
    host_training_boxes_add(kind, w, w->pos.x + (w->disp_dir ? -x : x),
                            w->pos.y - box->y * w->scale.y * 2.142857f, box->w * w->scale.x * 1.6666666f,
                            box->h * w->scale.y * 2.142857f);
}

static void body(const PLAYER_WORK *w, int no) {
    const HIT_BOX *box = &w->hit_box_tbl[no & BOX_MASK];
    /* a box with no size is never struck */
    if (no & BOX_MASK && box->w && box->h) add(w, box, TRAINING_BOX_BODY);
}

/* Ultimate changes some boxes by the fighter they meet: one for each that differs */
static void attack(const PLAYER_WORK *w, int no, int kind) {
    const HIT_BOX *box = &w->hit_box_tbl[no & BOX_MASK];
    HIT_BOX seen[3], now;
    int count = 0;
    if (!(no & BOX_MASK)) return;
    if (!ultimate_active() || w->chain_no != CHAIN_PL) {
        add(w, box, kind);
        return;
    }
    for (int i = 0; i < 3; i++) {
        const PLAYER_WORK *victim = vs_sys_work.team_w[w->pl_no ^ 1][i];
        int same = 0;
        if (!victim->be_flag) continue;
        now = *box;
        ultimate_box(w, victim, no & BOX_MASK, &now);
        for (int j = 0; j < count; j++)
            same |= seen[j].x == now.x && seen[j].y == now.y && seen[j].w == now.w && seen[j].h == now.h;
        if (!same) {
            seen[count++] = now;
            add(w, &now, kind);
        }
    }
    if (!count) add(w, box, kind);
}

static void work_boxes(const PLAYER_WORK *w) {
    const FRAME_BOX *f = w->frame_box;
    if (!f || !w->hit_box_tbl) return;
    if (w->dm_flag && !(w->chain_no == CHAIN_PL && ultimate_routes_protected(w))) {
        body(w, f->body_box0);
        body(w, f->body_box1);
        body(w, f->body_box2);
        body(w, f->body_box3);
    }
    if (w->atck_flag) {
        int kind = w->hit_flag ? TRAINING_BOX_SPENT : TRAINING_BOX_ATTACK;
        attack(w, f->atck_box, kind);
        if (f->atck_box2 > 0) attack(w, f->atck_box2, kind);    /* negative: a throw's */
    }
}

/* As pl_push places it: by the way the fighter faces, not the way he is drawn; as wide at any scale; and
   the second side's height is scaled along with the box. */
static void push(const PLAYER_WORK *w) {
    const HIT_BOX *box;
    float x, y;
    if (!w->hit_box_tbl || w->routine_1 == PL_CATCH || w->push_ng_timer) return;
    box = w->hit_box_tbl + w->pl_stance + PUSH_BOX;
    if (box->w <= 0 || box->h <= 0) return;
    x = box->x * w->scale.x * 1.6666666f;
    y = w->pl_no ? (DOT_Y(box->y) + w->pos.y) * w->scale.y : box->y * w->scale.y * 2.142857f + w->pos.y;
    host_training_boxes_add(TRAINING_BOX_PUSH, w, w->pos.x + (w->pl_dir ? -x : x), y, DOT_X(box->w),
                            box->h * w->scale.y * 2.142857f);
}

void training_boxes_step(void) {
    static const Uint8 chains[] = { CHAIN_SHL, CHAIN_SHL_ST, CHAIN_PLS, CHAIN_PLS_ST };
    const PLAYER_WORK *w;
    int still;
    if (!host_training_boxes_on()) return;
    /* A shot enters the check as it moves. While a hyper combo stops the game, or on a slowed step, those
       of the last step stay where they were: they are found again in their lists, as they may have gone. */
    still = vs_sys_work.game_stop || vs_sys_work.slow_bit & 1 << vs_sys_work.slow_step;
    host_training_boxes_begin(!still);
    for (int i = 0; i < 6; i++) {
        w = &pl_work[i];
        if (!w->be_flag) continue;
        push(w);
        host_training_boxes_origin(w->pos.x, w->pos.y);
        if (vs_sys_work.game_stop) work_boxes(w);
    }
    if (still)
        for (int i = 0; i < 4; i++)
            for (w = Work_chain_top[chains[i]]; w; w = w->work_next)
                if (host_training_boxes_kept(w)) work_boxes(w);
    for (int side = 0; side < 2; side++)
        for (int i = 0; i < hit_work_cnt[side]; i++) {
            w = hit_work_w[side][i];
            if (w->chain_no != CHAIN_PL) {
                if (host_training_boxes_kept(w)) continue;
                host_training_boxes_keep(w);
            }
            work_boxes(w);
        }
}

/* These contacts are checked explicitly by the move, outside the normal hit list. */
void training_boxes_check(const PLAYER_WORK *w, int no, int kind) {
    if (!host_training_boxes_on() || !w || !w->hit_box_tbl || !(no & BOX_MASK)) return;
    const HIT_BOX *box = &w->hit_box_tbl[no & BOX_MASK];
    if (box->w && box->h) add(w, box, kind);
}

/* The computer looks for a throw on every step before it decides on one, so it isn't shown for it. */
void training_boxes_throw(const PLAYER_WORK *w, int no) {
    if (!host_training_boxes_on() || w->cpu_flag || w->catch_atck_ng_timer || !(no & BOX_MASK)) return;
    add(w, &w->hit_box_tbl[no & BOX_MASK], TRAINING_BOX_THROW);
}

void training_boxes_throw_box(const PLAYER_WORK *w, const HIT_BOX *box) {
    if (!host_training_boxes_on() || w->cpu_flag || w->catch_atck_ng_timer) return;
    add(w, box, TRAINING_BOX_THROW);
}

/* scr_matrix_set and nlScreenPoint for the plane the fighters stand on, without touching nl's matrices */
void training_boxes_view(void) {
    const VEC3 *eye = &scr_work.eye[0], *to = &scr_work.target[0];
    float view[3][3], focal, across, down;
    VEC3 front, side, up;
    if (!host_training_boxes_on()) return;
    front.x = eye->x - to->x, front.y = eye->y - to->y, front.z = eye->z - to->z;
    nlUnitVector(&front);
    side.x = front.z, side.y = 0.0f, side.z = -front.x;
    nlUnitVector(&side);
    up.x = front.y * side.z - front.z * side.y;
    up.y = front.z * side.x - front.x * side.z;
    up.z = front.x * side.y - front.y * side.x;
    focal = 1.0f / nlTan(DEG_ANG(scr_work.fov_x) >> 1);
    across = 320.0f * focal;
    down = -240.0f * 1.3333334f * focal;
    view[2][0] = -front.x, view[2][1] = -front.y;
    view[2][2] = eye->x * front.x + eye->y * front.y + eye->z * front.z;
    view[0][0] = across * side.x, view[0][1] = across * side.y;
    view[0][2] = -across * (eye->x * side.x + eye->y * side.y + eye->z * side.z);
    view[1][0] = down * up.x, view[1][1] = down * up.y;
    view[1][2] = -down * (eye->x * up.x + eye->y * up.y + eye->z * up.z);
    for (int i = 0; i < 3; i++) {
        view[0][i] += 320.0f * view[2][i];
        view[1][i] += 240.0f * (1.0f - scr_work.shift_y) * view[2][i];
    }
    host_training_boxes_view(view, pause_work.pause_flag);
}
