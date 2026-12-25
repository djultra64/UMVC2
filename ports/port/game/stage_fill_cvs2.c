#include "stage_fill_cvs2.h"

/* a copy of group grp: mirrored about x = edge when mirror is set (else moved by edge), moved dy and dz */
void cvs2_copy(int* obj, int grp, int mirror, float edge, float dy, float dz) {
    float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    m[0] = mirror ? -1.0f : 1.0f;
    m[12] = mirror ? 2.0f * edge : edge;
    m[13] = dy;
    m[14] = dz;
    nlObjPutGroup(obj, grp, m);
}

static void slide(int i, float pos[3], float uv[2], uint32_t* argb, void* user) {
    (void)i, (void)uv, (void)argb;
    pos[0] += *(const float*)user;
}

void cvs2_spread(int* obj, const CVS2_PIECE* piece, int n, float span, float extra) {
    static float dx[24];    /* read when the model is drawn, after this returns */
    int k;
    for (k = 0; k < n && k < 24; k++) {
        dx[k] = stage_layout_x(piece[k].anchor, span, extra) - piece[k].anchor;
        nlObjReplaceGroup(obj, piece[k].grp, slide, &dx[k]);
    }
}

int cvs2_is_model(const int* obj, int k) {
    const uint32_t* file = (const uint32_t*)host_stage_models();
    return file != NULL && k < host_stage_model_count() && (uintptr_t)obj == file[4 + k];
}
