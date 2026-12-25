/* The lettering follows the foreground mark's transform, brightness and fade.
   Its fixed views are supersampled by tools/ultimate.py. */
#include "../nl/nl_port.h"
#include "ultimate.h"

extern float nl_cnv_proj_pers[16];

void host_ultimate_draw(int menu, float opacity) {
    const BadgeView *view = &host_ultimate_views[menu];
    if (rd_discard || !view->texture.texels) return;
    const float *m = nl_xmtrx(), *p = nl_cnv_proj_pers;
    RD_STATE state = { .list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
        .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .bilinear = 1, .fog = RD_FOG_NONE,
        .uv_mode = 3, .origin = RD_SCENE, .tex = &view->texture };
    uint32_t color = nl_float_argb(opacity, nl_fade_r, nl_fade_g, nl_fade_b);
    RD_VTX corners[4];
    for (int i = 0; i < 4; ++i) {
        float u = i == 1 || i == 2, v = i >= 2;
        float x = view->x + (2*u-1)*view->half_width, y = view->y + (1-2*v)*view->half_height;
        float a = x*m[0] + y*m[4] + view->z*m[8] + m[12];
        float b = x*m[1] + y*m[5] + view->z*m[9] + m[13];
        float c = x*m[2] + y*m[6] + view->z*m[10] + m[14];
        float w = a*p[0] + b*p[4] + c*p[8] + p[12];
        if (w <= 0) return;
        float sx = (a*p[1] + b*p[5] + c*p[9] + p[13])/w;
        float sy = (a*p[2] + b*p[6] + c*p[10] + p[14])/w;
        corners[i] = (RD_VTX){ sx, sy, 1/w, u, v, color, 0 };
    }
    rd_quad(&state, corners);
}

/* Keep the badge just below the timer in its 640 × 480 coordinate space.
   The renderer adds the widescreen margin once.
   It stands as deep as the front vital gauges (gauge_pos_tbl's z, src/gauge.c), so the fighters and effects
   that pass in front of them pass in front of it too. */
#define GAUGE_Z 130.0f

void host_ultimate_fight_draw(float opacity) {
    const RD_TEXTURE *texture = &host_ultimate_views[3].texture;
    if (rd_discard || !texture->texels) return;
    const RD_STATE state = { .list = RD_TRANS, .depth = RD_GEQUAL, .src = RD_SRC_ALPHA,
        .dst = RD_INV_SRC_ALPHA, .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1,
        .bilinear = 1, .fog = RD_FOG_NONE, .uv_mode = 3, .origin = RD_FRONT, .tex = texture };
    const uint32_t front = nl_float_argb(opacity, nl_fade_r, nl_fade_g, nl_fade_b);
    const uint32_t back = (uint32_t)(0xce * opacity) << 24 | 0x030519u;
    for (int shadow = 1; shadow >= 0; --shadow) {
        RD_VTX corners[4];
        for (int i = 0; i < 4; ++i) {
            float u = i == 1 || i == 2, v = i >= 2;
            float x = RD_GAME_W * 0.5f + (u - 0.5f) * 96;
            float y = 81 + (v - 0.5f) * 24 + shadow * 2;
            corners[i] = (RD_VTX){ x, y, 1.0f / (GAUGE_Z + shadow * 0.5f), u, v,
                                   shadow ? back : front, 0 };
        }
        rd_quad(&state, corners);
    }
}
