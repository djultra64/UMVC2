#include "fighter_roster.h"
#include <string.h>

const FighterPlace* fighter_place(int id) {
#define CELL(id, col, row, ...) [id - FIGHTER_FIRST] = {col, row},
    static const FighterPlace places[FIGHTER_EXTRA_CAPACITY] = { FIGHTER_PLACES(CELL) };
#undef CELL
    return fighter_extra(id) ? &places[id - FIGHTER_FIRST] : NULL;
}

const FighterDef* fighter_find(const FighterRoster* r, int id) {
    return fighter_extra(id) ? r->by_slot[id - FIGHTER_FIRST] : NULL;
}

int fighter_register(FighterRoster* r, const FighterDef* def) {
    if (!def || !fighter_extra(def->id) || !def->key || !*def->key || strchr(def->key, ':') ||
        !def->name || !*def->name || !def->build || !def->install || !def->lines || def->lines > 8 ||
        !def->pixel.width || !def->pixel.height || def->assist > 2 || !def->defense || fighter_find(r, def->id)) return 0;
    const FighterSound* sound = def->sound;
    if (sound && (!sound->file || !*sound->file || !sound->row || !sound->event ||
                  !sound->voice || !sound->decode)) return 0;
    for (int i = 0; i < 3; ++i) {
        /* sel_light.c indexes a 13-entry UV table directly. */
        if (def->glow[i] < 0 || def->glow[i] >= 13) return 0;
        if (!def->files[i].name || !*def->files[i].name || def->files[i].size <= 0) return 0;
    }
    for (int i = 0; i < FIGHTER_EXTRA_CAPACITY; ++i) {
        if (r->by_slot[i] && !strcmp(r->by_slot[i]->key, def->key)) return 0;
    }
    r->by_slot[def->id - FIGHTER_FIRST] = def;
    r->registered |= fighter_bit(def->id);
    return 1;
}

unsigned fighter_enabled(const FighterRoster* r, unsigned ready, int local, int ultimate) {
    return local && ultimate ? r->registered & ready : 0;
}

int host_fighter_at(unsigned mask, int col, int row) {
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        const FighterPlace* p = fighter_place(id);
        if ((mask & fighter_bit(id)) && p->col == col && p->row == row) return id;
    }
    return -1;
}

/* Test-only input. "key" selects P1 point, "key:0,3" explicit work numbers.
   A typo or an unavailable fighter leaves the real selection unchanged. */
int fighter_override(const FighterRoster* r, unsigned mask, const char* spec, int work, int current) {
    if (!spec || work < 0 || work >= FIGHTER_WORKS) return current;
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        const FighterDef* def = fighter_find(r, id);
        if (!def || !(mask & fighter_bit(id))) continue;
        size_t n = strlen(def->key);
        if (strncmp(spec, def->key, n)) continue;
        const char* p = spec + n;
        if (!*p) return work == 0 ? id : current;
        if (*p++ != ':') continue;
        int pick = 0;
        for (;;) {
            if (*p < '0' || *p >= '0' + FIGHTER_WORKS) return current;
            if (*p++ - '0' == work) pick = 1;
            if (!*p) return pick ? id : current;
            if (*p++ != ',') return current;
        }
    }
    return current;
}
