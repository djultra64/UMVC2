/* A local draft. Game palettes, unlocks and the VMU are never edited here. */
#include <string.h>
#include "color_editor.h"
#include "color_preview.h"
#include "color_store.h"

enum { RETURN_TO_LIST = -1 };
enum { MOVE = 1, ACCEPT, BACK, ERROR_SOUND };
#define BIT(a) (1u << (a))
#define OK (BIT(ACT_CONFIRM) | BIT(ACT_START) | BIT(ACT_APPLY))
#define CANCEL (BIT(ACT_BACK) | BIT(ACT_EDITOR_BACK))
#define DIRS (BIT(ACT_UP) | BIT(ACT_DOWN) | BIT(ACT_LEFT) | BIT(ACT_RIGHT))

static const int pick_color[6] = {0, 2, 4, 1, 3, 5};
static const char locked[] = "UNLOCK COLORS 05 AND 06 IN SECRET FACTOR.";

int editor_action(int index) {
    for (int i = 0; i < 6; ++i)
        if (pick_color[i] == index) return ACT_B1 + i;
    return -1;
}

int editor_unlocked(const ColorEditor *e, int index) {
    return (unsigned)index < 6 && (unsigned)e->fighter < 59 &&
           (index < 4 || (e->owned[e->fighter >> 5] & (1u << (e->fighter & 31))));
}

int editor_dirty(const ColorEditor *e) {
    return memcmp(e->saved, e->draft, sizeof e->draft) != 0;
}

int editor_offset(const ColorEditor *e) {
    return e->bank * 16 + e->swatch;
}

static void message(ColorEditor *e, const char *notice) {
    e->notice = notice;
    e->timeout = 150;
}

static int reject(ColorEditor *e, const char *reason) {
    message(e, reason);
    return ERROR_SOUND;
}

void editor_open(ColorEditor *e, const signed char grid[8][8], const signed char *counts,
                 uint32_t low, uint32_t high) {
    *e = (ColorEditor){.screen = COLOR_ROSTER, .grid = grid, .counts = counts,
                       .owned = {low, high}, .x = 2, .y = 2, .fighter = grid[2][2],
                       .held = ~0u};
}

static int open_color(ColorEditor *e, int index) {
    if (!editor_unlocked(e, index)) return reject(e, locked);
    if (!color_preview_load(e->fighter, e->counts)) return reject(e, "CANNOT READ THIS FIGHTER FROM THE DISC.");
    int banks = color_preview_banks();
    const uint16_t *factory = color_preview_factory(index);
    if (!factory || banks < 1 || banks > 2) return reject(e, "PALETTE UNAVAILABLE.");
    memset(e->factory, 0, sizeof e->factory);
    memcpy(e->factory, factory, banks * 16 * sizeof *factory);
    memcpy(e->saved, e->factory, sizeof e->saved);
    color_store_apply("A1", e->fighter, index, e->saved, banks);
    memcpy(e->draft, e->saved, sizeof e->draft);
    e->index = index;
    e->banks = banks;
    e->bank = e->channel = e->depth = e->tool = 0;
    e->swatch = 1;
    e->row = ROW_FIRST;
    e->screen = COLOR_EDIT;
    e->notice = NULL;
    return ACCEPT;
}

static int save(ColorEditor *e) {
    if (!editor_dirty(e)) {
        message(e, "NO UNSAVED CHANGES.");
        return ACCEPT;
    }
    if (!color_store_save("A1", e->fighter, e->index, e->factory, e->draft, e->banks))
        return reject(e, "SAVE FAILED. CHECK UMVC2_COLORS.JSON AND RETRY.");
    memcpy(e->saved, e->draft, sizeof e->saved);
    message(e, color_store_has("A1", e->fighter, e->index) ? "DESIGN SAVED." : "ORIGINAL COLORS RESTORED.");
    return ACCEPT;
}

static int leave(ColorEditor *e) {
    if (e->target >= 0) return open_color(e, e->target);
    e->screen = COLOR_LIST;
    e->depth = 0;
    e->comparing = 0;
    memcpy(e->draft, e->saved, sizeof e->draft);
    return BACK;
}

static int request(ColorEditor *e, int target) {
    if (target == e->index) {
        e->screen = COLOR_EDIT;
        return ACCEPT;
    }
    if (target >= 0 && !editor_unlocked(e, target)) return reject(e, locked);
    e->target = target;
    if (!editor_dirty(e)) return leave(e);
    e->answer = LEAVE_KEEP;
    e->screen = COLOR_LEAVE;
    return ACCEPT;
}

static void remember(ColorEditor *e) {
    if (e->depth == COLOR_HISTORY) {
        --e->depth;
        memmove(e->history, e->history + 1, e->depth * sizeof e->history[0]);
    }
    ColorSnapshot *old = &e->history[e->depth++];
    memcpy(old->colors, e->draft, sizeof e->draft);
    old->swatch = e->swatch;
    old->bank = e->bank;
}

static int tool(ColorEditor *e, int id) {
    uint16_t *value = &e->draft[editor_offset(e)];
    /* Let the cursor pick any source or destination after entering the tool
       row. Traversing the grid to get there can change the current swatch. */
    if ((id == TOOL_COPY || id == TOOL_PASTE) && e->screen != COLOR_TRANSFER) {
        if (id == TOOL_PASTE && !e->copied) return reject(e, "COPY A SHADE FIRST.");
        e->screen = COLOR_TRANSFER;
        e->row = ROW_FIRST + (e->swatch - 1) / 5;
        return ACCEPT;
    }
    switch (id) {
    case TOOL_SAVE: return save(e);
    case TOOL_COMPARE:
        e->screen = COLOR_COMPARE;
        return ACCEPT;
    case TOOL_COPY:
        if (!(*value & 0xF000)) return reject(e, "TRANSPARENT SWATCH.");
        e->copied = 1;
        e->clipboard = *value & 0xFFF;
        message(e, "SHADE COPIED. CHOOSE A SWATCH AND PASTE.");
        break;
    case TOOL_PASTE:
        if (!(*value & 0xF000)) return reject(e, "TRANSPARENT SWATCH.");
        if ((*value & 0xFFF) != e->clipboard) {
            remember(e);
            *value = (*value & 0xF000) | e->clipboard;
        }
        message(e, "SHADE PASTED.");
        break;
    case TOOL_UNDO: {
        if (!e->depth) return reject(e, "NOTHING TO UNDO.");
        ColorSnapshot *old = &e->history[--e->depth];
        memcpy(e->draft, old->colors, sizeof e->draft);
        e->bank = old->bank;
        e->swatch = old->swatch;
        message(e, "CHANGE UNDONE.");
        break;
    }
    case TOOL_RESTORE:
        if (memcmp(e->draft, e->factory, sizeof e->draft)) {
            remember(e);
            memcpy(e->draft, e->factory, sizeof e->draft);
        }
        message(e, "ORIGINAL IN DRAFT. SAVE TO REMOVE THIS DESIGN.");
        break;
    }
    e->screen = COLOR_EDIT;
    e->row = ROW_FIRST + (e->swatch - 1) / 5;
    return ACCEPT;
}

static int adjust(ColorEditor *e, unsigned on, int dx, int dy) {
    uint16_t *value = &e->draft[editor_offset(e)];
    if (on & CANCEL) {
        *value = e->before;
        e->screen = COLOR_EDIT;
        return BACK;
    }
    if (on & OK) {
        if (*value != e->before) {
            remember(e);
            e->history[e->depth - 1].colors[editor_offset(e)] = e->before;
        }
        e->screen = COLOR_EDIT;
        return ACCEPT;
    }
    if (dy) e->channel = (e->channel + dy + 4) % 4;
    else if (dx) {
        for (int i = 0; i < 3; ++i) {
            if (e->channel != 3 && e->channel != i) continue;
            int shift = 8 - 4 * i, v = ((*value >> shift) & 15) + dx;
            if (v >= 0 && v <= 15) *value = (*value & ~(15 << shift)) | (v << shift);
        }
    }
    return dx || dy ? MOVE : 0;
}

static int roster(ColorEditor *e, unsigned on, int dx, int dy) {
    if (on & CANCEL) {
        e->screen = e->screen == COLOR_LIST ? COLOR_ROSTER : COLOR_CLOSED;
        return BACK;
    }
    if (e->screen == COLOR_LIST) {
        if (on & OK) return open_color(e, e->index);
        if (!dy) return 0;
        e->index = (e->index + dy + 6) % 6;
        return MOVE;
    }
    if (on & OK) {
        e->screen = COLOR_LIST;
        return ACCEPT;
    }
    if (!dx && !dy) return 0;
    for (int i = 0; i < 8; ++i) {
        e->x = (e->x + dx + 8) % 8;
        e->y = (e->y + dy + 8) % 8;
        int id = e->grid[e->y][e->x];
        if (id < 0) continue;
        e->fighter = id;
        e->index = 0;
        e->notice = NULL;
        break;
    }
    return MOVE;
}

static int edit(ColorEditor *e, unsigned on, int dx, int dy) {
    int apply = (on & OK) != 0;
    int transfer = e->screen == COLOR_TRANSFER;
    if (on & CANCEL) {
        if (!transfer) return request(e, RETURN_TO_LIST);
        e->screen = COLOR_EDIT;
        return BACK;
    }
    if (!apply && !transfer) {
        if (on & BIT(ACT_SAVE)) return save(e);
        if (on & BIT(ACT_UNDO)) return tool(e, TOOL_UNDO);
        if (on & BIT(ACT_RULES)) {
            e->row = e->row == ROW_TOOLS ? ROW_FIRST + (e->swatch - 1) / 5 : ROW_TOOLS;
            return MOVE;
        }
    }
    if ((!apply && !transfer && (on & BIT(ACT_CHANGE_COLOR))) || (e->row == ROW_COLOR && (dx || apply))) {
        e->screen = COLOR_SWITCH;
        e->target = (e->index + dx + 6) % 6;
        return ACCEPT;
    }
    if (dy) {
        do e->row = (e->row + dy + ROW_COUNT) % ROW_COUNT;
        while ((e->row == ROW_BANK && e->banks == 1) ||
               (transfer && (e->row == ROW_COLOR || e->row == ROW_TOOLS)));
        if (e->row >= ROW_FIRST && e->row <= ROW_LAST)
            e->swatch = (e->row - ROW_FIRST) * 5 + (e->swatch - 1) % 5 + 1;
        return MOVE;
    }
    if (!dx && !apply) return 0;
    if (e->row == ROW_TOOLS) {
        if (apply) return tool(e, e->tool);
        e->tool = (e->tool + dx + TOOL_COUNT) % TOOL_COUNT;
    } else if (e->row == ROW_BANK) {
        e->bank ^= 1;
    } else if (apply) {
        if (transfer) return tool(e, e->tool);
        e->before = e->draft[editor_offset(e)];
        if (!(e->before & 0xF000)) return reject(e, "TRANSPARENT SWATCH.");
        e->screen = COLOR_RGB;
        e->channel = 0;
        return ACCEPT;
    } else {
        e->swatch = (e->row - ROW_FIRST) * 5 + (e->swatch - 1 + dx + 5) % 5 + 1;
    }
    return MOVE;
}

/* Track each controller independently. A newly pressed key takes over,
   while a key left down by the other player cannot repeat into the draft. */
int editor_players(ColorEditor *e, unsigned p1, unsigned p2, int last, int *player) {
    unsigned keys[2] = {p1, p2};
    int first = (p1 & ~e->previous[0]) != 0;
    int second = (p2 & ~e->previous[1]) != 0;
    int active = *player;
    if (first != second) active = second;
    else if (first || !(p1 | p2)) active = last;
    if (active != *player) {
        e->held = e->previous[active];
        e->repeat = 0;
        *player = active;
    }
    e->previous[0] = p1;
    e->previous[1] = p2;
    return editor_step(e, keys[active]);
}

int editor_step(ColorEditor *e, unsigned keys) {
    unsigned on = keys & ~e->held;
    if ((keys & DIRS) && (e->held & DIRS) == (keys & DIRS)) {
        if (++e->repeat >= 18 && (e->repeat - 18) % 4 == 0) on |= keys & DIRS;
    } else e->repeat = 0;
    e->held = keys;
    e->comparing = (e->screen == COLOR_EDIT || e->screen == COLOR_RGB) &&
                   !(keys & (OK | CANCEL)) && (keys & BIT(ACT_COMPARE));
    if (e->timeout > 0 && --e->timeout == 0) e->notice = NULL;
    if (!on || e->screen == COLOR_CLOSED) return 0;
    if (on & ~BIT(ACT_COMPARE)) e->notice = NULL;
    int dy = !!(on & BIT(ACT_DOWN)) - !!(on & BIT(ACT_UP));
    int dx = dy ? 0 : !!(on & BIT(ACT_RIGHT)) - !!(on & BIT(ACT_LEFT));
    switch (e->screen) {
    case COLOR_ROSTER:
    case COLOR_LIST: return roster(e, on, dx, dy);
    case COLOR_TRANSFER:
    case COLOR_EDIT: return edit(e, on, dx, dy);
    case COLOR_RGB: return adjust(e, on, dx, dy);
    case COLOR_COMPARE:
        if (!(on & (OK | CANCEL))) return 0;
        e->screen = COLOR_EDIT;
        return BACK;
    case COLOR_SWITCH:
    case COLOR_LEAVE:
        if (on & CANCEL) {
            e->screen = COLOR_EDIT;
            return BACK;
        }
        if (on & OK) {
            if (e->screen == COLOR_SWITCH) return request(e, e->target);
            if (e->answer == LEAVE_KEEP) {
                e->screen = COLOR_EDIT;
                return BACK;
            }
            if (e->answer == LEAVE_SAVE && save(e) == ERROR_SOUND) return ERROR_SOUND;
            return leave(e);
        }
        if (e->screen == COLOR_SWITCH) e->target = (e->target + dx + 6) % 6;
        else e->answer = (e->answer + dy + LEAVE_COUNT) % LEAVE_COUNT;
        return dx || dy ? MOVE : 0;
    default: return 0;
    }
}
