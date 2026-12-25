#include "player.h"
#include "shinobi.h"
#include "training_tools.h"
#include "team_match.h"
#include "port_session.h"
#include "training_boxes.h"
#include "training_inputs.h"
#include "training_replay.h"

/* Options and the recording belong to the session, histories to the current fight. */
void training_tools_init(void)
{
    training_work.boxes = training_work.inputs = training_work.manual_life = 0;
    host_training_boxes_enable(0);
    host_training_replay_reset();
    host_training_publish(NULL);
}

void training_tools_start(void)
{
    host_training_damage_reset();
    host_training_inputs_reset();
    host_training_boxes_enable(0);
    host_training_boxes_enable(training_work.boxes);
}

/* Start plus the dedicated Taunt action. A normal taunt stays available. */
int training_tools_quick_reset(void)
{
    if (pause_work.pause_flag || Sys->pause_off || net_play_flag) return 0;
    for (int i = 0; i < 2; i++)
        if ((Sys->entry_side & (1 << i)) && (sw_work[i].on & KEY_START) && (port_peri[i]->on & PDD_DGT_TAUNT))
            return 1;
    return 0;
}

/* cursor3 is one-based while browsing the current teams, 0 in the tools menu. */
static int fighter_at(int index, int *side)
{
    *side = index >= team_size(0);
    int slot = index - (*side ? team_size(0) : 0);
    return vs_sys_work.team_w[*side][slot]->load_type;
}

void training_moves_change(int fighter_step, int page_step)
{
    TRAINING_WORK *tw = &training_work;
    if (fighter_step) {
        int count = team_size(0) + team_size(1);
        tw->cursor3 = (tw->cursor3 - 1 + count + fighter_step) % count + 1;
        tw->step[1] = 0;
    } else {
        int side;
        int pages = host_training_move_pages(fighter_at(tw->cursor3 - 1, &side), ultimate_active());
        tw->step[1] = (tw->step[1] + pages + page_step) % pages;
    }
}

/* The team's names for the list's tabs. */
static void view_team(TrainingView *view, int side, int pick)
{
    view->team_size = team_size(side);
    if (view->team_size > 3) view->team_size = 3;
    view->team_pick = pick;
    for (int i = 0; i < view->team_size; i++) view->team[i] = vs_sys_work.team_w[side][i]->load_type;
}

static int pause_pick, pause_page;

void host_pause_moves_open(void)
{
    pause_pick = pause_page = 0;
}

int host_pause_moves_step(int side, int fighter_step, int page_step)
{
    int count = team_size(side), was = pause_pick * 100 + pause_page;
    if (fighter_step && count > 1) {
        pause_pick = (pause_pick + count + fighter_step) % count;
        pause_page = 0;
    } else if (page_step) {
        int pages = host_training_move_pages(vs_sys_work.team_w[side][pause_pick]->load_type, ultimate_active());
        pause_page = (pause_page + pages + page_step) % pages;
    }
    return was != pause_pick * 100 + pause_page;
}

void host_pause_moves_show(int side)
{
    TrainingView view = {
        .menu = 1, .player = side, .move_slot = pause_pick + 1, .move_page = pause_page, .move_side = side,
        .fighter = vs_sys_work.team_w[side][pause_pick]->load_type, .ultimate = ultimate_active()
    };
    view_team(&view, side, pause_pick);
    host_training_publish(&view);
}

void training_tools_change(int option, int step)
{
    TRAINING_WORK *tw = &training_work;
    switch (option) {
    case TOOL_DAMAGE:
        tw->damage_disp ^= 1;
        break;
    case TOOL_BOXES:
        tw->boxes ^= 1;
        host_training_boxes_enable(tw->boxes);
        break;
    case TOOL_INPUTS:
        if (!tw->inputs) host_training_inputs_reset();
        tw->inputs = (tw->inputs + 4 + step) % 4;
        break;
    case TOOL_LIFE:
        tw->manual_life ^= 1;
        break;
    case TOOL_REPLAY: {
        int count = host_training_replay_length() ? TRAINING_REPLAY_LOOP + 1 : TRAINING_REPLAY_RECORD + 1;
        host_training_replay_set((host_training_replay_mode() + count + step) % count);
        break;
    }
    case TOOL_GAUGE:
        tw->auto_gauge ^= 1;
        break;
    case TOOL_DELAY:
        host_training_delay_set((host_training_delay() + TRAINING_DELAY_MAX + 1 + step) % (TRAINING_DELAY_MAX + 1));
        break;
    case TOOL_MOVES:
        tw->cursor3 = pause_work.pause_flag == 2 ? team_size(0) + 1 : 1;
        tw->step[1] = 0;
        break;
    case TOOL_CLEAR:
        host_training_damage_reset();
        host_training_inputs_reset();
        break;
    }
}

void training_tools_frame(int menu)
{
    if (Sys->home_mode != HOME_TRAINING || net_play_flag) return;
    const TRAINING_WORK *tw = &training_work;
    if (!menu) {
        host_training_damage_tick();
        if (!tw->damage_disp && !tw->inputs && !tw->boxes && !host_training_replay_mode()) {
            host_training_publish(NULL);
            return;
        }
    }
    TrainingView view = {
        .menu = menu, .cursor = tw->cursor2, .player = pause_work.pause_flag == 2,
        .boxes = tw->boxes, .inputs = tw->inputs, .life = !tw->manual_life,
        .gauge = tw->auto_gauge, .delay = host_training_delay(),
        .mode = host_training_replay_mode(), .position = host_training_replay_position(),
        .length = host_training_replay_length(), .ready = host_training_replay_ready()
    };
    view.watch = tw->dummy_mode == TRAINING_WATCH;
    if (menu && tw->cursor3) {
        view.move_slot = tw->cursor3;
        view.move_page = tw->step[1];
        view.fighter = fighter_at(tw->cursor3 - 1, &view.move_side);
        view_team(&view, view.move_side, tw->cursor3 - 1 - (view.move_side ? team_size(0) : 0));
        view.ultimate = ultimate_active();
    }
    if (tw->damage_disp) {
        /* Each attacker's panel goes under the opposing life bar. */
        int sides = Sys->entry_side;
        if (view.mode == TRAINING_REPLAY_RECORD && sides != 3) sides = 3 - sides;
        view.damage_sides = sides == 3 ? 3 : sides == 2 ? 1 : 2;
        for (int i = 0; i < 2; i++) {
            view.attack[i] = *host_training_damage(i);
            if (view.watch || view.attack[i].hits) view.damage_sides |= 1 << (i ^ 1);
        }
    }
    host_training_publish(&view);
}
