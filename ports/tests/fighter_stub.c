/* Tests that link game code which asks whether a work is a Capcom vs. SNK 2 fighter (src/pl_char.c, select.c and
   the ultimate rules): no mod fighter is ever present, so every question is answered "no" and no sound is made. The
   definitions are weak, so a test that links the real module is not disturbed. */
#include "fighter_mods.h"
#include "fighter_audio.h"

#define W __attribute__((weak))

W void host_fighter_scan(const char* a, const char* b) { (void)a; (void)b; }
W unsigned host_fighter_available(void) { return 0; }
W void host_fighter_select(int local, unsigned unlocked) { (void)local; (void)unlocked; }
W unsigned host_fighter_cells(void) { return 0; }
W int host_fighter_pick(int work, int current) { (void)work; return current; }
W const FighterDef* host_fighter_def(int id) { (void)id; return NULL; }
W int host_fighter_id(int work) { (void)work; return -1; }
W int host_fighter_work(int work) { (void)work; return 0; }
W unsigned char* host_fighter_data(int work) { (void)work; return 0; }
W int host_fighter_owns(const void* p) { (void)p; return 0; }
W const FighterDef* host_fighter_source(const void* p) { (void)p; return NULL; }
W void host_fighter_se(int work, int no, int pan) { (void)work; (void)no; (void)pan; }
W int host_fighter_frame_se(int work, unsigned code, int pan) { (void)work; (void)code; (void)pan; return -1; }
W void host_fighter_voice(int work, int what, int pan) { (void)work; (void)what; (void)pan; }
W int host_fighter_audio_voice(int work, int n, int pan, int air) { (void)work; (void)n; (void)pan; (void)air; return 0; }
/* src/sound.c's two, which src/pl_char.c calls */
W void host_fighter_frame_se_req(void* pl_w, unsigned short code) { (void)pl_w; (void)code; }
W void host_fighter_anim_voice(void* pl_w, unsigned char group, unsigned char no) { (void)pl_w; (void)group; (void)no; }

/* Native collision and motion fixtures run without the Training display or dummy. */
#include "training_boxes.h"
#include "training_replay.h"

W void training_boxes_step(void) {}
W void training_boxes_check(const struct PLAYER_WORK *work, int no, int kind) { (void)work; (void)no; (void)kind; }
W void training_boxes_throw(const struct PLAYER_WORK *fighter, int no) { (void)fighter; (void)no; }
W void training_boxes_throw_box(const struct PLAYER_WORK *fighter, const struct HIT_BOX *box) { (void)fighter; (void)box; }
W int host_training_replay_active(void) { return 0; }
