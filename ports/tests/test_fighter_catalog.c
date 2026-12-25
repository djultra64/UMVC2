/* Exercise the actual host profiles without the discs or the DC program. */
#include "fighter_art.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

const FighterPictures fighter_cvs2_pictures = {0};
#define FIGHTER(key) \
    extern const FighterDef key##_fighter; \
    const FighterCpu key##_cpu = {0}; \
    void key##_tbl_set(struct PLAYER_WORK* player) { (void)player; }
#include "fighter_catalog.inc"
#undef FIGHTER

static const FighterDef* const catalog[] = {
#define FIGHTER(key) &key##_fighter,
#include "fighter_catalog.inc"
#undef FIGHTER
};

/* Independent of the host profiles. CvS2's pl_spr_x1_tbl controls the body.
   Projectiles and helpers can choose their own square_flag in their init code.
   Record both even when they match. A mixed bank needs a per-sprite rule. */
static const struct {
    const char* key;
    int body_x, body_y, effect_x, effect_y;
} source_scale[] = {
    {"kyosuke", 2, 2, 2, 2},  /* PL25, pshl25 and shl25 */
    {"vega",    2, 2, 2, 2},  /* PL08, shl08 */
    {"yun",     2, 2, 2, 2},  /* PL2C, pshl2c and pls2c */
    {"maki",    2, 2, 2, 2},  /* PL24, shl36_ef */
};

static void contiguous(FighterCrop upper, FighterCrop lower) {
    assert(upper.w && upper.h > 0 && lower.h > 0);
    assert(upper.x == lower.x && upper.w == lower.w);
    assert(upper.y + upper.h == lower.y && lower.y + lower.h == 256);
}

static void portraits(const FighterDef* def) {
    const FighterPortrait* p = def->portrait;
    assert(p && def->face_file);
    contiguous(p->hyper, p->sleeves);
    contiguous(p->win_top, p->win_bottom);
    if (strcmp(def->key, "maki")) return;
    assert(def->id == 63 && p->part == 1 && !strcmp(def->face_file, "PL24_FAC.BIN"));
    /* The ponytail and tonfa hit the source rectangle. The ranking shows
       the whole upper edge even when Maki stands behind a teammate. */
    assert(p->win_top.x < 0 && p->win_top.y < 0 && p->win_edge);
    for (int i = 0; i < 256; i++) {
        assert(p->win_edge(i, 0) <= 0);
        assert(p->win_edge(0, i) <= 0);
    }
    assert(p->win_edge(102, 100) > 2 && p->win_edge(202, 13) > 2);
    /* On PL24, the pupils are near (106,102) and (138,100).
       Centre them even on the smallest HUD cell. The two larger panels
       must contain the entire face and the fingertips below the chin. */
    assert(p->head.x <= 89 && p->head.x + p->head.w >= 153);
    float eyes = (101 - p->head.y) / p->head.h;
    assert(eyes > 0.4f && eyes < 0.55f);
    assert(p->versus.w == -p->versus.h);
    const FighterCrop panels[] = {p->card, p->versus, p->hyper};
    for (int i = 0; i < 3; ++i) {
        FighterCrop c = panels[i];
        assert(c.w < 0 && c.x >= 154 && c.x + c.w <= 82);
        assert(c.y < 55 && c.y + c.h >= 166);
    }
}

int main(void) {
    FighterRoster roster = {0};
    for (size_t i = 0; i < sizeof catalog / sizeof catalog[0]; i++) {
        const FighterDef* def = catalog[i];
        assert(fighter_register(&roster, def));
        portraits(def);
        size_t j = 0;
        while (j < sizeof source_scale / sizeof source_scale[0] && strcmp(def->key, source_scale[j].key)) j++;
        if (j == sizeof source_scale / sizeof source_scale[0]) {
            fprintf(stderr, "Verify the source sprite scale for %s and add it to source_scale\n", def->key);
            return 1;
        }
        assert(source_scale[j].body_x > 0 && source_scale[j].body_y > 0);
        assert(source_scale[j].effect_x > 0 && source_scale[j].effect_y > 0);
        assert(def->pixel.width * source_scale[j].body_y == def->pixel.height * source_scale[j].body_x);
        assert(def->pixel.width * source_scale[j].effect_y == def->pixel.height * source_scale[j].effect_x);
        float body = strcmp(def->key, "kyosuke") == 0 ? 14.0f / 15.0f : 1.0f;
        assert(fighter_sprite_scale(def, 0, 0) == body);
        assert(fighter_sprite_scale(def, 21, 3) == body);
        /* The three kick arcs are positioned on the body. The impact,
           projectiles and partners are drawn independently. */
        for (int n = 0; n <= 40; n++) {
            float arc = n == 20 || n == 31 || n == 36 ? body : 1.0f;
            assert(fighter_sprite_scale(def, 22, n) == arc);
            assert(fighter_sprite_scale(def, 23, n) == 1.0f);
        }
    }
    return 0;
}
