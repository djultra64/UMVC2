/* Exercise the title strips before they reach the software, GL or GPU renderer. */
#include <math.h>
#include <stdio.h>

#include "rd_list.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%d: %s\n", __LINE__, #test); return 1; } } while (0)

void host_log(const char* fmt, ...) { (void)fmt; }

int main(void) {
    const RD_TEXTURE water = {.levels = 8}, art = {0};
    RD_STATE layer = {.tex = &water, .origin = RD_FRONT, .list = RD_OPAQUE, .fog = RD_FOG_TABLE,
                      .src = RD_ONE, .dst = RD_ZERO, .zwrite = 1};
    const RD_VTX mesh[] = {
        {.x = 0, .y = 210, .z = .002f}, {.x = 0, .y = 280, .z = .003f},
        {.x = 320, .y = 210, .z = .002f}, {.x = 320, .y = 280, .z = .003f},
        {.x = 640, .y = 210, .z = .002f}, {.x = 640, .y = 280, .z = .003f}
    };
    const RD_VTX rays[] = {
        {.x = 1.203f, .y = 0, .z = .007f}, {.x = 638.797f, .y = 0, .z = .007f},
        {.x = 1.203f, .y = 360, .z = .007f}, {.x = 638.797f, .y = 360, .z = .007f}
    };
    rd_begin_frame();
    rd_strip(&layer, mesh, 4);
    CHECK(rd_frame->tris[RD_OPAQUE][0].v[0].x == RD_X0);
    rd_begin_frame();
    host_wide_title();
    for (int i = 0; i < 2; i++) {
        const RD_TRI* t = rd_frame->tris[layer.list];
        rd_strip(&layer, mesh, 4);
        rd_strip(&layer, mesh + 2, 4);
        CHECK(rd_frame->ntris[layer.list] == 4);
        CHECK(rd_frame->states[t[0].state].origin == RD_SCENE);
        CHECK(t[0].v[0].x == 0 && t[3].v[2].x == RD_WIDTH);
        CHECK(t[0].v[2].x == RD_WIDTH / 2 && t[0].v[2].x == t[2].v[0].x);
        CHECK(t[0].v[1].y == mesh[1].y && t[0].v[1].z == mesh[1].z);
        layer.list = RD_TRANS;
        layer.src = RD_SRC_ALPHA;
        layer.dst = RD_ONE;
    }

    /* The light's fractional inset used to leave a dark column at the mirror join. */
    layer.tex = &art;
    layer.fog = RD_FOG_NONE;
    rd_strip(&layer, rays, 4);
    CHECK(rd_frame->ntris[RD_TRANS] == 6);
    CHECK(fabsf(rd_frame->tris[RD_TRANS][4].v[0].x) < .001f);
    CHECK(fabsf(rd_frame->tris[RD_TRANS][4].v[1].x - RD_WIDTH) < .001f);

    /* The foreground remains on the original grid. */
    layer.dst = RD_INV_SRC_ALPHA;
    rd_strip(&layer, rays, 4);
    const RD_TRI* logo = &rd_frame->tris[RD_TRANS][6];
    CHECK(rd_frame->states[logo->state].origin == RD_FRONT);
    CHECK(fabsf(logo->v[0].x - (rays[0].x + RD_X0)) < .001f);
    CHECK(fabsf(logo->v[1].x - (rays[1].x + RD_X0)) < .001f);

    /* The water and the logo's blue go red for the frames after the game marks them, and no longer. */
    int water_obj, logo_obj, other;
    rd_begin_frame();
    CHECK(rd_red_obj(&water_obj) == RD_RED_NONE);
    host_red_obj(&water_obj);
    host_red_logo(&logo_obj);
    CHECK(rd_red_obj(&water_obj) == RD_RED_WATER && rd_red_obj(&logo_obj) == RD_RED_LOGO);
    CHECK(rd_red_obj(&other) == RD_RED_NONE);
    for (int i = 0; i < 4; i++) rd_begin_frame();
    CHECK(rd_red_obj(&water_obj) == RD_RED_NONE && rd_red_obj(&logo_obj) == RD_RED_NONE);

    float blue[3] = {.1f, .2f, .9f}, yellow[3] = {.9f, .8f, .1f}, white[3] = {1, 1, 1};
    rd_red_face(blue);
    CHECK(blue[0] > blue[2]);
    rd_red_face(yellow);
    rd_red_face(white);
    CHECK(fabsf(yellow[0] - .9f) < .001f && yellow[2] == .1f && white[0] == 1 && white[1] == 1 && white[2] == 1);
    return 0;
}
