/* Bridge between the native interpreter and optional local Arcade profiles. */
#ifndef FIGHTER_CPU_PLAY_H
#define FIGHTER_CPU_PLAY_H
#include "fighter_mods.h"
#include "port_session.h"
#include "team_player.h"

static inline const FighterCpu* fighter_arcade_cpu(PLAYER_WORK* p) {
    if (!fighter_extra(p->pl_type) || !p->cpu_flag || p->team_no ||
        session_mode() != HOME_ARCADE || session_rules() != RULE_ULTIMATE ||
        (vs_sys_work.ctrl_flag & CTRL_WALK)) return NULL;
    const FighterDef* f = host_fighter_def(p->pl_type);
    return f ? f->cpu : NULL;
}

static inline int fighter_skill(const PLAYER_WORK* p) {
    if (Sys->cpu_level_max) return 7;
    /* The option sets the baseline. The stock engine also reacts to time,
       remaining life and progress through the ladder. Level 8 is walk-only. */
    int level = Sys->cpu_renda_level + cpu_level_work.level / 8;
    if (p->cpu_lv < 8 && p->cpu_lv > level) level = p->cpu_lv;
    return level > 7 ? 7 : level;
}

static inline int fighter_decision(PLAYER_WORK* p, const FighterCpu* cpu, unsigned roll) {
    PLAYER_WORK* e = p->target_w;
    FighterSituation s = {0};
    s.distance = (int)p->em_len_x;
    s.level = fighter_skill(p);
    s.health = p->vital_new;
    s.bars = *p->gauge_level;
    s.airborne = e->pl_stance == STANCE_AIR;
    s.attacking = (e->cg_atck_flag & CG_ATCK_ON) && s.distance <= cpu->reach;
    if (!p->team_ng_timer && vs_sys_work.be_cnt[p->pl_no] == 1) {
        int i;
        for (i = 1; i < 3; ++i) {
            PLAYER_WORK* reserve = vs_sys_work.team_w[p->pl_no][i];
            if (!team_living(reserve) || reserve->be_flag || reserve->vital_red_wait) continue;
            if (team_may_assist(reserve)) s.can_assist = 1;
            if (reserve->vital_new > s.health + 24) s.can_tag = 1;
        }
    }
    return fighter_cpu_choose(cpu, &s, roll);
}
#endif
