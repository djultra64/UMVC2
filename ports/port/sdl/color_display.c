#include "color_display.h"

#include "color_store.h"
#include "team_roster.h"

#include <string.h>

enum {
    PLAYER_SLOTS = 6,
    COLOR_COUNT = 6,
    BANK_SIZE = 16,
    SLOT_BANKS = 8,
    FIRST_SLOT_BANK = 16,
    BODY_BANKS = 2,
    PALETTE_SIZE = 1024,
    ALPHA_MASK = 0xf000
};

typedef struct {
    uint16_t factory[BANK_SIZE], edited[BANK_SIZE];
    uint16_t dim_factory[BANK_SIZE], dim_edited[BANK_SIZE];
    int active;
} DisplayBank;

static DisplayBank slots[PLAYER_SLOTS][BODY_BANKS], shine[PLAYER_SLOTS];
static const char profile[] = "A1";

/* col_send in sprite.c halves each RGB channel separately and retains alpha. */
static uint16_t dimmed(uint16_t color) {
    return (uint16_t)((color & ALPHA_MASK) | ((color >> 1) & 0x0777));
}

static int valid_palette(int fighter, int index, int banks) {
    return (unsigned)index < COLOR_COUNT && banks >= 1 && banks <= BODY_BANKS && team_fighter(fighter);
}

void host_color_clear(void) {
    memset(slots, 0, sizeof slots);
    memset(shine, 0, sizeof shine);
}

static void cache_row(DisplayBank *row, const uint16_t *base, const uint16_t *design) {
    memcpy(row->factory, base, sizeof row->factory);
    memcpy(row->edited, design, sizeof row->edited);
    for (int i = 0; i < BANK_SIZE; ++i) {
        row->dim_factory[i] = dimmed(base[i]);
        row->dim_edited[i] = dimmed(design[i]);
    }
    row->active = 1;
}

void host_color_slot(int slot, int fighter, int index, int banks, const uint16_t *factory, int original) {
    if ((unsigned)slot >= PLAYER_SLOTS)
        return;
    DisplayBank *rows = slots[slot];
    memset(rows, 0, sizeof slots[slot]);
    shine[slot].active = 0;
    if (original || !factory || !valid_palette(fighter, index, banks) || !color_store_has(profile, fighter, index))
        return;

    uint16_t edited[BODY_BANKS * BANK_SIZE];
    memcpy(edited, factory, (size_t)banks * sizeof rows[0].factory);
    color_store_apply(profile, fighter, index, edited, banks);
    for (int bank = 0; bank < banks; ++bank) {
        DisplayBank *row = &rows[bank];
        const uint16_t *base = factory + bank * BANK_SIZE;
        const uint16_t *design = edited + bank * BANK_SIZE;
        if (memcmp(base, design, sizeof row->factory) == 0)
            continue;
        cache_row(row, base, design);
    }
}

/* Silver Samurai cycles the first body row even while standing still.
   Carry each original shade's change in brightness into the matching edited
   swatch. Unedited shades, transparency and unrelated effect rows stay raw. */
void host_color_shine(int slot, const uint16_t *animated) {
    if ((unsigned)slot >= PLAYER_SLOTS || !animated || !slots[slot][0].active) return;
    const DisplayBank *row = &slots[slot][0];
    uint16_t design[BANK_SIZE];
    memcpy(design, animated, sizeof design);
    for (int i = 1; i < BANK_SIZE; ++i) {
        if (!(animated[i] & ALPHA_MASK) || row->factory[i] == row->edited[i]) continue;
        unsigned color = animated[i] & ALPHA_MASK;
        for (int shift = 0; shift < 12; shift += 4) {
            int v = ((animated[i] >> shift) & 15) + ((row->edited[i] >> shift) & 15)
                    - ((row->factory[i] >> shift) & 15);
            color |= (unsigned)(v < 0 ? 0 : v > 15 ? 15 : v) << shift;
        }
        design[i] = (uint16_t)color;
    }
    cache_row(&shine[slot], animated, design);
}

static const uint16_t *edited_row(const DisplayBank *row, const uint16_t *raw) {
    if (!row->active)
        return NULL;
    if (memcmp(raw, row->factory, sizeof row->factory) == 0)
        return row->edited;
    if (memcmp(raw, row->dim_factory, sizeof row->dim_factory) == 0)
        return row->dim_edited;
    return NULL;
}

int host_color_render(uint16_t *dest, const uint16_t *raw) {
    if (!dest || !raw || dest == raw)
        return 0;
    int changed = 0;
    for (int slot = 0; slot < PLAYER_SLOTS; ++slot) {
        int offset = (FIRST_SLOT_BANK + SLOT_BANKS * slot) * BANK_SIZE;
        for (int bank = 0; bank < BODY_BANKS; ++bank, offset += BANK_SIZE) {
            const DisplayBank *row = &slots[slot][bank];
            const uint16_t *design = edited_row(row, raw + offset);
            if (!design && bank == 0) design = edited_row(&shine[slot], raw + offset);
            if (!design || memcmp(raw + offset, design, sizeof row->edited) == 0)
                continue;
            if (!changed) {
                memcpy(dest, raw, PALETTE_SIZE * sizeof *dest);
                changed = 1;
            }
            memcpy(dest + offset, design, sizeof row->edited);
        }
    }
    return changed;
}

int host_color_clash(int fighter, int first, int second, int banks,
                     const uint16_t *factory_base, unsigned designs) {
    if (!factory_base || first == second || (unsigned)second >= COLOR_COUNT ||
        !valid_palette(fighter, first, banks))
        return 0;
    int use_a = (designs & (1u << first)) && color_store_has(profile, fighter, first);
    int use_b = (designs & (1u << second)) && color_store_has(profile, fighter, second);
    if (!use_a && !use_b)
        return 0;

    uint16_t a[BODY_BANKS * BANK_SIZE], b[BODY_BANKS * BANK_SIZE];
    size_t size = (size_t)banks * BANK_SIZE * sizeof *a;
    memcpy(a, factory_base + first * SLOT_BANKS * BANK_SIZE, size);
    memcpy(b, factory_base + second * SLOT_BANKS * BANK_SIZE, size);
    if (use_a) color_store_apply(profile, fighter, first, a, banks);
    if (use_b) color_store_apply(profile, fighter, second, b, banks);
    for (int bank = 0; bank < banks; ++bank) {
        for (int i = bank * BANK_SIZE + 1; i < (bank + 1) * BANK_SIZE; ++i) {
            if (((a[i] | b[i]) & ALPHA_MASK) && a[i] != b[i])
                return 0;
        }
    }
    return 1;
}
