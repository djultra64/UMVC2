/* Shared by the Arcade CPU and automatic draft confirmation. */
#include "fighter.h"
#include "team_cpu.h"
#include "team_roster.h"
#include "team_rules.h"

typedef struct {
    int rules, size;
    uint64_t defeated;
} Search;

int team_cpu_size(int rules, unsigned encounter) {
    (void)encounter;
    return rules == RULE_JWONG || rules == RULE_ULTIMATE ? 3 : 0;
}

static int pick_valid(TeamPick pick) {
    return (unsigned)pick.color < 6 && (unsigned)pick.type < 3 && team_fighter(pick.id);
}

/* Shuffle without replacement as each slot is searched. Walking the table
   from a random offset would heavily favor the first choice after a long run
   of ineligible fighters. The RNG is local and independent of backtracking. */
static int search(const Search *s, TeamDraft *draft, TeamVerdict verdict, uint32_t seed, int reused) {
    enum { PICKS = (PL_SERVBOT + 1) * 3 };
    if (!(verdict.sizes & (1 << s->size))) return 0;
    if (draft->count == s->size) return verdict.can_finish;

    uint8_t remaining[PICKS];
    for (int i = 0; i < PICKS; ++i) remaining[i] = (uint8_t)i;
    for (int left = PICKS; left > 0; --left) {
        seed = seed * UINT32_C(1664525) + UINT32_C(1013904223);
        const int index = (int)(((uint64_t)seed * left) >> 32);
        const int n = remaining[index];
        remaining[index] = remaining[left - 1];
        const TeamPick pick = { .id = n / 3, .type = n % 3 };
        const int old = (s->defeated >> pick.id) & 1;
        if (old > reused) continue;
        const TeamVerdict next = team_forecast(s->rules, draft, pick);
        if (!(next.sizes & (1 << s->size))) continue;
        draft->picks[draft->count++] = pick;
        if (search(s, draft, next, seed, reused - old)) return 1;
        --draft->count;
    }
    return 0;
}

static int complete(const Search *s, TeamDraft *draft, uint32_t seed) {
    const TeamVerdict verdict = team_evaluate(s->rules, draft);
    if (!(verdict.sizes & (1 << s->size))) return 0;
    const int missing = s->size - draft->count;
    int fresh = 0;
    for (int id = 0; id <= PL_SERVBOT; ++id) {
        if (!(s->defeated >> id & 1) && team_fighter(id)) ++fresh;
    }
    for (int i = 0; i < draft->count; ++i) {
        if (!(s->defeated >> draft->picks[i].id & 1)) --fresh;
    }
    int reused = missing > fresh ? missing - fresh : 0;
    /* Use the fewest defeated fighters needed to make the whole team legal. */
    for (; reused <= missing; ++reused) {
        if (search(s, draft, verdict, seed, reused)) return 1;
    }
    return 0;
}

int team_cpu_complete(int rules, TeamDraft *draft, int size, uint32_t seed,
                      uint64_t defeated, const TeamPick *focus) {
    if (size != 3 || !team_cpu_size(rules, 0) || !draft ||
        draft->count < 0 || draft->count > size) return 0;
    for (int i = 0; i < draft->count; ++i) {
        if (!pick_valid(draft->picks[i])) return 0;
    }

    const Search s = { rules, size, defeated };
    TeamDraft next = *draft;
    if (focus && draft->count < size && pick_valid(*focus)) {
        next.picks[next.count++] = *focus;
        if (complete(&s, &next, seed)) goto done;
        --next.count;
    }
    if (!complete(&s, &next, seed)) return 0;

done:
    next.ready = 1;
    *draft = next;
    return 1;
}
