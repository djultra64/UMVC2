/* Synthetic fighters only. Exercise simultaneous registration, selection and
   the boundary with the two unmodified 32-bit masks of the original game. */
#include "fighter_roster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int invoked;
static void install_a(struct PLAYER_WORK* work) { (void)work; invoked = 1; }
static void install_b(struct PLAYER_WORK* work) { (void)work; invoked = 2; }
static int convert(const FighterSrc* s, uint8_t* out, size_t cap, FighterStats* st, char* err, size_t n) {
    (void)s; (void)out; (void)cap; (void)st; (void)err; (void)n;
    return 0;
}

int main(void) {
    FighterRoster r = {0};
    FighterDef a = {.id = 59, .key = "one", .name = "ONE", .install = install_a, .build = convert,
                    .files = {{"a", 1}, {"b", 2}, {"c", 3}}, .lines = 6, .defense = 33};
    /* A future profile must specify its source pixel geometry. */
    assert(!fighter_register(&r, &a));
    a.pixel.width = 1;
    assert(!fighter_register(&r, &a));
    a.pixel.height = 1;
    FighterDef b = a;
    b.id = 66;
    b.key = "two";
    b.name = "TWO";
    b.install = install_b;
    b.defense = 37;
    b.pixel.height = 2;
    assert(fighter_register(&r, &a));
    assert(fighter_register(&r, &b));
    assert(fighter_pixel_aspect(fighter_find(&r, 59)) == 1.0f);
    assert(fighter_pixel_aspect(fighter_find(&r, 66)) == 0.5f);
    assert(!fighter_register(&r, &a));
    FighterDef invalid = b;
    invalid.id = 0;
    invalid.key = "third";
    assert(!fighter_register(&r, &invalid));
    invalid.id = 67;
    assert(!fighter_register(&r, &invalid));
    invalid.id = 64;
    invalid.key = "one";
    assert(!fighter_register(&r, &invalid));
    invalid.key = "third";
    invalid.pixel.width = 0;
    assert(!fighter_register(&r, &invalid));
    invalid.pixel.width = 1;
    invalid.install = NULL;
    assert(!fighter_register(&r, &invalid));
    invalid.install = install_b;
    invalid.glow[2] = -1;
    assert(!fighter_register(&r, &invalid));
    invalid.glow[2] = 13;
    assert(!fighter_register(&r, &invalid));
    invalid.glow[2] = 12;
    invalid.defense = 0;
    assert(!fighter_register(&r, &invalid));
    invalid.defense = 32;
    FighterSound incomplete = {.file = "voice"};
    invalid.sound = &incomplete;
    assert(!fighter_register(&r, &invalid));
    invalid.sound = NULL;
    invalid.assist = 3;
    assert(!fighter_register(&r, &invalid));
    assert(!fighter_find(&r, -1) && !fighter_find(&r, 0) && !fighter_find(&r, 64));
    assert(fighter_find(&r, 59)->defense == 33 && fighter_find(&r, 66)->defense == 37);
    fighter_find(&r, 59)->install(NULL);
    assert(invoked == 1);
    fighter_find(&r, 66)->install(NULL);
    assert(invoked == 2);
    unsigned mask = fighter_bit(59) | fighter_bit(66);
    assert(fighter_bit(-1) == 0 && fighter_bit(58) == 0 && fighter_bit(67) == 0);
    assert(fighter_enabled(&r, mask, 0, 1) == 0);
    assert(fighter_enabled(&r, mask, 1, 0) == 0);
    assert(fighter_enabled(&r, ~0u, 1, 1) == mask);
    assert(fighter_enabled(&r, fighter_bit(66), 1, 1) == fighter_bit(66));
    assert(host_fighter_at(mask, 0, 1) == 59 && host_fighter_at(mask, 7, 7) == 66);
    assert(host_fighter_at(mask, 1, 1) == -1 && host_fighter_at(0, 0, 1) == -1);
    assert(fighter_override(&r, mask, "two:0,3", 0, 39) == 66);
    assert(fighter_override(&r, mask, "two:0,3", 1, 39) == 39);
    assert(fighter_override(&r, mask, "one", 0, 19) == 59);
    assert(fighter_override(&r, mask, "one", 2, 0) == 0);
    assert(fighter_override(&r, 0, "one", 0, 19) == 19);
    assert(fighter_override(&r, mask, "one:13", 1, 39) == 39);
    assert(fighter_override(&r, mask, "onefake", 0, 19) == 19);
    unsigned slots = 0;
    for (int i = 0; i < 64; ++i) {
        int id = fighter_draw_id(i);
        if (fighter_extra(id)) {
            assert(!(slots & fighter_bit(id)));
            slots |= fighter_bit(id);
        } else assert(i == id && !(id >= 24 && id <= 26));
    }
    assert(slots == 255);
    /* The first six bits of the input timing must be able to reach any
       opening opponent from the same program startup. */
    uint64_t openers = 0;
    for (unsigned frame = 0; frame < 64; ++frame) {
        int ticket = fighter_opening_ticket(49, frame, 0);
        assert(ticket >= 0 && ticket < 64);
        openers |= UINT64_C(1) << ticket;
    }
    assert(openers == UINT64_MAX);
    for (unsigned member = 0; member < 3; ++member) {
        uint64_t row = 0;
        for (int i = 0; i < 64; ++i)
            row |= UINT64_C(1) << fighter_opening_ticket(i, 637, member);
        assert(row == UINT64_MAX);
    }
    for (int id = FIGHTER_FIRST; id < FIGHTER_END; ++id) {
        assert(fighter_ticket(id) < 64 && fighter_draw_id(fighter_ticket(id)) == id);
        assert(fighter_gauge_part(id, 1) == 0);
        const FighterPlace* p = fighter_place(id);
        assert(p && (p->col == 0 || p->col == 7) && (p->row < 2 || p->row >= 6));
        assert(host_fighter_at(slots, p->col, p->row) == id);
    }
    for (int id = 0; id < FIGHTER_FIRST; ++id) {
        int alt = id == 16 || id == 28 || id == 30 || id == 31 || id == 33 || id == 38 || id == 58;
        assert(fighter_gauge_part(id, 0) == 0 && fighter_gauge_part(id, 1) == (alt ? 3 : 0));
    }
    puts("fighter_roster ok");
}
