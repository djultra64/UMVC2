/* Training's hit boxes over the picture: blue what can be struck, turquoise what pushes, red what
   strikes, and a white cross at each fighter's origin. A red outline alone is an attack that has
   already struck. */
#include <math.h>
#include <string.h>

#include "training_boxes.h"

enum { BOXES = 1280, THROWS = 64, HIDDEN = 384, ORIGINS = 6, SHOTS = 188, WIDEST = 4096 };

typedef struct { float x, y, w, h; int kind; const void *owner; } Box;
typedef struct { int left, top, right, bottom, kind; } Area;

static struct {
    int on;
    int read;       /* a step has been read since the last view */
    int shown;      /* there is a frame to draw over */
    int boxes, throws, hidden, origins, shots;
    Box box[BOXES], throw[THROWS];
    Box hid[HIDDEN];    /* the attacks of a step that was not shown */
    float origin[ORIGINS][2];
    const void *shot[SHOTS];
    float view[3][3];
} state;

void host_training_boxes_enable(int on) {
    if (!on) memset(&state, 0, sizeof state);
    state.on = on != 0;
}

int host_training_boxes_on(void) { return state.on; }

void host_training_boxes_begin(int moved) {
    /* the turbo runs two steps in some frames, and only the second is shown */
    for (int i = 0; state.read && i < state.boxes && state.hidden < HIDDEN; i++)
        if (state.box[i].kind == TRAINING_BOX_ATTACK) state.hid[state.hidden++] = state.box[i];
    memcpy(state.box, state.throw, (size_t)state.throws * sizeof *state.box);
    state.boxes = state.throws;
    state.throws = state.origins = 0;
    if (moved) state.shots = 0;
    state.read = 1;
}

void host_training_boxes_add(int kind, const void *owner, float x, float y, float w, float h) {
    Box box = { x, y, w, h, kind, owner };
    if (kind == TRAINING_BOX_THROW || kind == TRAINING_BOX_HELD) {
        box.kind = kind == TRAINING_BOX_THROW ? TRAINING_BOX_ATTACK : TRAINING_BOX_BODY;
        if (state.throws < THROWS) state.throw[state.throws++] = box;
    } else if (state.boxes < BOXES) {
        state.box[state.boxes++] = box;
    }
}

void host_training_boxes_origin(float x, float y) {
    if (state.origins >= ORIGINS) return;
    state.origin[state.origins][0] = x;
    state.origin[state.origins++][1] = y;
}

void host_training_boxes_keep(const void *shot) {
    if (state.shots < SHOTS) state.shot[state.shots++] = shot;
}

int host_training_boxes_kept(const void *shot) {
    for (int i = 0; i < state.shots; i++)
        if (state.shot[i] == shot) return 1;
    return 0;
}

/* An attack that could strike only in the hidden step is shown all the same, and one that struck there is
   shown striking. */
static void hidden_attacks(void) {
    int seen = state.boxes;
    for (int i = 0; i < state.hidden; i++) {
        const Box *hid = &state.hid[i];
        int again = 0;
        for (int j = 0; j < seen; j++)
            again |= state.box[j].kind == TRAINING_BOX_ATTACK && state.box[j].owner == hid->owner;
        if (again || state.boxes >= BOXES) continue;
        for (int j = 0; j < seen; j++)
            if (state.box[j].kind == TRAINING_BOX_SPENT && state.box[j].owner == hid->owner)
                state.box[j--] = state.box[--seen], state.box[seen] = state.box[--state.boxes];
        state.box[state.boxes++] = *hid;
    }
    state.hidden = 0;
}

/* A fight drawn with no step since the last time, and not paused, is another one's start: nothing is
   known of it yet. */
void host_training_boxes_view(const float view[3][3], int held) {
    if (!state.read && !held) state.boxes = state.throws = state.origins = state.shots = 0;
    hidden_attacks();
    memcpy(state.view, view, sizeof state.view);
    state.read = 0;
    state.shown = 1;
}

/* ---- drawing ---- */

/* What covers a pixel, in the order it is painted: every fill, then every edge, so that a box over
   another never hides its outline. Boxes of a kind that overlap fill once, and the sprites stay visible
   under a beam's many. */
enum { FILL_BODY = 1, FILL_PUSH = 2, FILL_ATTACK = 4, EDGE_BODY = 8, EDGE_PUSH = 16, EDGE_SPENT = 32,
       EDGE_ATTACK = 64, CROSS = 128 };
static const uint32_t ink[8] = { 0x407878FF, 0x401EF0DC, 0x58FF2020, 0xE67878FF, 0xF01EDCC3, 0xB0FF5050,
                                 0xFFFF4040, 0xFFFFFFFF };
static const uint8_t fill_of[] = { FILL_BODY, FILL_PUSH, FILL_ATTACK, 0 };
static const uint8_t edge_of[] = { EDGE_BODY, EDGE_PUSH, EDGE_ATTACK, EDGE_SPENT };

static uint32_t over(uint32_t top, uint32_t under) {    /* straight alpha */
    uint32_t a = top >> 24, b = (under >> 24) * (255 - a), all = a * 255 + b, out;
    if (!all) return 0;
    out = (all + 127) / 255 << 24;
    for (int shift = 0; shift < 24; shift += 8)
        out |= ((top >> shift & 255) * a * 255 + (under >> shift & 255) * b + all / 2) / all << shift;
    return out;
}

static void place(float x, float y, float scale, float left, float *px, float *py) {
    const float (*v)[3] = (const float (*)[3])state.view;
    float w = v[2][0] * x + v[2][1] * y + v[2][2];
    *px = ((v[0][0] * x + v[0][1] * y + v[0][2]) / w + left) * scale;
    *py = (v[1][0] * x + v[1][1] * y + v[1][2]) / w * scale;
}

static int pixel(float at, int size) {      /* far outside is all the same */
    return at < -8.0f ? -8 : at > (float)size + 8.0f ? size + 8 : (int)floorf(at + 0.5f);
}

static void span(uint8_t *line, int w, int from, int to, int bit) {
    from = from < 0 ? 0 : from;
    to = to > w ? w : to;
    for (; from < to; from++) line[from] |= (uint8_t)bit;
}

void host_training_boxes(uint32_t *pixels, int w, int h) {
    static uint32_t paint[256];
    static uint8_t line[WIDEST];
    static Area area[BOXES];
    int cross[ORIGINS][2];
    float scale = (float)h / 480.0f, left = ((float)w / scale - 640.0f) / 2.0f;
    int thick = scale < 1.5f ? 1 : (int)(scale + 0.5f), arm = 4 * thick, top = h, bottom = 0;
    if (!state.on || !state.shown || w > WIDEST) return;
    state.shown = 0;
    if (!paint[1])
        for (int i = 1; i < 256; i++)
            for (int k = 0; k < 8; k++)
                if (i >> k & 1) paint[i] = over(ink[k], paint[i]);
    for (int i = 0; i < state.boxes; i++) {
        const Box *b = &state.box[i];
        float x0, y0, x1, y1;
        place(b->x - b->w, b->y + b->h, scale, left, &x0, &y0);
        place(b->x + b->w, b->y - b->h, scale, left, &x1, &y1);
        area[i] = (Area){ pixel(x0, w), pixel(y0, h), pixel(x1, w), pixel(y1, h), b->kind };
        if (area[i].right <= area[i].left) area[i].right = area[i].left + thick;    /* a point still strikes */
        if (area[i].bottom <= area[i].top) area[i].bottom = area[i].top + thick;
        top = area[i].top < top ? area[i].top : top;
        bottom = area[i].bottom > bottom ? area[i].bottom : bottom;
    }
    for (int i = 0; i < state.origins; i++) {
        float x, y;
        place(state.origin[i][0], state.origin[i][1], scale, left, &x, &y);
        cross[i][0] = pixel(x, w) - thick / 2, cross[i][1] = pixel(y, h) - thick / 2;
        top = cross[i][1] - arm < top ? cross[i][1] - arm : top;
        bottom = cross[i][1] + arm + thick > bottom ? cross[i][1] + arm + thick : bottom;
    }
    for (int y = top < 0 ? 0 : top; y < bottom && y < h; y++) {
        uint32_t *row = pixels + (size_t)y * (size_t)w;
        memset(line, 0, (size_t)w);
        for (int i = 0; i < state.boxes; i++) {
            const Area *a = &area[i];
            int edge = edge_of[a->kind];
            if (y < a->top || y >= a->bottom) continue;
            if (y < a->top + thick || y >= a->bottom - thick) {
                span(line, w, a->left, a->right, edge);
            } else {
                span(line, w, a->left, a->left + thick, edge);
                span(line, w, a->left + thick, a->right - thick, fill_of[a->kind]);
                span(line, w, a->right - thick, a->right, edge);
            }
        }
        for (int i = 0; i < state.origins; i++) {
            int x = cross[i][0], from = y - cross[i][1];
            if (from >= 0 && from < thick) span(line, w, x - arm, x + arm + thick, CROSS);
            else if (from >= -arm && from < arm + thick) span(line, w, x, x + thick, CROSS);
        }
        for (int x = 0; x < w; x++)
            if (line[x]) row[x] = over(paint[line[x]], row[x]);
    }
}
