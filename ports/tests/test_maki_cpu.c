/* Maki's Arcade orders obey the player's limits. No game files are required. */
#include "maki_cpu.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int scripted(const uint8_t* s) {
    return s[0] == 17 ? s[1] : s[0] == 11 && s[2] == 17 ? s[3] : -1;
}

static void scripts(void) {
    uint8_t code[FC_COUNT][16];
    memset(code, 0xee, sizeof code);
    maki_cpu_scripts(code);
    for (int i = 0; i < FC_COUNT; ++i) {
        int move = scripted(code[i]), end = 0;
        int own = i == FC_SHOT || i == FC_RUSH || i == FC_HOP || i == FC_RISE || i == FC_COUNTER || i == FC_ANTI_AIR ||
                  i == FC_HYPER_SHOT || i == FC_HYPER_RISE || i == FC_HYPER_KICK || i == FC_FINISH;
        if (!own) { assert(code[i][0] == 0xee && code[i][15] == 0xee); continue; }
        /* Walk the list by the size of its commands: it must reach an end. */
        for (int at = 0; at < 16 && !end;) {
            int c = code[i][at];
            assert(c == 17 || c == 11 || c == 4 || c == 6 || c == 7 || c == 3 || c == 8 || c == 9);
            end = c == 3 || c == 8;
            at += c == 17 ? 6 : c == 11 || c == 4 ? 2 : 1;
        }
        assert(end);
        if (move >= 0) {
            const uint8_t* s = code[i] + (i == FC_COUNTER ? 2 : 0);
            MakiContext c = {.ground = 1, .special = 1, .hyper = 1, .bars = 3, .vital = 1};
            assert(s[3] == maki_is_kick(move));
            assert(maki_cpu_command(move, s[4], &c).move == move);
        }
    }
    assert(scripted(code[FC_FINISH]) == MK_RAKUYO3 && maki_hyper_cost(MK_RAKUYO3) == 3);
}

static void orders(void) {
    for (int bits = 0; bits < 64; ++bits) {
        for (int bars = 0; bars <= 5; ++bars) {
            for (int move = -2; move < 127; ++move) {
                for (int level = -1; level < 5; ++level) {
                    MakiContext c = {.ground = bits & 1, .special = bits >> 1 & 1, .hyper = bits >> 2 & 1,
                                     .bars = (uint8_t)bars, .wall = bits >> 3 & 1, .vital = bits >> 4 & 1,
                                     .run = (uint8_t)(bits >> 5 ? 1 + (bits & 1) : 0)};
                    MakiCommand r = maki_cpu_command(move, level, &c);
                    if (r.move < 0) continue;
                    assert(r.level >= 0 && r.level <= 2);
                    if (c.run) {
                        assert(r.move == (c.run == MK_RUN_FORWARD ? MK_SAKA : MK_HAYAGAKE));
                    } else if (maki_is_hyper(r.move)) {
                        assert(c.hyper && maki_hyper_cost(r.move) <= bars && r.level == maki_hyper_cost(r.move) - 1);
                        assert(maki_hyper_base(r.move) == maki_hyper_base(move));
                        assert(c.ground || maki_hyper_base(r.move) == MK_RAKUYO);
                    } else {
                        assert(r.move == move && c.special);
                        assert(r.move != MK_REPPU || (c.vital && c.ground));
                        assert((r.move != MK_HASSOU && r.move != MK_HASSOU_P) || (c.wall && !c.ground));
                        assert(r.move != MK_TENGU || !c.ground);
                        assert(r.move != MK_TAUNT && r.move != MK_COUNTER && r.move != MK_SNAP);
                    }
                }
            }
        }
    }
}

static void decisions(void) {
    FighterCpu cpu = {.close = 110, .reach = 236, .grab = 92, .finisher_cost = 3, .rise_min_health = MK_CPU_LIFE + 1};
    FighterSituation air = {.distance = 70, .health = MK_CPU_LIFE, .airborne = 1};
    assert(fighter_cpu_choose(&cpu, &air, 0) == FC_LAUNCH);
    ++air.health;
    assert(fighter_cpu_choose(&cpu, &air, 0) == FC_RISE);
    unsigned seen = 0;
    for (int health = 1; health <= 144; health += 7) {
        for (int distance = 20; distance < 500; distance += 12) {
            for (int bits = 0; bits < 4; ++bits) {
                for (unsigned roll = 0; roll < 32; ++roll) {
                    FighterSituation s = {.distance = distance, .level = 7, .health = health, .bars = bits & 1 ? 3 : 0,
                                          .airborne = bits >> 1};
                    int t = fighter_cpu_choose(&cpu, &s, roll);
                    assert(t >= 0 && t < FC_COUNT);
                    if (health <= MK_CPU_LIFE) assert(t != FC_RISE);
                    if (t == FC_FINISH) assert(s.bars >= 3 && distance <= 92 && !s.airborne);
                    seen |= 1u << t;
                }
            }
        }
    }
    assert(seen & 1u << FC_RISE);
    assert(seen & 1u << FC_FINISH);
    assert(seen & 1u << FC_LAUNCH);
}

static void follows(void) {
    for (unsigned roll = 0; roll < 64; ++roll) {
        assert(maki_cpu_follow(MK_RUN_NONE, roll, 0, 60) == -1);
        assert(maki_cpu_follow(MK_RUN_FORWARD, roll, 300, 60) == -1);
        int f = maki_cpu_follow(MK_RUN_FORWARD, roll, 40, 60);
        assert(f >= 0 && f <= 3);      /* she never runs past a rival in reach */
        assert(maki_cpu_follow(MK_RUN_BACK, roll, 40, 20) == -1);
        assert(maki_cpu_follow(MK_RUN_BACK, roll, 40, 19) == ((roll & 15) < 3 ? (int)(roll & 15) : -1));
    }
    assert(maki_cpu_follow(MK_RUN_FORWARD, 0, 47, 9) == 0 && maki_cpu_follow(MK_RUN_FORWARD, 0, 48, 9) == -1);
    assert(maki_cpu_follow(MK_RUN_FORWARD, 2, 111, 9) == 1 && maki_cpu_follow(MK_RUN_FORWARD, 2, 112, 9) == -1);
    assert(maki_cpu_follow(MK_RUN_FORWARD, 3, 95, 9) == 2 && maki_cpu_follow(MK_RUN_FORWARD, 3, 96, 9) == -1);
    assert(maki_cpu_follow(MK_RUN_FORWARD, 5, 63, 9) == 3 && maki_cpu_follow(MK_RUN_FORWARD, 5, 64, 9) == -1);
}

int main(void) {
    scripts();
    orders();
    decisions();
    follows();
    puts("maki_cpu ok");
    return 0;
}
