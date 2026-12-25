/*
 * stage_fill_nairobi.c  Capcom vs. SNK 2's Nairobi (wide id 34) in 16:9 and for MvC2's camera, which reaches much
 * farther to the sides than that game's and looks over the dunes in a super jump. Only the disc's own textures;
 * nothing depends on the camera. The props the stage's works place are moved by src/stg_nairobi.c.
 *
 * Model 0's groups: 0 the far dune field (x -7411..1763, open shells which from above are loose triangles); 1, 3 and
 * 4 the floor the fighters stand on (x -1000..800); 2 the dunes behind; 5 the tall dune on the right (x 223..1678);
 * 6 the parked jeep's wheels; 7 the sky (x +-23876, y 815..23771, z -28000; its lower edge is a sand-coloured haze).
 * The disc's dunes are open shells, made for a low camera that never sees behind them or past their ends. So, without
 * writing the model:
 *  - the floor and the dunes behind the fighters are spread on x only (their heights and faces are the disc's);
 *  - groups 0 and 5 are not drawn. One continuous height field takes their place, made once from the dunes' own
 *    surfaces: it has the relief of the far field (also once more at each side of it), stays just below the near dunes,
 *    falls away behind crests and past ends, and rises into low dunes where there is nothing else, out to the sky;
 *  - the tall dune on the right is a part of that field with a shape of its own: seen from this camera the disc's is a
 *    wall. A curved crest over gentle sides, in the finely rippled sand of the floor's texture (group 1's). Around it the
 *    ripples lie as a translucent veil over the far field's smooth sand and fade out, so the two sands meet in no line.
 */

#include <math.h>
#include <string.h>

#include "stage_fill_cvs2.h"

#define NAIROBI 34

/* the far field's relief is taken twice more, this far to the right and to the left */
#define COPY_DX 9800.0f

static float ramp(float t) {
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

/* The floor, dunes and distant field share vertices: each world point goes the same way on both sides of every seam.
   Across the fighting strip the floor needs the full width; farther back the ridges spread progressively. Only x
   changes, and it keeps its order, so no face turns over. */
static float spread_x(float x, float z) {
    float front = ramp((z + 760.0f) / 600.0f);
    float distant = ramp((-z - 2720.0f) / 2400.0f);
    float floor_x = x < 0.0f ? stage_layout_x(x, 1000.0f, 500.0f) : stage_layout_x(x, 800.0f, 600.0f);
    float ridge_x = x < 0.0f ? stage_layout_x(x, 1000.0f, 300.0f) : stage_layout_x(x, 1700.0f, 400.0f);
    if (x > 700.0f) {
        float far_x = 700.0f + stage_layout_x(x - 700.0f, 1063.0f, 1400.0f);
        ridge_x += (far_x - ridge_x) * distant;
    }
    return ridge_x + (floor_x - ridge_x) * front;
}

static void terrain(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] = spread_x(pos[0], pos[2]);
}

/* The floor ends at z 101, just short of what this game's camera sees at the ground: a band of the field's darker sand
   showed along the bottom of the picture. The floor goes on toward the camera from there, its own sand turned over at
   that edge so that the picture runs on, level from the edge's height (which rises at the right end). */
#define FRONT_Z 101.4f
#define FRONT_Y (-16.0f)
#define APRON_Z 420.0f    /* far past the bottom of the picture, and short of the camera */

static void apron(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float z = pos[2];
    terrain(i, pos, uv, argb, user);
    if (z > FRONT_Z - 2.0f) {
        return;    /* the edge itself: the floor's */
    }
    pos[1] = FRONT_Y + 13.8f * ramp((pos[0] - spread_x(537.0f, 0.0f)) / (spread_x(800.0f, 0.0f) - spread_x(537.0f, 0.0f)));
    pos[2] = fminf(2.0f * FRONT_Z - z, APRON_Z);
}

static void jeep_fn(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] += STAGE_NAI_JEEP_SHIFT;
}

/* ---- the height field ------------------------------------------------------------------------------------------ */

/* Its lines: from x -32000 to 32000 and from z 400 (just past the floor's front) to -28800 (before the sky), closer
   near the stage. Every step's end is a multiple of UV_TILE, where the texture turns over. */
#define NX 185
#define NZ 93
#define UV_TILE 1600.0f
#define UNDER 25.0f       /* how far below the disc's surfaces the field stays */
#define FLOOR_Y (-40.0f)  /* below the floor, which reaches down to y -31 */
#define TALUS 1.3f        /* the steepest the sand stands to the side */
#define LEE_SLOPE 0.55f   /* how steeply it falls away behind a crest and past an end */

static float gx[NX], gz[NZ];
static float gh[NZ][NX];
static float sand[NZ][NX];    /* 0 to 1: the tall dune's own sand */
static float veil[NZ][NX];    /* 0 to 1: how much of the ripples' texture shows (feather) */
static uint32_t gc[NZ][NX];
/* surfaces from above, sampled at the lines and halfway between them: the near dunes' (never gone through) and the far
   field's (followed) */
#define SX (2 * NX - 1)
#define SZ (2 * NZ - 1)
static float sx[SX], sz[SZ];
static float top[SZ][SX], far_top[SZ][SX];
static int built;

static int line_run(float* out, int n, float from, float to, float step) {
    float v;
    for (v = from; (step > 0.0f) ? v < to - 0.5f : v > to + 0.5f; v += step) {
        out[n++] = v;
    }
    return n;
}

static void make_lines(void) {
    int n = 0, i;
    n = line_run(gx, n, -32000.0f, -9600.0f, 800.0f);
    n = line_run(gx, n, -9600.0f, -3200.0f, 200.0f);
    n = line_run(gx, n, -3200.0f, 3200.0f, 100.0f);
    n = line_run(gx, n, 3200.0f, 9600.0f, 200.0f);
    n = line_run(gx, n, 9600.0f, 32000.0f, 800.0f);
    gx[n] = 32000.0f;
    n = 0;
    n = line_run(gz, n, 400.0f, -3200.0f, -100.0f);
    n = line_run(gz, n, -3200.0f, -9600.0f, -200.0f);
    n = line_run(gz, n, -9600.0f, -28800.0f, -800.0f);
    gz[n] = -28800.0f;
    for (i = 0; i < SX; i++) {
        sx[i] = (i & 1) ? (gx[i / 2] + gx[i / 2 + 1]) * 0.5f : gx[i / 2];
    }
    for (i = 0; i < SZ; i++) {
        sz[i] = (i & 1) ? (gz[i / 2] + gz[i / 2 + 1]) * 0.5f : gz[i / 2];
    }
}

/* one triangle of a dune into to[]: the highest surface over each sample it covers */
static void cover(float to[SZ][SX], const float a[3], const float b[3], const float c[3]) {
    float den = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    float x0 = fminf(a[0], fminf(b[0], c[0])), x1 = fmaxf(a[0], fmaxf(b[0], c[0]));
    float z0 = fminf(a[2], fminf(b[2], c[2])), z1 = fmaxf(a[2], fmaxf(b[2], c[2]));
    int i, j, i0 = 0, j0 = 0;
    if (fabsf(den) < 1.0f) {
        return;    /* a wall, or nothing: no area from above */
    }
    while (i0 < SX && sx[i0] < x0) {
        i0++;
    }
    while (j0 < SZ && sz[j0] > z1) {
        j0++;
    }
    for (j = j0; j < SZ && sz[j] >= z0; j++) {
        for (i = i0; i < SX && sx[i] <= x1; i++) {
            float l1 = ((b[2] - c[2]) * (sx[i] - c[0]) + (c[0] - b[0]) * (sz[j] - c[2])) / den;
            float l2 = ((c[2] - a[2]) * (sx[i] - c[0]) + (a[0] - c[0]) * (sz[j] - c[2])) / den;
            float l3 = 1.0f - l1 - l2;
            if (l1 >= -0.001f && l2 >= -0.001f && l3 >= -0.001f) {
                float y = l1 * a[1] + l2 * b[1] + l3 * c[1];
                if (y > to[j][i]) {
                    to[j][i] = y;
                }
            }
        }
    }
}

static uint32_t word(const uint8_t* p) {
    uint32_t w;
    memcpy(&w, p, 4);
    return w;
}

/* The triangles of group grp of a model, spread as they are drawn and moved by dx. A model is 24 bytes and its groups
   (80 bytes of header, the size of the rest at 76), those their primitives (a head, bit 3 for triangles, a count, then
   32-byte vertices with bit 0 of x set, or 8 bytes that point back). */
static void cover_group(float to[SZ][SX], const int* obj, int grp, float dx) {
    const uint8_t* p = (const uint8_t*)obj + 24;
    const uint8_t *prim, *end;
    int k;
    for (k = 0; k < grp && word(p) != 0; k++) {
        p += 80 + word(p + 76);
    }
    if (word(p) == 0) {
        return;
    }
    for (prim = p + 80, end = prim + word(p + 76); prim < end && (int32_t)word(prim) > 0;) {
        uint32_t head = word(prim);
        int n = (int)word(prim + 4) * (head & 8 ? 3 : 1);
        float v[3][3];
        prim += 8;
        for (k = 0; k < n; k++) {
            float* at = v[k % 3];
            if (word(prim) & 1) {
                memcpy(at, prim, 12);
                prim += 32;
            } else {
                memcpy(at, prim + 8 + (int32_t)word(prim + 4), 12);
                prim += 8;
            }
            at[0] = spread_x(at[0], at[2]) + dx;
            if (head & 8 ? k % 3 == 2 : k >= 2) {
                cover(to, v[0], v[1], v[2]);
            }
        }
    }
}

/* smooth noise, 0 to 1 */
static float noise(float x, float z) {
    float fx = floorf(x), fz = floorf(z), u = x - fx, w = z - fz, c[4];
    int k;
    for (k = 0; k < 4; k++) {
        uint32_t h = (uint32_t)((int)fx + (k & 1)) * 374761393u + (uint32_t)((int)fz + (k >> 1)) * 668265263u;
        h = (h ^ h >> 13) * 1274126177u;
        c[k] = (float)((h ^ h >> 16) & 1023) / 1023.0f;
    }
    u = u * u * (3.0f - 2.0f * u);
    w = w * w * (3.0f - 2.0f * w);
    return c[0] + (c[1] - c[0]) * u + (c[2] - c[0] + (c[0] - c[1] - c[2] + c[3]) * u) * w;
}

/* dune ridges of wavelength len along (ax, az): a long windward side up to a crest and a short steep lee, 0 to 1 */
static float ridges(float x, float z, float ax, float az, float len) {
    float t = (x * ax + z * az) / len + 1.6f * noise(x / (len * 1.3f), z / (len * 1.3f));
    t -= floorf(t);
    if (t < 0.72f) {
        t /= 0.72f;
        return t * t * (1.6f - 0.6f * t);
    }
    t = (1.0f - t) / 0.28f;
    return t * t * (3.0f - 2.0f * t);
}

/* the dunes where the disc has none: none about the stage, low ones to the sides and gaps, larger ones far out */
static float open_dunes(float x, float z) {
    float side = ramp((fabsf(x) - 2500.0f) / 1500.0f) * ramp((-z - 250.0f) / 900.0f);
    float behind = ramp((-z - 2600.0f) / 2500.0f);
    float deep = ramp((-z - 8200.0f) / 3000.0f);
    float amp = fmaxf(fmaxf(230.0f * side, 170.0f * behind), 620.0f * deep);
    float a, b;
    if (amp <= 0.0f) {
        return FLOOR_Y;
    }
    a = ridges(x, z, 0.93f, 0.37f, deep > 0.0f ? 2900.0f : 1700.0f) * (0.35f + 0.65f * noise(x / 1900.0f, z / 1700.0f));
    b = ridges(x, z, -0.55f, 0.83f, 2300.0f) * noise(x / 1300.0f + 7.0f, z / 1500.0f + 3.0f);
    return FLOOR_Y + amp * fmaxf(a, b * 0.8f);
}

/* The cars start above the original sand at z -9300. Shape the first crest around both lanes, then let
   the existing dunes take over at z -7200. Sample (z, y) from nai_line0/1 in stg_nairobi.c every 50 ticks,
   keeping one extra sample beyond the fade for the smoothing filter. */
static const float road[2][9][2] = {
    { { -9299.0f, 1030.0f }, { -8999.0f, 1098.0f }, { -8672.0f, 1172.0f }, { -8345.0f, 1180.0f }, { -8047.0f, 1091.0f },
      { -7767.0f, 903.0f }, { -7492.0f, 1020.0f }, { -7229.0f, 982.0f }, { -6976.0f, 764.0f } },
    { { -9259.0f, 1000.0f }, { -8612.0f, 1199.0f }, { -8356.0f, 1233.0f }, { -8100.0f, 1072.0f }, { -7719.0f, 1084.0f },
      { -7515.0f, 1039.0f }, { -7311.0f, 960.0f }, { -6966.0f, 932.0f }, { -6579.0f, 958.0f } },
};
#define ROAD_X1 560.0f       /* the second lane's x */
#define ROAD_DOWN 15.0f      /* the car's origin stands this far over its dune's sand */
#define ROAD_CAP 20.0f       /* and the sand is never more than this over its line */
#define ROAD_BACK 0.30f      /* how steeply the dune falls away behind the start */
#define ROAD_END (-8000.0f)  /* the dune is whole to here, toward the camera, and fades out over ROAD_FADE */
#define ROAD_FADE 800.0f
#define ROAD_SIDE 2300.0f    /* how far to either side of the lanes it fades out */
#define RIDGE_ROUND 320.0f
#define RIDGE_MERGE 220.0f
#define ROAD_MERGE 50.0f

static float road_line(int lane, float z) {
    const float(*r)[2] = road[lane];
    const int count = sizeof road[0] / sizeof road[0][0];
    int i;
    if (z <= r[0][0]) {
        return r[0][1] - ROAD_BACK * (r[0][0] - z);
    }
    for (i = 1; i < count; i++) {
        if (z <= r[i][0]) {
            return r[i - 1][1] + (r[i][1] - r[i - 1][1]) * (z - r[i - 1][0]) / (r[i][0] - r[i - 1][0]);
        }
    }
    return r[count - 1][1];
}

/* a lane's dune at z: the line smoothed over 200 either way, less ROAD_DOWN, but no more than ROAD_CAP over the line
   itself, so that where the car dips the ground does not rise past it */
static float road_lane(int lane, float z) {
    float line = road_line(lane, z);
    float smooth = 0.25f * (road_line(lane, z - 200.0f) + road_line(lane, z + 200.0f)) + 0.5f * line;
    return fminf(smooth - ROAD_DOWN, line + ROAD_CAP);
}

static float road_height(float x, float y0, float y1, float fade) {
    float y = y0 + (y1 - y0) * ramp(x / ROAD_X1);
    float out = x < 0.0f ? -x : x > ROAD_X1 ? x - ROAD_X1 : 0.0f;
    float w = (1.0f - ramp(out / ROAD_SIDE)) * fade;
    return y > FLOOR_Y ? FLOOR_Y + (y - FLOOR_Y) * w * w * (3.0f - 2.0f * w) : FLOOR_Y;
}

typedef struct {
    float z, h, front, back;    /* where the crest runs, how high, and the slopes toward the camera and away from it */
    float x_mid, x_half;        /* the span at full height: from x_mid - x_half to x_mid + x_half */
    float seed;
} RIDGE;
static const RIDGE ridge[] = {
    { -11200.0f, 1800.0f, 0.78f, 0.30f, 300.0f, 5200.0f, 3.0f },
    { -15500.0f, 2600.0f, 0.78f, 0.26f, 0.0f, 7000.0f, 11.0f },
};

static float ridge_at(float x, float z) {
    float best = FLOOR_Y;
    int k;
    for (k = 0; k < (int)(sizeof ridge / sizeof ridge[0]); k++) {
        const RIDGE* r = &ridge[k];
        float line = r->z + 650.0f * (noise(x / 2600.0f + r->seed, r->seed) - 0.5f);    /* the crest wanders */
        float dz = z - line;
        float away = sqrtf(dz * dz + RIDGE_ROUND * RIDGE_ROUND) - RIDGE_ROUND;
        float span = ramp(1.0f - (fabsf(x - r->x_mid) - r->x_half) / 4500.0f);
        float crest = r->h * (0.93f + 0.14f * noise(x / 1500.0f + 2.0f * r->seed, r->seed + 5.0f));
        float h = crest - (dz > 0.0f ? r->front : r->back) * away;
        h = FLOOR_Y + (h - FLOOR_Y) * span * span * (3.0f - 2.0f * span);
        if (h > best) {
            best = h;
        }
    }
    return best;
}

/* The tall dune on the right: its crest, from where it leaves the near sand to where it sinks behind (x, z, height),
   an S seen from above. Left of KEEP_X the field is as without it (build); it has come in fully BLEND_X further right,
   and the disc's tall dune gives way to it from DUNE_X0 over DUNE_FADE. */
#define KEEP_X 300.0f
#define BLEND_X 400.0f
#define DUNE_X0 450.0f
#define DUNE_FADE 350.0f
#define DUNE_ROUND 90.0f     /* how broadly the crest is rounded */
#define DUNE_FOOT 180.0f     /* and the hollow where its foot meets the sand */
#define DUNE_STEPS 8
/* The far field holds the tall dune's height once more behind it: under the new dune's side of the stage its high parts
   are brought down, so that the new one stands alone and the desert shows past it. */
#define FAR_HIGH 300.0f
static const float crest[][3] = {
    { 1250.0f, -350.0f, -40.0f }, { 1560.0f, -750.0f, 230.0f }, { 1600.0f, -1150.0f, 470.0f },
    { 1550.0f, -1550.0f, 660.0f }, { 1850.0f, -2000.0f, 830.0f }, { 2250.0f, -2450.0f, 790.0f },
    { 2800.0f, -2850.0f, 420.0f }, { 3500.0f, -3150.0f, -40.0f },
};
#define CRESTS ((int)(sizeof crest / sizeof crest[0]))

/* a point of the smooth line through them (Catmull-Rom), at t of the way from point i to the next */
static void crest_at(int i, float t, float out[3]) {
    int k;
    for (k = 0; k < 3; k++) {
        float a = crest[i > 0 ? i - 1 : 0][k], b = crest[i][k], c = crest[i + 1][k];
        float d = crest[i + 2 < CRESTS ? i + 2 : CRESTS - 1][k];
        out[k] = 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                         (3.0f * b - a - 3.0f * c + d) * t * t * t);
    }
}

static float tall_dune(float x, float z) {
    float best = FLOOR_Y, p[3], q[3];
    int i, s;
    if (x <= DUNE_X0) {
        return FLOOR_Y;
    }
    for (i = 0; i < CRESTS - 1; i++) {
        crest_at(i, 0.0f, p);
        for (s = 1; s <= DUNE_STEPS; s++) {
            float dx, dz, t, ex, ez, away, h;
            crest_at(i, (float)s / DUNE_STEPS, q);
            dx = q[0] - p[0], dz = q[1] - p[1];
            t = ramp(((x - p[0]) * dx + (z - p[1]) * dz) / (dx * dx + dz * dz));
            ex = x - (p[0] + dx * t), ez = z - (p[1] + dz * t);
            /* concave flanks: steep right under the crest, flattening toward the foot; a little steeper to the right */
            away = sqrtf(ex * ex + ez * ez + DUNE_ROUND * DUNE_ROUND) - DUNE_ROUND;
            h = p[2] + (q[2] - p[2]) * t - (0.33f + 0.10f * ramp(0.5f + ex / 260.0f)) * away -
                190.0f * (1.0f - expf(-away / 300.0f));
            best = fmaxf(best, h);
            memcpy(p, q, sizeof p);
        }
    }
    return FLOOR_Y + (best - FLOOR_Y) * ramp((x - DUNE_X0) / DUNE_FADE);
}

/* The long shadow of its slip face, an S down the side the camera sees, as the disc paints it on its own tall dune:
   the lit edge's x at each z, the shadow to its left, strongest by the edge and fading away from it. */
static const float shadow_line[][2] = {    /* z, x, from the front to the summit */
    { -450.0f, 1150.0f }, { -850.0f, 1420.0f }, { -1200.0f, 1660.0f }, { -1550.0f, 1560.0f }, { -1900.0f, 1780.0f },
    { -2300.0f, 2150.0f },
};

static float slip_at(float x, float z) {
    int i, n = (int)(sizeof shadow_line / sizeof shadow_line[0]);
    float t, edge, left;
    if (z > shadow_line[0][0] || z < shadow_line[n - 1][0]) {
        return 0.0f;
    }
    for (i = 0; i < n - 2 && z < shadow_line[i + 1][0]; i++) {
    }
    t = (z - shadow_line[i][0]) / (shadow_line[i + 1][0] - shadow_line[i][0]);
    edge = shadow_line[i][1] + (shadow_line[i + 1][1] - shadow_line[i][1]) * t * t * (3.0f - 2.0f * t);
    left = edge - x;
    /* none right of the edge, which is as soft as the field's lines ask (sharper, it came out in teeth); to its left full
       and then fading; thinner toward both of its ends */
    return ramp(left / 210.0f + 0.5f) * (1.0f - ramp((left - 120.0f) / 520.0f)) * ramp((shadow_line[0][0] - z) / 300.0f) *
           ramp((z - shadow_line[n - 1][0]) / 350.0f);
}

/* the higher of two surfaces, with no crease where they meet */
static float merge(float a, float b, float round) {
    float n = ramp(1.0f - fabsf(a - b) / round);
    return fmaxf(a, b) + 0.25f * round * n * n;
}

/* sand does not stand in walls: along each line behind the stage, no steeper a fall to the side than it holds (never
   toward the camera: the tall dune would come over the floor) */
static void talus(void) {
    int i, j;
    for (j = 0; j < NZ; j++) {
        if (gz[j] > -300.0f) {
            continue;
        }
        for (i = 1; i < NX; i++) {
            gh[j][i] = fmaxf(gh[j][i], gh[j][i - 1] - TALUS * (gx[i] - gx[i - 1]));
        }
        for (i = NX - 2; i >= 0; i--) {
            gh[j][i] = fmaxf(gh[j][i], gh[j][i + 1] - TALUS * (gx[i + 1] - gx[i]));
        }
    }
}

/* The field's heights into gh. With `tall` the dune on the right is the new one; without, the disc's own, as the field
   is left of KEEP_X. */
static void heights(int* obj, const uint32_t* file, int tall) {
    static float skirt[NZ][NX], smooth[NZ][NX];
    int* dune = NULL;
    int i, j, a, b;
    for (j = 0; j < SZ; j++) {
        for (i = 0; i < SX; i++) {
            top[j][i] = far_top[j][i] = -1e30f;
        }
    }
    for (i = 1; i <= 4; i++) {
        cover_group(top, obj, i, 0.0f);
    }
    /* the disc's tall dune first and alone: it gives way to the new one */
    cover_group(far_top, obj, 5, 0.0f);
    for (j = 0; j < SZ; j++) {
        for (i = 0; i < SX; i++) {
            if (tall && far_top[j][i] > -1e29f) {
                float keep = 1.0f - ramp((sx[i] - DUNE_X0) / DUNE_FADE);
                far_top[j][i] = FLOOR_Y + (far_top[j][i] - FLOOR_Y) * keep;
            }
        }
    }
    cover_group(far_top, obj, 0, 0.0f);
    cover_group(far_top, obj, 0, COPY_DX);
    cover_group(far_top, obj, 0, -COPY_DX);
    for (j = 0; j < SZ; j++) {
        for (i = 0; i < SX; i++) {
            if (tall && far_top[j][i] > FAR_HIGH) {
                float low = ramp((sx[i] - DUNE_X0) / 800.0f) * ramp((sz[j] + 8000.0f) / 2000.0f);
                far_top[j][i] -= 0.72f * low * (far_top[j][i] - FAR_HIGH);
            }
        }
    }
    if (file != NULL && file[1] > 18) {
        dune = (int*)(uintptr_t)file[4 + 18];
    }
    if (dune != NULL) {
        cover_group(top, dune, 0, 0.0f);
        cover_group(top, dune, 1, 0.0f);
    }
    /* from the front to the back: each line takes over what stands before it and beside it, less the lee's fall */
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            float s = fmaxf(top[2 * j][2 * i], far_top[2 * j][2 * i]);
            if (j > 0) {
                float dz = gz[j - 1] - gz[j];
                for (a = i > 0 ? i - 1 : i; a <= i + 1 && a < NX; a++) {
                    float d = skirt[j - 1][a] - LEE_SLOPE * sqrtf(dz * dz + (gx[a] - gx[i]) * (gx[a] - gx[i]));
                    s = fmaxf(s, d);
                }
            }
            skirt[j][i] = s;
        }
        for (i = 1; i < NX; i++) {
            skirt[j][i] = fmaxf(skirt[j][i], skirt[j][i - 1] - LEE_SLOPE * (gx[i] - gx[i - 1]));
        }
        for (i = NX - 2; i >= 0; i--) {
            skirt[j][i] = fmaxf(skirt[j][i], skirt[j][i + 1] - LEE_SLOPE * (gx[i + 1] - gx[i]));
        }
    }
    for (j = 0; j < NZ; j++) {
        /* Every point on this row shares the same cross-section of the rally tracks. */
        float fade = 1.0f - ramp((gz[j] - ROAD_END) / ROAD_FADE);
        float lane0 = fade > 0.0f ? road_lane(0, gz[j]) : FLOOR_Y;
        float lane1 = fade > 0.0f ? road_lane(1, gz[j]) : FLOOR_Y;
        for (i = 0; i < NX; i++) {
            float h = fmaxf(fmaxf(open_dunes(gx[i], gz[j]), skirt[j][i] - UNDER), far_top[2 * j][2 * i]);
            float back = ridge_at(gx[i], gz[j]);
            float approach = road_height(gx[i], lane0, lane1, fade);
            if (approach > FLOOR_Y) {
                h = merge(h, approach, ROAD_MERGE);
            }
            if (back > FLOOR_Y) {
                h = merge(h, back, RIDGE_MERGE);
            }
            float peak = tall ? tall_dune(gx[i], gz[j]) : FLOOR_Y;
            /* how much of this corner is the tall dune's own sand */
            sand[j][i] = ramp((peak - h + 90.0f) / 120.0f) * ramp((peak + 10.0f) / 60.0f);
            /* and the flat before its foot, so that no patch of the other sand is left between it and the floor */
            sand[j][i] = fmaxf(sand[j][i], ramp((gx[i] - 900.0f) / 200.0f) * ramp((gz[j] + 700.0f) / 200.0f));
            if (!tall) {
                sand[j][i] = 0.0f;
            }
            gh[j][i] = peak > FLOOR_Y ? merge(h, peak, DUNE_FOOT) : h;
        }
    }
    talus();
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            float h = gh[j][i], low = 1e30f;
            /* wind's furrows on the higher slopes */
            h += 46.0f * (ridges(gx[i], gz[j], 0.80f, -0.60f, 640.0f) - 0.5f) * ramp((h - 90.0f) / 260.0f) *
                 (1.0f - 0.85f * sand[j][i]);    /* not on the tall dune: on its crest they read as facets */
            /* never through one of the near dunes: below the lowest of those about this corner */
            for (b = 2 * j - 1; b <= 2 * j + 1; b++) {
                for (a = 2 * i - 1; a <= 2 * i + 1; a++) {
                    if (a >= 0 && a < SX && b >= 0 && b < SZ && top[b][a] > -1e29f) {
                        low = fminf(low, top[b][a]);
                    }
                }
            }
            gh[j][i] = fmaxf(fminf(h, low - UNDER), FLOOR_Y - 20.0f);
        }
    }
    /* round off the corners the falls and samples leave (only downward near the disc's dunes, to stay under them) */
    for (b = 0; b < 2; b++) {
        for (j = 0; j < NZ; j++) {
            for (i = 0; i < NX; i++) {
                float h = 4.0f * gh[j][i];
                h += gh[j][i > 0 ? i - 1 : i] + gh[j][i < NX - 1 ? i + 1 : i];
                h += gh[j > 0 ? j - 1 : j][i] + gh[j < NZ - 1 ? j + 1 : j][i];
                h /= 8.0f;
                smooth[j][i] = top[2 * j][2 * i] > -1e29f ? fminf(h, gh[j][i]) : h;
            }
        }
        memcpy(gh, smooth, sizeof gh);
    }
}

/* a 1-2-1 blur of a value at every corner, `times` times */
static void blur(float a[NZ][NX], int times) {
    static float was[NZ][NX];
    int i, j;
    while (times-- > 0) {
        memcpy(was, a, sizeof was);
        for (j = 0; j < NZ; j++) {
            int f = j > 0 ? j - 1 : j, b = j < NZ - 1 ? j + 1 : j;
            for (i = 0; i < NX; i++) {
                int l = i > 0 ? i - 1 : i, r = i < NX - 1 ? i + 1 : i;
                a[j][i] = (4.0f * was[j][i] + 2.0f * (was[j][l] + was[j][r] + was[f][i] + was[b][i]) + was[f][l] +
                           was[f][r] + was[b][l] + was[b][r]) / 16.0f;
            }
        }
    }
}

/* The dune's blends above are straight ramps, and where one ends the slope breaks: a V along the foot of its flank.
   That strip is rounded, from a little right of KEEP_X to short of SOFT_END (the crest is as it was) and only behind the
   stage, not in the far field; near the disc's dunes only downward. */
#define SOFT_END 1300.0f
static void soften(void) {
    static float round_off[NZ][NX];
    int i, j;
    memcpy(round_off, gh, sizeof round_off);
    blur(round_off, 8);
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            float w = ramp((gx[i] - KEEP_X) / 200.0f) * ramp((SOFT_END - gx[i]) / 300.0f) * ramp((-gz[j] - 800.0f) / 400.0f) *
                      ramp((gz[j] + 4400.0f) / 800.0f);
            float h = gh[j][i] + (round_off[j][i] - gh[j][i]) * w;
            gh[j][i] = top[2 * j][2 * i] > -1e29f ? fminf(h, gh[j][i]) : h;
        }
    }
}

/* The veil of ripples: the tall dune's sand spread out over its surroundings, so that the two textures cross-fade over
   several cells and no edge follows the cells. None from KEEP_X leftward. */
static void feather(void) {
    int i, j;
    memcpy(veil, sand, sizeof veil);
    blur(veil, 7);
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            veil[j][i] *= ramp((gx[i] - KEEP_X) / 200.0f);
        }
    }
}

static void build(int* obj, const uint32_t* file) {
    static float was[NZ][NX];
    int i, j;
    make_lines();
    heights(obj, file, 0);
    memcpy(was, gh, sizeof was);
    heights(obj, file, 1);
    /* the new dune is only for the right side: from KEEP_X leftward the field is exactly as without it (both are under
       the near dunes, so what lies between them is too) */
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            float w = ramp((gx[i] - KEEP_X) / BLEND_X);
            gh[j][i] = was[j][i] + (gh[j][i] - was[j][i]) * w;
            sand[j][i] *= w;
        }
    }
    soften();
    feather();
    /* the sand's light: from the right and above, the slopes turned away in the warm brown of the disc's dunes */
    for (j = 0; j < NZ; j++) {
        for (i = 0; i < NX; i++) {
            int l = i > 0 ? i - 1 : i, r = i < NX - 1 ? i + 1 : i, f = j > 0 ? j - 1 : j, k = j < NZ - 1 ? j + 1 : j;
            float dydx = (gh[j][r] - gh[j][l]) / (gx[r] - gx[l]);
            float dydz = (gh[f][i] - gh[k][i]) / (gz[f] - gz[k]);
            float light = (-dydx * 0.80f + 0.55f - dydz * 0.22f) / sqrtf(dydx * dydx + dydz * dydz + 1.0f);
            float t = ramp((light - 0.12f) / 0.62f);
            float grain = 0.95f + 0.07f * noise(gx[i] / 430.0f, gz[j] / 290.0f);
            float w = sand[j][i], red, green, blue;
            if (w > 0.0f) {
                /* the tall dune: long drifts of lighter and darker sand slanting down it, and a pale foot that runs
                   into the near dunes' sand */
                float across = gx[i] * 0.55f + gz[j] * 0.83f, along = gx[i] * 0.83f - gz[j] * 0.55f;
                float drift = noise(across / 330.0f, along / 1100.0f) - 0.5f;
                float patch = noise(gx[i] / 760.0f + 5.0f, gz[j] / 620.0f) - 0.5f;
                float foot = 1.0f - ramp((gh[j][i] - 20.0f) / 300.0f);
                t += w * (0.24f * drift + 0.12f * patch + 0.22f);
                t = ramp(t);
                t += w * foot * (0.85f - t);
                grain += w * (0.05f * drift + 0.01f);
            }
            red = (0.85f + 0.15f * t) * grain;
            green = (0.70f + 0.27f * t) * grain;
            blue = (0.57f + 0.37f * t) * grain;
            if (w > 0.0f) {
                /* the slip face: down to the warm brown the disc paints its own slip faces in */
                float dark = w * slip_at(gx[i], gz[j]);
                red *= 1.0f - 0.30f * dark;
                green *= 1.0f - 0.47f * dark;
                blue *= 1.0f - 0.56f * dark;
            }
            gc[j][i] = 0xff000000u | (uint32_t)(255.0f * ramp(red)) << 16 | (uint32_t)(255.0f * ramp(green)) << 8 |
                       (uint32_t)(255.0f * ramp(blue));
        }
    }
}

/* the texture's place at a world coordinate: from lo to hi and back, every UV_TILE */
static float turn(float w, float lo, float hi) {
    float t = fabsf(w) / UV_TILE;
    float k = floorf(t);
    t -= k;
    return lo + (hi - lo) * (((int)k & 1) ? 1.0f - t : t);
}

#define RUN 40    /* cells in one strip */

/* what a part of the field is drawn in: the far dunes' smooth sand, the rippled sand in its place, or the rippled sand
   over the smooth as a translucent veil */
enum { SMOOTH, RIPPLES, VEIL };
#define VEIL_LIFT 1.0f    /* the veil lies this far over the sand under it */

/* The tall dune's sand: a finely rippled, clean part of the floor's texture, laid slantwise and a little unevenly, and
   turned over at each of its ends. One tile of it is RIPPLE_X by RIPPLE_Z of ground. */
#define RIPPLE_X 1100.0f
#define RIPPLE_Z 850.0f

typedef struct {
    float p[3], c[4], at[2];    /* place, colour and alpha, and the place in the texture's tiles */
} DUNE_V;

static NL_PV dv[2][NL_MESH_VTX];    /* the triangles of RIPPLES and of VEIL */
static uint16_t dt[NL_MESH_VTX];
static int dn[2];

/* The sand never moves. Keep the strips and clipped triangles in draw order, without any
   pointers into the disc's texture memory. A larger mesh can still be drawn uncached. */
static NL_PV field_vertices[4 * NX * NZ];
static struct {
    uint16_t kind, count;
} field_parts[1024];
static int vertex_count, part_count;

static void draw_part(int* obj, int kind, const NL_PV* v, int n) {
    int rippled = kind != SMOOTH;
    int mode = NL_UV_CLAMP | NL_MESH_VTXCOL;
    if (kind == VEIL) {
        mode |= NL_MESH_ALPHA;
    }
    if (obj == NULL) {
        return;    /* made ahead, not drawn */
    }
    nlObjPutMesh(obj, rippled, v, n, rippled ? dt : NULL, rippled ? n / 3 : 0, mode, NULL);
}

static void field_part(int* obj, int kind, const NL_PV* v, int n) {
    if (part_count >= 0) {
        if (part_count == (int)(sizeof field_parts / sizeof field_parts[0]) || vertex_count + n > 4 * NX * NZ) {
            part_count = -1;
        } else {
            field_parts[part_count].kind = (uint16_t)kind;
            field_parts[part_count++].count = (uint16_t)n;
            memcpy(field_vertices + vertex_count, v, sizeof(*v) * n);
            vertex_count += n;
        }
    }
    draw_part(obj, kind, v, n);
}

static void dune_flush(int* obj, int kind) {
    int k = kind - RIPPLES;
    if (dn[k] > 0) {
        field_part(obj, kind, dv[k], dn[k]);
        dn[k] = 0;
    }
}

static DUNE_V corner(int i, int j) {
    /* this sand is paler than the far field's: a little less colour, so that the two meet */
    static const float tone[3] = { 0.975f, 0.965f, 0.985f };
    float x = gx[i], z = gz[j];
    float wx = x + 260.0f * (noise(x / 620.0f, z / 540.0f) - 0.5f);
    float wz = z + 260.0f * (noise(x / 570.0f + 9.0f, z / 610.0f + 4.0f) - 0.5f);
    DUNE_V v = { { x, gh[j][i], z }, { 0 }, { (wx * 0.87f - wz * 0.50f) / RIPPLE_X, (wx * 0.50f + wz * 0.87f) / RIPPLE_Z } };
    int k;
    for (k = 0; k < 3; k++) {
        v.c[k] = fminf(255.0f, (float)(gc[j][i] >> (16 - 8 * k) & 255) * tone[k]);
    }
    v.c[3] = 255.0f * ramp(veil[j][i]);
    return v;
}

/* the part of a polygon on one side of a tile's edge: at[axis] * dir >= edge * dir */
static int cut(const DUNE_V* in, int n, DUNE_V* out, int axis, float edge, float dir) {
    int a, k, m = 0;
    for (a = 0; a < n; a++) {
        const DUNE_V* p = &in[a];
        const DUNE_V* q = &in[(a + 1) % n];
        float dp = (p->at[axis] - edge) * dir, dq = (q->at[axis] - edge) * dir;
        if (dp >= 0.0f) {
            out[m++] = *p;
        }
        if ((dp >= 0.0f) != (dq >= 0.0f)) {
            float t = dp / (dp - dq);
            DUNE_V* o = &out[m++];
            for (k = 0; k < 3; k++) {
                o->p[k] = p->p[k] + (q->p[k] - p->p[k]) * t;
            }
            for (k = 0; k < 4; k++) {
                o->c[k] = p->c[k] + (q->c[k] - p->c[k]) * t;
            }
            for (k = 0; k < 2; k++) {
                o->at[k] = p->at[k] + (q->at[k] - p->at[k]) * t;
            }
        }
    }
    return m;
}

static NL_PV dune_vertex(const DUNE_V* v, int tu, int tv, int kind) {
    float s = ramp(v->at[0] - (float)tu), t = ramp(v->at[1] - (float)tv);
    NL_PV out;
    out.x = v->p[0];
    out.y = v->p[1] + (kind == VEIL ? VEIL_LIFT : 0.0f);
    out.z = v->p[2];
    out.u = 0.03f + 0.48f * (tu & 1 ? 1.0f - s : s);
    out.v = 0.69f + 0.29f * (tv & 1 ? 1.0f - t : t);    /* the faint ripples: stronger ones and footprints are above */
    out.argb = (uint32_t)v->c[3] << 24 | (uint32_t)v->c[0] << 16 | (uint32_t)v->c[1] << 8 | (uint32_t)v->c[2];
    return out;
}

/* one triangle of rippled sand, cut where the texture turns over so that it stays whole across the turn */
static void dune_triangle(int* obj, int kind, DUNE_V a, DUNE_V b, DUNE_V c) {
    DUNE_V tri[3] = { a, b, c };
    int tu, tv, k, at = kind - RIPPLES;
    int u0 = (int)floorf(fminf(a.at[0], fminf(b.at[0], c.at[0]))), u1 = (int)floorf(fmaxf(a.at[0], fmaxf(b.at[0], c.at[0])));
    int v0 = (int)floorf(fminf(a.at[1], fminf(b.at[1], c.at[1]))), v1 = (int)floorf(fmaxf(a.at[1], fmaxf(b.at[1], c.at[1])));
    for (tu = u0; tu <= u1; tu++) {
        for (tv = v0; tv <= v1; tv++) {
            DUNE_V one[10], two[10];
            int n = cut(tri, 3, one, 0, (float)tu, 1.0f);
            n = cut(one, n, two, 0, (float)(tu + 1), -1.0f);
            n = cut(two, n, one, 1, (float)tv, 1.0f);
            n = cut(one, n, two, 1, (float)(tv + 1), -1.0f);
            for (k = 2; k < n; k++) {
                int r;
                if (dn[at] + 3 > NL_MESH_VTX) {
                    dune_flush(obj, kind);
                }
                dv[at][dn[at]] = dune_vertex(&two[0], tu, tv, kind);
                dv[at][dn[at] + 1] = dune_vertex(&two[k - 1], tu, tv, kind);
                dv[at][dn[at] + 2] = dune_vertex(&two[k], tu, tv, kind);
                for (r = 0; r < 3; r++, dn[at]++) {
                    dt[dn[at]] = (uint16_t)dn[at];
                }
            }
        }
    }
}

/* a cell's two triangles, as the field's strips cut it */
static void dune_cell(int* obj, int kind, int i, int j) {
    dune_triangle(obj, kind, corner(i, j), corner(i, j + 1), corner(i + 1, j));
    dune_triangle(obj, kind, corner(i, j + 1), corner(i + 1, j), corner(i + 1, j + 1));
}

/* rippled alone where all its corners are fully so, veiled where any is at all */
static int cell_kind(int i, int j) {
    float lo = fminf(fminf(veil[j][i], veil[j][i + 1]), fminf(veil[j + 1][i], veil[j + 1][i + 1]));
    float hi = fmaxf(fmaxf(veil[j][i], veil[j][i + 1]), fmaxf(veil[j + 1][i], veil[j + 1][i + 1]));
    return lo > 0.995f ? RIPPLES : hi > 0.004f ? VEIL : SMOOTH;
}

static void field(int* obj) {
    NL_PV v[2 * (RUN + 1)];
    int i, j, k, end;
    if (part_count > 0) {
        const NL_PV* p = field_vertices;
        for (i = 0; i < part_count; i++) {
            draw_part(obj, field_parts[i].kind, p, field_parts[i].count);
            p += field_parts[i].count;
        }
        return;
    }
    for (j = 0; j < NZ - 1; j++) {
        for (i = 0; i < NX - 1; i = end) {
            int n = 0;
            end = i + 1;
            if (cell_kind(i, j) == RIPPLES) {
                dune_cell(obj, RIPPLES, i, j);
                continue;
            }
            while (end < NX - 1 && end < i + RUN && cell_kind(end, j) != RIPPLES) {
                end++;
            }
            for (k = i; k <= end; k++) {
                int r;
                for (r = 0; r < 2; r++, n++) {
                    v[n].x = gx[k];
                    v[n].y = gh[j + r][k];
                    v[n].z = gz[j + r];
                    /* the smooth sand of the far dunes' texture (group 0's) */
                    v[n].u = turn(gx[k], 0.28f, 0.66f);
                    v[n].v = turn(gz[j + r], 0.22f, 0.52f);
                    v[n].argb = gc[j + r][k];
                }
            }
            field_part(obj, SMOOTH, v, n);
            for (k = i; k < end; k++) {
                if (cell_kind(k, j) == VEIL) {
                    dune_cell(obj, VEIL, k, j);
                }
            }
        }
    }
    dune_flush(obj, RIPPLES);
    dune_flush(obj, VEIL);
#ifdef NAIROBI_COUNT
    host_log("nairobi field: %d vertices (of %d), %d parts", vertex_count, 4 * NX * NZ, part_count);
#endif
}

/* the sky once more, behind and lower, so that nothing shows between its lower edge and the sand */
static void low_sky(int* obj) {
    static const float m[16] = { 1.2f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -3000.0f, -1500.0f, 1 };
    nlObjPutGroup(obj, 7, m);
}

/* The two scrolling sand trails follow the drawn ridges. Their U coordinates
   span the first eighth of the dust atlas. Fade the edges of that strip. */
static void trail(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    float t = ramp((fminf(uv[0], 0.125f - uv[0]) - 0.006f) / 0.042f);
    terrain(i, pos, uv, argb, user);
    *argb = (*argb & 0x00ffffffu) | (uint32_t)((*argb >> 24) * t) << 24;
}

/* Once in a run: the file read again for the next fight holds the same dunes. */
static void make(int* obj, const uint32_t* file) {
    if (built) {
        return;
    }
    build(obj, file);
    vertex_count = part_count = 0;
    field(NULL);
    built = 1;
}

void nairobi_prepare(const unsigned* file) {
    make((int*)(uintptr_t)file[4], file);
}

static void nairobi_before(int stage, int list, int ord, int* obj) {
    if (stage != NAIROBI) {
        return;
    }
    if (list == -1 && ord == 0) {
        int group;
        nlObjHideGroup(obj, 0);    /* the height field stands for it */
        for (group = 1; group <= 4; group++) {
            nlObjReplaceGroup(obj, group, terrain, NULL);
        }
        nlObjHideGroup(obj, 5);    /* and for the tall dune, whose end and back are open */
        nlObjReplaceGroup(obj, 6, jeep_fn, NULL);
    } else if (list >= 0 && (cvs2_is_model(obj, 8) || cvs2_is_model(obj, 9))) {
        nlObjReplaceGroup(obj, 0, trail, NULL);
    } else if (list >= 0 && cvs2_is_model(obj, 18)) {
        /* model 18: a dune (groups 0, 1) and the photographer beside the jeep with their things (2, 3) */
        nlObjReplaceGroup(obj, 0, terrain, NULL);
        nlObjReplaceGroup(obj, 1, terrain, NULL);
        nlObjReplaceGroup(obj, 2, jeep_fn, NULL);
        nlObjReplaceGroup(obj, 3, jeep_fn, NULL);
    }
}

static void nairobi_draw(int stage, int list, int ord, int* obj) {
    if (stage != NAIROBI || list != -1 || ord != 0) {
        return;
    }
    make(obj, (const uint32_t*)host_stage_models());    /* made already, ahead of the fight */
    field(obj);
    nlObjPutGroupFn(obj, 1, NULL, apron, NULL);
    nlObjPutGroupFn(obj, 3, NULL, apron, NULL);
    nlObjPutGroupFn(obj, 4, NULL, apron, NULL);
    low_sky(obj);
}

const STAGE_FILL fill_nairobi = { NULL, 0, NULL, 0, nairobi_before, nairobi_draw };
