/* Local selections use the already-resolved color index. The renderer must
   never change the fighter, original pixels, game palette or unlock flags. */
#include "color_pick.h"
#include "port_actions.h"
#include "rd.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%d: %s\n", __LINE__, #c); return 1; } } while (0)
static uint16_t factory[6 * 128];
static uint16_t pixels[256 * 256];
static const signed char counts[59] = {[19] = 1};
static int changed = 3;
static unsigned buttons[2];
static int renders, releases;

int color_store_has(const char *name, int id, int n) {
    return !strcmp(name, "A1") && id == 19 && (changed & (1 << n));
}

void color_store_apply(const char *name, int id, int n, uint16_t *body, int banks) {
    if (banks == 1 && color_store_has(name, id, n)) body[1] = 0xff0c;
}
int color_preview_load(int id, const signed char *table) { return id == 19 && table == counts; }
int color_preview_banks(void) { return 1; }
const uint16_t *color_preview_factory(int index) { return factory + index * 128; }
int color_preview_recolor(uint16_t *argb1555, const uint16_t *body) {
    ++renders;
    argb1555[1] = body[1];
    return 1;
}
void color_preview_free(void) {}
void input_require_release(int side) { releases |= 1 << side; }
unsigned host_team_buttons(int side) { return buttons[side]; }

int main(void) {
    RD_TEXTURE source = {.width=256, .height=256, .format=RD_ARGB1555, .texels=pixels, .serial=3};
    factory[1] = 0xf123;
    factory[129] = 0xf456;
    factory[257] = 0xf789;
    host_color_select_start(0);
    CHECK(!host_color_pending());
    CHECK(host_color_offer(0, 0, 19, 0, 1, counts, &source));
    CHECK(host_color_notice(0) && host_color_notice(0)->custom);
    CHECK(host_color_texture(NULL, 0, &source) == &source);
    CHECK(host_color_texture(&source, 1, &source) == &source);
    const RD_TEXTURE *copy = host_color_texture(&source, 0, &source);
    CHECK(copy != &source && ((uint16_t *)copy->texels)[1] == 0xff0c && pixels[1] == 0);
    CHECK(host_color_texture(&source, 0, &source) == copy && renders == 1);
    source.serial++;
    CHECK(host_color_texture(&source, 0, &source) == copy && renders == 2);
    host_color_hide(0);
    CHECK(host_color_texture(&source, 0, &source) == &source);
    CHECK(!host_color_offer(1, 1, 19, 1, 1, counts, &source));
    CHECK(host_color_pending() && releases == 2);
    int index = -1;
    buttons[0] = 1u << ACT_CONFIRM;
    CHECK(host_color_answer(1, &index) == 1 && index == -1);
    buttons[1] = 1u << ACT_BACK;
    CHECK(host_color_answer(1, &index) == 1 && index == -1);
    CHECK(!host_color_pending() && !host_color_notice(1));
    buttons[1] = 0;
    CHECK(host_color_offer(1, 1, 19, 2, 1, counts, &source));
    CHECK(!host_color_pending() && !host_color_original(1,19,2));

    /* A challenger meets the old team. The dummy uses the human's pad. */
    host_color_select_start(1);
    CHECK(!host_color_offer(3, 0, 19, 1, 1, counts, &source));
    CHECK(host_color_notice(1)->controller == 0);
    CHECK(host_color_answer(1, &index) == 1 && index == -1);
    buttons[0] = 0;
    CHECK(host_color_answer(1, &index) == 1);
    buttons[0] = 1u << ACT_CONFIRM;
    CHECK(host_color_answer(1, &index) == 2 && index == 1);
    CHECK(!host_color_pending() && host_color_original(1,19,1));
    CHECK(!host_color_original(0,19,0) && !host_color_original(1,19,0));
    CHECK(!host_color_notice(1)->custom);
    copy = host_color_texture(&source, 1, &source);
    CHECK(copy != &source && ((uint16_t *)copy->texels)[1] == 0xf456);
    host_color_select_start(0);
    CHECK(!host_color_original(1,19,1));

    /* If the first edit copies the second factory color, recover both. */
    changed = 1;
    factory[129] = 0xff0c;
    CHECK(host_color_offer(0, 0, 19, 0, 1, counts, &source));
    CHECK(!host_color_offer(1, 1, 19, 1, 1, counts, &source));
    CHECK(host_color_notice(1)->both && !host_color_original(0,19,0));
    buttons[1] = 1u << ACT_CONFIRM;
    CHECK(host_color_answer(1, &index) == 2);
    CHECK(host_color_original(0,19,0) && host_color_original(1,19,1));
    CHECK(!host_color_notice(0)->custom);

    /* The continuing winner gets the saved look back against a new opponent.
       Repeated matches without another selection retain the current choice. */
    host_color_select_start(1);
    CHECK(!host_color_original(0, 19, 0));
    CHECK(!host_color_offer(1, 1, 19, 1, 1, counts, &source));
    CHECK(host_color_notice(1)->both);

    /* The card has a saved design for 05, but Unlock All only lends the
       factory look. The other player has copied that look into color 01. */
    host_color_select_start(0);
    changed = (1 << 0) | (1 << 4);
    factory[4 * 128 + 1] = 0xff0c;
    CHECK(host_color_offer(0, 0, 19, 4, 0, counts, &source));
    CHECK(!host_color_notice(0)->custom);
    CHECK(!host_color_offer(1, 1, 19, 0, 1, counts, &source));
    CHECK(!host_color_notice(1)->both);
    host_color_select_start(0);
    CHECK(host_color_offer(0, 0, 19, 0, 1, counts, &source));
    CHECK(!host_color_offer(1, 1, 19, 4, 0, counts, &source));
    CHECK(host_color_notice(1)->both);
    /* An unavailable design would be identical. The actual factory color differs. */
    host_color_select_start(0);
    factory[4 * 128 + 1] = 0xf999;
    CHECK(host_color_offer(0, 0, 19, 4, 0, counts, &source));
    CHECK(host_color_offer(1, 1, 19, 0, 1, counts, &source));
    CHECK(!host_color_pending());
    return 0;
}
