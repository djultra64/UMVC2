/* The Training move list: every playable fighter has one, the picture can read each line, and the
   commands written out for Yun, Maki and Vega do those moves in their own readers. The other fighters'
   lines come from their command tables: training_moves.py --check compares them. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "training_moves.h"
#include "maki_command.h"
#include "vega_moves.h"
#include "yun_command.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s   %s / %s\n", __LINE__, #x, now ? now->name : "", \
    now ? now->input : ""); exit(1); } } while (0)
static const TrainingMove *now;

enum { LP = 1, HP = 2, LK = 4, HK = 8, NOT_READ = -2, FOLLOW = -3 };
enum { ABYSS = 24, LAST_DISC = 58, YUN = 61, MAKI = 63, VEGA = 65 };

typedef struct {
    int level, air, air_ok, charge, wall, run;
    char stick[12];
    int buttons[3], choices;
} Input;

static int button(const char *s, size_t n)
{
    static const struct { const char *name; int bits; } names[] = {
        {"P", LP}, {"K", LK}, {"PP", LP | HP}, {"KK", LK | HK}, {"LP", LP}, {"HP", HP}, {"LK", LK}, {"HK", HK} };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (strlen(names[i].name) == n && !memcmp(names[i].name, s, n)) return names[i].bits;
    CHECK(!"a button");
    return 0;
}

static Input read_input(const char *s)
{
    Input in = {0};
    if (!strncmp(s, "LV", 2)) { in.level = s[2] - '0'; s += 4; }
    if (!strncmp(s, "AIR ", 4)) { in.air = 1; s += 4; }
    if (!strncmp(s, "CHARGE ", 7)) { in.charge = 1; s += 7; }
    size_t n = strspn(s, "123456789");
    CHECK(n < sizeof in.stick);
    memcpy(in.stick, s, n);
    s += n;
    if (n) { CHECK(!strncmp(s, " + ", 3)); s += 3; }
    for (;;) {
        n = strspn(s, "PKLH");
        CHECK(in.choices < 3);
        in.buttons[in.choices++] = button(s, n);
        s += n;
        if (*s == '/') s++;
        else if (!strncmp(s, " OR ", 4)) s += 4;
        else break;
    }
    in.air_ok = strstr(s, "AIR OK") != NULL;
    in.wall = strstr(s, "AT A WALL") != NULL;
    in.run = strstr(s, "WHILE RUNNING") != NULL;
    return in;
}

/* two ticks a direction, the button with the last one */
static int yun(const Input *in, int press, int bars, int ground, int *cost)
{
    YunInput work = {0};
    int dir = 5;
    for (const char *p = in->stick; *p; p++)
        for (int i = 0; i < 2; i++) yun_input_step(&work, dir = *p - '0', 0);
    yun_input_step(&work, dir, yun_edges((unsigned)press, 0));
    int move = yun_command(&work, ground, 1, 1, bars, 1).move;
    *cost = move == YN_RENGEKI || move >= YN_MAHA2 || move == YN_MAHA || move == YN_YOUHOU || move == YN_SOURYUJIN ?
        yun_hyper_cost(move) : 0;
    return move;
}

static int maki(const Input *in, int press, int bars, int ground, int *cost)
{
    MakiInput work = {0};
    MakiContext at = {(uint8_t)ground, 1, 1, (uint8_t)bars, (uint8_t)in->wall, 1, 0};
    int dir = 5;
    for (const char *p = in->stick; *p; p++)
        for (int i = 0; i < 2; i++) maki_input_step(&work, dir = *p - '0', 0);
    maki_input_step(&work, dir, maki_edges((unsigned)press, 0));
    int move = maki_command(&work, &at).move;
    *cost = move >= 0 && maki_is_hyper(move) ? maki_hyper_cost(move) : 0;
    return move;
}

static int vega(const Input *in, int press, int bars, int ground, int *cost)
{
    static const uint8_t lever[10] = {0, VEGA_CHARGE_DOWN_BACK, VEGA_CHARGE_DOWN, 0, VEGA_CHARGE_BACK, 0,
                                      VEGA_CHARGE_FORWARD, 0, VEGA_CHARGE_UP, 0};
    VegaCharge work = {0};
    CHECK(in->charge && strlen(in->stick) == 2 && ground && bars >= 0);
    for (int i = 0; i < VEGA_CHARGE_HOLD_TICKS; i++) vega_charge_step(&work, lever[in->stick[0] - '0'], 0);
    vega_charge_step(&work, lever[in->stick[1] - '0'], 0);
    vega_charge_step(&work, lever[in->stick[1] - '0'], press == LP ? VEGA_CHARGE_LP : VEGA_CHARGE_LK);
    *cost = 0;
    return vega_charge_peek(&work, 0xffff).move;
}

static const struct { int fighter; const char *name; int move; int second; } expected[] = {
    {YUN, "ZESSHOU HOHOU", YN_DASH_PUNCH, 0}, {YUN, "SENKYUUTAI", YN_UPKICKS, 0}, {YUN, "TETSUZAN KOU", YN_SHOULDER, 0},
    {YUN, "KOBOKUSHI", YN_PALM, 0}, {YUN, "KOBOKUSHI, FEINT", YN_FEINT, 0}, {YUN, "ZENPOU TENSHIN", YN_TENSHIN, 0},
    {YUN, "SOURAI RENGEKI", YN_RENGEKI, 0},
    {YUN, "RAISHIN MAHHAKEN", YN_MAHA, 0},
    {YUN, "YOU HOU", YN_YOUHOU, 0}, {YUN, "HITEN SOURYUJIN", YN_SOURYUJIN, 0},
    {MAKI, "GENKO", MK_GENKO, 0}, {MAKI, "HAYAGAKE", MK_HAYAGAKE, 0}, {MAKI, "SAKA HAYAGAKE", MK_SAKA, 0},
    {MAKI, "HAYAGAKE, STOP / SLIDE / HOP", FOLLOW, 0}, {MAKI, "TENGU DAOSHI", MK_TENGU, 0},
    {MAKI, "HASSOU", MK_HASSOU_P, MK_HASSOU}, {MAKI, "REPPU KYAKU", MK_REPPU, 0},
    {MAKI, "AJISAI", MK_AJISAI, 0},
    {MAKI, "TESSHIN", MK_TESSHIN, 0},
    {MAKI, "RAKUYO", MK_RAKUYO, 0},
    {VEGA, "ROLLING CRYSTAL FLASH", VG_SP_ROLL, 0}, {VEGA, "SKY HIGH CLAW", VG_SP_SKY, 0},
    {VEGA, "FLYING BARCELONA ATTACK", VG_SP_BARCELONA, 0}, {VEGA, "SCARLET TERROR", VG_SP_SCARLET, 0},
    /* in the game's own work, not in a reader a test can call */
    {VEGA, "IZUNA DROP", NOT_READ, 0}, {VEGA, "BACK SLASH", NOT_READ, 0}, {VEGA, "SHORT BACK SLASH", NOT_READ, 0},
    {VEGA, "ROLLING IZUNA DROP", NOT_READ, 0}, {VEGA, "SCARLET MIRAGE", NOT_READ, 0}, {VEGA, "BLOODY HIGH CLAW", NOT_READ, 0},
    {VEGA, "AIR IZUNA DROP", NOT_READ, 0},
};
enum { EXPECTED = sizeof expected / sizeof expected[0] };

static void run_reader(int fighter, const TrainingMove *m, int used[EXPECTED])
{
    int e, cost;
    for (e = 0; e < EXPECTED && (expected[e].fighter != fighter || strcmp(expected[e].name, m->name)); e++) {}
    CHECK(e < EXPECTED && !used[e]);
    used[e] = 1;
    if (fighter == VEGA && !strcmp(m->name, "AIR IZUNA DROP")) {
        CHECK(m->hyper == 1 && !strcmp(m->input, "AIR 236 + PP (CLOSE, ONE BAR)"));
    }
    if (expected[e].move == NOT_READ) return;
    Input in = read_input(m->input);
    if (expected[e].move == FOLLOW) {
        CHECK(in.run && in.choices == 3);
        for (int i = 0; i < 3; i++) CHECK(maki_followup(maki_presses((unsigned)in.buttons[i], 0)) == i);
        return;
    }
    int (*reader)(const Input *, int, int, int, int *) = fighter == YUN ? yun : fighter == MAKI ? maki : vega;
    CHECK(in.choices <= 2);
    for (int i = 0; i < in.choices; i++) {
        int move = i ? expected[e].second : expected[e].move, need = m->hyper;
        for (int ground = in.air || in.air_ok ? 0 : 1; ground <= !in.air; ground++) {
            CHECK(reader(&in, in.buttons[i], 3, ground, &cost) == move && cost == need);
            CHECK(reader(&in, in.buttons[i], need, ground, &cost) == move && cost == need);
            /* one level short: another move, or the same one for less */
            if (need) CHECK(reader(&in, in.buttons[i], need - 1, ground, &cost) != move && cost < need);
        }
        if (in.air) CHECK(reader(&in, in.buttons[i], 3, 1, &cost) != move);
    }
}

static void check_line(const TrainingMove *m)
{
    const char *s = m->input;
    CHECK(m->name && *m->name && strlen(m->name) <= 36 && s && *s && strlen(s) <= 44);
    for (const char *p = m->name; *p; p++) CHECK(*p >= ' ' && *p <= '~' && !islower((unsigned char)*p));
    CHECK(m->hyper >= 0 && m->hyper <= 3);
    if (m->hyper > 1) CHECK(!strncmp(s, "LV", 2) && s[2] == '0' + m->hyper && s[3] == ' ');
    else CHECK(strncmp(s, "LV", 2));
    if (m->hyper > 1) s += 4;
    /* one run of directions at most, a word of its own: it becomes the arrows */
    int runs = 0;
    for (const char *p = s; *p; p++) {
        CHECK(*p >= ' ' && *p <= '~' && !islower((unsigned char)*p) && *p != '0');
        if (!isdigit((unsigned char)*p)) continue;
        size_t n = strspn(p, "123456789");
        CHECK(n <= 10 && (p == s || p[-1] == ' ') && (!p[n] || p[n] == ' '));
        runs++;
        p += n - 1;
    }
    CHECK(runs <= 1);
}

int main(void)
{
    int used[EXPECTED] = {0}, lines = 0, fighters = 0, count = 7;
    for (int id = 0; id <= VEGA; id++) {
        int extra = id == 59 || id == YUN || id == MAKI || id == VEGA;
        now = NULL;
        if (id > LAST_DISC && !extra) {
            CHECK(!training_fighter_name(id) && !training_moves(id, 1, &count) && count == 0);
            continue;
        }
        CHECK(training_fighter_name(id) && *training_fighter_name(id));
        for (int mode = 0; mode < 2; mode++) {
            const TrainingMove *moves = training_moves(id, mode, &count);
            if (id >= ABYSS && id < ABYSS + 3) {
                CHECK(!moves && count == 0);
                continue;
            }
            CHECK(moves && count >= 4);
            int hypers = 0;
            for (int i = 0; i < count; i++) {
                now = &moves[i];
                check_line(now);
                if (extra && now->hyper) {
                    Input in = read_input(now->input);
                    CHECK(in.choices == 1 && (in.buttons[0] == (LP | HP) || in.buttons[0] == (LK | HK)));
                    CHECK(in.charge || !strcmp(in.stick, "236") || !strcmp(in.stick, "214") ||
                          !strcmp(in.stick, "623") || !strcmp(in.stick, "41236") || !strcmp(in.stick, "63214"));
                }
                CHECK(now->hyper || !hypers);       /* special moves first */
                hypers += now->hyper > 0;
                for (int j = 0; j < i; j++) CHECK(strcmp(moves[j].name, now->name) || strcmp(moves[j].input, now->input));
                if (mode && extra && id != 59) run_reader(id, now, used);
            }
            now = NULL;
            CHECK(hypers && hypers < count);
            lines += mode * count;
        }
        fighters += id < ABYSS || id >= ABYSS + 3;
    }
    for (int e = 0; e < EXPECTED; e++) CHECK(used[e]);
    CHECK(fighters == 60);
    CHECK(!training_moves(-1, 0, &count) && count == 0 && !training_moves(66, 0, NULL) && !training_fighter_name(-1));
    /* Rogue's solo finisher and the price of Sakura's dark form are Ultimate's */
    training_moves(0x0a, 0, &count);
    int original = count;
    training_moves(0x0a, 1, &count);
    CHECK(count == original + 1);
    printf("%d fighters, %d lines\n", fighters, lines);
    return 0;
}
