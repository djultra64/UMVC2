/* Exercise the front-end boundary without an installed disc. The input tests cover
   each action's physical binding. Here check which actions the menu requests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fighter.h"
#include "port_actions.h"
#include "menu_type.h"
#include "team_hud.h"
#include "training_boxes.h"
#include "training_inputs.h"
#include "training_tools.h"
#include "rd.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static int actions, player, boxes, inputs, panels, arrows, buttons, rows, damage;

int type_ready(void) { return 1; }
float type_width(float cap, const char *s) { return cap * (float)strlen(s); }

void menu_heading(uint32_t *pixels, int w, int h, int x, int y, int width, int cap, uint32_t color,
                  const char *text, int centered)
{
    (void)color;
    (void)centered;
    CHECK(pixels && text && text[0] && width > 0 && cap > 0);
    CHECK(x >= 0 && x + width <= w && y >= 0 && y + cap <= h);
    if (!strcmp(text, "76 / 76")) damage++;
    if (x == (RD_WIDTH - 654) / 2 + 25) rows++;
}

int menu_action_icon(uint32_t *p, int w, int h, int x, int y, int side, int action, int scale)
{
    CHECK(p && x >= 0 && y >= 0 && x + 72 <= w && y + 11 <= h && side == player && scale == 1);
    actions |= 1 << action;
    return 72;
}

void host_training_boxes(uint32_t *p, int w, int h)
{
    CHECK(p && w == RD_WIDTH && h == RD_HEIGHT);
    boxes++;
}

void host_training_inputs_draw(uint32_t *p, int w, int h, int sides, int mask)
{
    CHECK(p && w == RD_WIDTH && h == RD_HEIGHT);
    inputs = sides;
    panels = mask;
}

void host_training_input_arrow(uint32_t *p, int w, int h, int direction, int x, int y)
{
    CHECK(p && x >= 10 && y >= 10 && x + 10 <= w && y + 10 <= h);
    CHECK(direction >= 1 && direction <= 9 && direction != 5);
    arrows++;
}

void host_training_input_button(uint32_t *p, int w, int h, int key, int x, int y)
{
    CHECK(p && x >= 10 && y >= 10 && x + 10 <= w && y + 10 <= h);
    CHECK(key >= TRAINING_KEY_LP && key <= TRAINING_KEY_K && key != 4 && key != 5);
    if (y < 380) buttons++;
}

static void frame(TrainingView *view)
{
    actions = inputs = panels = boxes = rows = arrows = buttons = damage = 0;
    player = view->player;
    host_training_publish(view);
    CHECK(host_training_layer() != NULL);
    CHECK(host_training_layer() == NULL);
}

int main(void)
{
    TrainingView v = { .ready = 1, .life = 1 };
    CHECK(!host_training_layer());
    for (int mask = 1; mask < 16; ++mask) {
        v.inputs = mask & 3;
        v.boxes = !!(mask & 4);
        v.damage_sides = mask & 8 ? 2 : 0;
        v.attack[0] = (TrainingDamage){ .hits = 19, .damage = 76, .max_damage = 76 };
        frame(&v);
        CHECK(!actions && inputs == v.inputs && boxes == v.boxes);
        CHECK(damage == !!v.damage_sides);
        if (v.inputs) CHECK(panels == v.damage_sides);
    }
    v.menu = 1;
    for (int i = 0; i < TOOL_COUNT; ++i) {
        v.cursor = i;
        v.player = i & 1;
        frame(&v);
        CHECK(!inputs && !boxes && !damage);
        CHECK(actions == ((1 << ACT_B4) | (1 << ACT_B5) | (1 << ACT_START)));
    }
    v.move_slot = 1;
    v.team_size = 3;
    v.team[1] = PL_SERVBOT;
    for (int ultimate = 0; ultimate <= 1; ++ultimate) {
        v.ultimate = ultimate;
        const int extras[] = {59, 61, 63, 65}; /* Kyosuke, Yun, Maki, Vega */
        for (int i = 0; i <= PL_SERVBOT + (ultimate ? 4 : 0); ++i) {
            int id = i <= PL_SERVBOT ? i : extras[i - PL_SERVBOT - 1];
            if (id >= PL_ABYSS1 && id <= PL_ABYSS3) continue;
            v.fighter = id;
            int total = host_training_move_pages(id, ultimate);
            CHECK(total > 0 && total < 128);
            for (int page = 0; page < total; ++page) {
                v.move_page = page;
                frame(&v);
                CHECK(actions == ((1 << ACT_B5) | (1 << ACT_START)));
                CHECK(rows > 0 && rows <= TRAINING_MOVE_ROWS);
                if (id == PL_RYU && !page) CHECK(arrows >= 3 && buttons >= 4);
            }
        }
    }
    host_training_publish(&v);
    host_training_publish(NULL);
    CHECK(!host_training_layer());
    return 0;
}
