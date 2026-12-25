/* Mirror choices and previews belong to the local display. No change is
   needed to the game's load_color, animation, unlocks or palette memory. */
#include "color_pick.h"
#include "color_display.h"
#include "color_preview.h"
#include "color_store.h"
#include "port_actions.h"
#include "rd.h"
#include <string.h>

extern void input_require_release(int side);

typedef struct {
    ColorNotice info;
    int present, original, design;
} Pick;

typedef struct {
    Pick *pick, *other;
    const signed char *counts;
    const void *object;
    unsigned held;
    const RD_TEXTURE *source;
    uint32_t source_serial;
    RD_TEXTURE texture;
    uint16_t pixels[256 * 256];
    int changed;
} Card;

static Pick picks[6];
static Card cards[2];

void host_color_hide(int side) {
    Card *card = &cards[side];
    card->pick = card->other = NULL;
    card->source = NULL;
    card->object = NULL;
}

void host_color_select_start(unsigned continuing) {
    for (int slot = 0; slot < 6; ++slot) {
        Pick *p = &picks[slot];
        if (!(continuing & (1u << (slot & 1))) || !p->present) {
            *p = (Pick){0};
        } else {
            /* A mirror exception belongs to the previous matchup. Keep the
               winner's resolved number for comparison with the next team. */
            p->original = 0;
            p->info.custom = p->design;
        }
    }
    host_color_hide(0);
    host_color_hide(1);
    color_preview_free();
}

int host_color_has_design(int fighter) {
    for (int i = 0; i < 6; ++i)
        if (color_store_has("A1", fighter, i)) return 1;
    return 0;
}

const ColorNotice *host_color_notice(int side) {
    return cards[side].pick ? &cards[side].pick->info : NULL;
}

static int waiting(int side) {
    return cards[side].pick && cards[side].pick->info.pending;
}

int host_color_pending(void) {
    return waiting(0) || waiting(1);
}

int host_color_original(int side, int fighter, int index) {
    for (int i = side; i < 6; i += 2) {
        const Pick *p = &picks[i];
        if (p->present && p->info.fighter == fighter && p->info.index == index) return p->original;
    }
    return 0;
}

static int has_changes(const uint16_t *base, int banks, int fighter, int index) {
    uint16_t edited[32];
    size_t size = banks * 16 * sizeof *base;
    memcpy(edited, base, size);
    color_store_apply("A1", fighter, index, edited, banks);
    return memcmp(edited, base, size) != 0;
}

int host_color_offer(int slot, int controller, int fighter, int index, int owned,
                     const signed char *counts, const void *object) {
    if ((unsigned)slot >= 6 || (unsigned)index >= 6 || (unsigned)controller > 1)
        return 1;
    int side = slot & 1;
    Card *card = &cards[side];
    Pick *pick = &picks[slot];
    host_color_hide(side);
    *pick = (Pick){0};
    if (!color_preview_load(fighter, counts)) return 1;
    const uint16_t *base = color_preview_factory(0);
    int banks = color_preview_banks();
    if (!base || banks < 1 || banks > 2) return 1;
    int custom = owned && has_changes(base + 128 * index, banks, fighter, index);
    pick->design = custom;
    pick->info = (ColorNotice){fighter, index, controller, custom, 0, 0};
    card->pick = pick;
    card->object = object;
    card->counts = counts;
    for (int i = side ^ 1; i < 6; i += 2) {
        Pick *other = &picks[i];
        if (!other->present || other->info.fighter != fighter) continue;
        /* A borrowed or deliberately restored color is still visible.
           Compare its factory values, even if the file has a design for it. */
        unsigned designs = custom ? 1u << index : 0;
        if (other->info.custom) designs |= 1u << other->info.index;
        if (!host_color_clash(fighter, other->info.index, index, banks, base, designs)) continue;
        pick->info.pending = 1;
        /* The first design can itself be a copy of this factory color. */
        pick->info.both = !custom;
        card->other = other;
        card->held = host_team_buttons(controller);
        input_require_release(controller);
        return 0;
    }
    pick->present = 1;
    return 1;
}

static void use_original(Pick *pick, int side) {
    pick->original = 1;
    pick->info.custom = 0;
    if (cards[side].pick == pick) cards[side].source = NULL;
}

int host_color_answer(int side, int *index) {
    if (!waiting(side)) return 0;
    Card *card = &cards[side];
    Pick *pick = card->pick;
    int pad = pick->info.controller;
    unsigned down = host_team_buttons(pad);
    unsigned on = down & ~card->held;
    card->held = down;
    if (!(on & ((1u << ACT_CONFIRM) | (1u << ACT_BACK)))) return 1;
    input_require_release(pad);
    if (on & (1u << ACT_BACK)) {
        host_color_hide(side);
        *pick = (Pick){0};
        return 1;
    }
    if (pick->info.both) use_original(card->other, side ^ 1);
    use_original(pick, side);
    pick->info.pending = 0;
    pick->present = 1;
    *index = pick->info.index;
    return 2;
}

/* Only the two native side objects sample these private, untwiddled textures.
   Reuse the game's UVs, mirror, lighting and fade. The original source can be
   reloaded asynchronously when both players move on the same frame. */
const RD_TEXTURE *host_color_texture(const void *object, int side, const RD_TEXTURE *source) {
    Card *card = &cards[side];
    if (!card->pick || !object || object != card->object || !source || !source->texels ||
        source->format != RD_ARGB1555 || source->width != 256 || source->height != 256 ||
        source->levels || (source->unpack && source->unpacked != sizeof card->pixels))
        return source;
    if (card->source != source || card->source_serial != source->serial) {
        card->source = source;
        card->source_serial = source->serial;
        card->changed = 0;
        const ColorNotice *p = &card->pick->info;
        if (!color_preview_load(p->fighter, card->counts)) return source;
        const uint16_t *base = color_preview_factory(p->index);
        if (!base) return source;
        int banks = color_preview_banks();
        uint16_t body[32];
        memcpy(body, base, banks * 16 * sizeof *body);
        if (p->custom) color_store_apply("A1", p->fighter, p->index, body, banks);
        RD_TEXTURE *out = &card->texture;
        uint32_t serial = out->serial + 1;
        *out = (RD_TEXTURE){.width = 256, .height = 256, .format = RD_ARGB1555,
                            .texels = card->pixels, .serial = serial};
        if (source->unpack) source->unpack(source, out);
        else memcpy(card->pixels, source->texels, sizeof card->pixels);
        card->changed = color_preview_recolor(card->pixels, body);
    }
    return card->changed ? &card->texture : source;
}
