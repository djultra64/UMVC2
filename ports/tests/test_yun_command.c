/* The parser sees relative directions and logical edges, on either side. */
#include "yun_command.h"
#include <assert.h>

static YunInput motion(const char* seq, unsigned edge) {
    YunInput in = {0};
    for (; *seq; ++seq) yun_input_step(&in, *seq - '0', seq[1] ? 0 : edge);
    return in;
}

static void check(const char* seq, unsigned edge, int ground, int bars, int free, int move, int level) {
    YunInput in = motion(seq, edge);
    YunCommand c = yun_command(&in, ground, 1, 1, bars, free);
    assert(c.move == move && c.level == level);
}

static void timing(void) {
    YunInput in = motion("2", 0);
    for (int i = 0; i < 10; ++i) yun_input_step(&in, 5, 0);
    yun_input_step(&in, 3, 0);
    yun_input_step(&in, 6, 0);
    for (int i = 0; i < 9; ++i) yun_input_step(&in, 5, 0);
    yun_input_step(&in, 5, YN_HP);
    assert(yun_command(&in, 1, 0, 1, 3, 1).move == -1);
    for (int i = 0; i < 4; ++i) yun_input_step(&in, 5, 0);
    assert(yun_command(&in, 1, 1, 0, 0, 1).move == YN_DASH_PUNCH);
    yun_input_step(&in, 5, 0);
    assert(yun_command(&in, 1, 1, 1, 3, 1).move == -1);
    check("25555555555536", YN_HP, 1, 0, 1, -1, 0);  /* step 12 */
    check("23655555555555", YN_HP, 1, 0, 1, -1, 0);  /* button 11 */
}

int main(void) {
    check("623", YN_LP, 1, 0, 1, YN_SHOULDER, 0);
    check("6236", YN_HP, 1, 1, 1, YN_SHOULDER, 2); /* DP wins over QCF */
    check("236", YN_HP, 1, 1, 1, YN_DASH_PUNCH, 2);
    check("236", YN_LK, 1, 1, 1, YN_UPKICKS, 0);
    check("214", YN_LP, 1, 1, 1, YN_PALM, 0);
    check("214", YN_PP, 1, 3, 1, YN_FEINT, 0);
    check("63214", YN_HK, 1, 3, 1, YN_TENSHIN, 2);
    check("63214", YN_HK, 0, 3, 1, -1, 0);
    check("236", YN_PP, 1, 1, 1, YN_RENGEKI, 2);
    check("6236", YN_PP, 1, 3, 1, YN_RENGEKI, 2); /* walk into the rush */
    check("623", YN_PP, 1, 3, 1, YN_YOUHOU, 2);
    check("623", YN_PP, 1, 2, 1, YN_SHOULDER, 2);
    check("236", YN_PP, 0, 3, 1, -1, 0);
    check("236", YN_KK, 1, 3, 0, YN_UPKICKS, 2);
    check("214", YN_KK, 0, 3, 0, -1, 0);
    check("214", YN_KK, 0, 2, 1, -1, 0);
    check("214", YN_KK, 1, 3, 1, -1, 0);
    /* No one-button route, including the old partial double motions
       and delayed entries (hyper enabled, specials disabled). */
    const char *paths[] = {"236", "214", "623", "23623", "236236", "21421", "214214"};
    for (unsigned i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        for (unsigned key = YN_LP; key <= YN_HK; key <<= 1) {
            YunInput in = motion(paths[i], key);
            for (int ground = 0; ground <= 1; ++ground)
                assert(yun_command(&in, ground, 0, 1, 5, 1).move == -1);
        }
    }
    check("236236", YN_KK, 1, 5, 1, YN_MAHA, 0);
    check("214214", YN_PP, 1, 5, 1, YN_FEINT, 0);
    check("236", YN_KK, 1, 3, 1, YN_MAHA, 0);
    check("214", YN_KK, 0, 3, 1, YN_SOURYUJIN, 2);
    check("236", YN_PP, 1, 0, 1, YN_DASH_PUNCH, 2);
    assert(yun_hyper_cost(YN_RENGEKI) == 1 && yun_hyper_cost(YN_MAHA2) == 2);
    assert(yun_hyper_cost(YN_YOUHOU) == 3 && yun_hyper_cost(YN_SOURYUJIN) == 3);
    unsigned mp = yun_edges(YN_PP, YN_HP), mk = yun_edges(YN_KK, YN_HK);
    assert(yun_edges(YN_PP, 0) == YN_PP && yun_edges(YN_KK, 0) == YN_KK);
    assert(yun_edges(YN_PP, YN_PP) == 0 && yun_edges(YN_HP, YN_PP) == YN_LP);
    check("623", mp, 1, 3, 1, YN_SHOULDER, 1);
    check("236", mp, 1, 3, 1, YN_DASH_PUNCH, 1);
    check("236", mk, 1, 3, 1, YN_UPKICKS, 1);
    check("214", mp, 1, 3, 1, YN_PALM, 1);
    check("236", yun_edges(YN_LP, YN_HP), 1, 3, 1, YN_DASH_PUNCH, 0);
    check("623", yun_edges(YN_HP, YN_LP), 1, 3, 1, YN_SHOULDER, 2);
    check("214", yun_edges(YN_LK, YN_HK), 0, 3, 1, -1, 0);
    check("236", yun_edges(0, YN_KK), 1, 3, 1, -1, 0);
    check("236", yun_edges(0, YN_PP), 1, 3, 1, -1, 0);
    timing();
    return 0;
}
