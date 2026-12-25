/*
 * stage_fill_cvs2training.c  Capcom vs. SNK 2's Training room (stage 0A, wide id 42) in 16:9 (stage_fill.h). Its one
 * model is a room x +-700, y 0..800: MvC2's fighters go to +-960 and more and its camera above the ceiling, so the model
 * itself is drawn wider and taller (no second copy: two floors would fight). The floor stays at y 0, where the fighters
 * stand, and the depth is the model's own. Nothing depends on the camera.
 */

#include "stage_fill.h"

#define CVS2_TRAINING 42
#define WIDER 2.2f
#define TALLER 2.4f

static void stretch(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb, (void)user;
    pos[0] *= WIDER;
    pos[1] *= TALLER;
}

static void training_before(int stage, int list, int ord, int* obj) {
    if (stage == CVS2_TRAINING && list == -1 && ord == 0) {
        nlObjReplaceGroup(obj, 0, stretch, NULL);
    }
}

const STAGE_FILL fill_cvs2training = { NULL, 0, NULL, 0, training_before, NULL };
