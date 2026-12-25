#ifndef YUN_MOVES_H
#define YUN_MOVES_H

#define PL_YUN 61

/* Keep the first eleven commands in PL2C order. Distinct command IDs
   keep the DHC price and the power of the scalable super in sync. */
enum {
    YN_SHOULDER, YN_DASH_PUNCH, YN_UPKICKS, YN_PALM, YN_TENSHIN,
    YN_RENGEKI, YN_YOUHOU, YN_TAUNT, YN_MAHA, YN_SOURYUJIN, YN_COUNTER,
    YN_FEINT, YN_SNAP, YN_MAHA2, YN_MAHA3
};
static inline int yun_hyper_cost(int move) {
    switch (move) {
    case YN_MAHA2: return 2;
    case YN_MAHA3: case YN_YOUHOU: case YN_SOURYUJIN: return 3;
    default: return 1;
    }
}

/* The first 18 attacks use Marvel's normal numbering. PL2C's own
   attacks and Yang's independent bank each retain their source index. */
enum {
    YN_AT_LAUNCH = 8, YN_AT_BODY = 18, YN_BODY_ROWS = 90,
    YN_AT_YANG = YN_AT_BODY + YN_BODY_ROWS - 1, YN_YANG_ROWS = 19,
    YN_AT_THROW_P = YN_AT_BODY + 74, YN_AT_THROW_K = YN_AT_BODY + 48,
    YN_AT_SNAP = YN_AT_BODY, YN_AT_AIR = YN_AT_YANG + YN_YANG_ROWS, YN_AT_TAG
};
enum { YN_NORMAL = 25, YN_CHAIN_HP = 33, YN_CHAIN_BACK = 34, YN_CHAIN_MP = 35,
       YN_CHAIN_AIR = 36, YN_SNAP_POSE = 37, YN_CLOSE_HP = 38, YN_FAR_HK = 39 };
enum { YN_OWN_COUNT = 40, YN_EFFECT_COUNT = 11, YN_SHOT_COUNT = 82, YN_YANG_FIRST = 15 };
#endif
