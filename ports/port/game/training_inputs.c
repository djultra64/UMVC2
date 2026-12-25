/* The Training's input history: what the fight is about to read, handed to the display. There is no state here: this
   file is in the game's saved memory. */
#include "player.h"
#include "key.h"
#include "training_inputs.h"

extern Uint8 pl_taunt_sw[2];

static unsigned inputs_of(Uint16 sw)
{
    static const struct { Uint16 key, input; } map[] = {
        { KEY_UP, TRAINING_IN_UP }, { KEY_DOWN, TRAINING_IN_DOWN },
        { KEY_LEFT, TRAINING_IN_LEFT }, { KEY_RIGHT, TRAINING_IN_RIGHT },
        { KEY_LP, TRAINING_IN_LP }, { KEY_HP, TRAINING_IN_HP },
        { KEY_LK, TRAINING_IN_LK }, { KEY_HK, TRAINING_IN_HK },
        { KEY_A1, TRAINING_IN_A1 }, { KEY_A2, TRAINING_IN_A2 },
    };
    unsigned inputs = 0;

    for (unsigned i = 0; i < sizeof map / sizeof *map; ++i)
        if (sw & map[i].key)
            inputs |= map[i].input;
    return inputs;
}

void host_training_inputs_tick(void)
{
    if (Sys->home_mode != HOME_TRAINING || net_play_flag || vs_sys_work.vs_st != VS_FIGHT)
        return;
    if (pause_work.pause_flag || training_work.menu_on)
        return;

    /* pad_sw has been through the button config, and the dummy's has what its settings give it. */
    for (int side = 0; side < 2; ++side) {
        if (pl_work[side].cpu_flag) continue;
        Uint16 held = pl_work[side].pad_sw.now;
        unsigned inputs = inputs_of(held);
        if ((held & KEY_START) && pl_taunt_sw[side]) inputs |= TRAINING_IN_TAUNT;
        host_training_inputs_add(side, inputs);
    }
}
