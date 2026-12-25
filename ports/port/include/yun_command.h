/* Relative numpad motions. Never sample a physical controller here. */
#ifndef YUN_COMMAND_H
#define YUN_COMMAND_H
#include <stdint.h>
#include "yun_moves.h"

enum { YN_LP = 1, YN_HP = 2, YN_LK = 4, YN_HK = 8, YN_PP = 3, YN_KK = 12, YN_MP = 16, YN_MK = 32 };
enum { YN_HCB, YN_DP, YN_QF, YN_QB, YN_MOTIONS };

typedef struct {
    uint8_t step, remaining, edge, ready;
} YunMotion;
typedef struct {
    YunMotion m[YN_MOTIONS];
} YunInput;
typedef struct {
    int move, level;
} YunCommand;

/* A held heavy followed by a fresh light gives direct access to
   the middle strength on four buttons. Pressing both together retains
   the hyper or palm feint. Keep single releases for specials. */
static inline unsigned yun_edges(unsigned now, unsigned old) {
    unsigned edge = now ^ old;
    /* Two transitions can also be a swap or a simultaneous release. */
    if ((edge & YN_PP) == YN_PP) edge &= now | ~YN_PP;
    if ((edge & YN_KK) == YN_KK) edge &= now | ~YN_KK;
    if ((now & YN_PP) == YN_PP && (edge & YN_PP) == YN_LP) edge |= YN_MP;
    if ((now & YN_KK) == YN_KK && (edge & YN_KK) == YN_LK) edge |= YN_MK;
    return edge;
}

static inline int yun_strength(unsigned edge, int kick) {
    if (edge & (kick ? YN_MK : YN_MP)) return 1;
    return edge & (kick ? YN_HK : YN_HP) ? 2 : 0;
}

static inline void yun_input_step(YunInput* in, int dir, unsigned edges) {
    static const char* const sequence[YN_MOTIONS] = {"63214", "623", "236", "214"};
    unsigned i;
    for (i = 0; i < YN_MOTIONS; ++i) {
        YunMotion* m = &in->m[i];
        const char* rule = sequence[i];
        if (m->ready && !--m->ready) m->edge = 0;
        if (m->remaining && !--m->remaining) m->step = 0;
        if (rule[m->step] && dir == rule[m->step] - '0') {
            m->step++;
            /* CvS2 decrements the button timer on the last direction, too. */
            m->remaining = rule[m->step] ? 12 : 11;
        }
        if (!rule[m->step] && edges) {
            m->edge = (uint8_t)edges;
            m->ready = 5;
            m->remaining = m->step = 0;
        }
    }
}

/* A completed quarter circle wins over a buffered forward step (6236).
   End on the diagonal for You Hou. Keep the normal specials as fallback. */
static inline YunCommand yun_command(const YunInput* in, int ground, int special, int hyper,
                                     int bars, int partner_free) {
    unsigned f = in->m[YN_QF].edge, b = in->m[YN_QB].edge, d = in->m[YN_DP].edge;
    if (hyper && bars > 0) {
        if (ground && (f & YN_PP) == YN_PP) return (YunCommand){YN_RENGEKI, 2};
        if (ground && partner_free && (f & YN_KK) == YN_KK) return (YunCommand){YN_MAHA, 0};
        if (ground && bars >= 3 && (d & YN_PP) == YN_PP) return (YunCommand){YN_YOUHOU, 2};
        if (!ground && bars >= 3 && partner_free && (b & YN_KK) == YN_KK)
            return (YunCommand){YN_SOURYUJIN, 2};
    }
    if (special && ground) {
        unsigned h = in->m[YN_HCB].edge;
        if (h & YN_KK) return (YunCommand){YN_TENSHIN, yun_strength(h, 1)};
        if (d & YN_PP) return (YunCommand){YN_SHOULDER, yun_strength(d, 0)};
        if (f & YN_PP) return (YunCommand){YN_DASH_PUNCH, yun_strength(f, 0)};
        if (f & YN_KK) return (YunCommand){YN_UPKICKS, yun_strength(f, 1)};
        if ((b & YN_PP) == YN_PP) return (YunCommand){YN_FEINT, 0};
        if (b & YN_PP) return (YunCommand){YN_PALM, yun_strength(b, 0)};
    }
    return (YunCommand){-1, 0};
}
#endif
