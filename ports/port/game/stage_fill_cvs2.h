/* Shared operations on model groups from the user's CvS2 disc. */
#ifndef STAGE_FILL_CVS2_H
#define STAGE_FILL_CVS2_H
#include "stage_fill.h"

/* Groups of the stage's model moved sideways, so that its own things stand further apart where MvC2's camera goes past
   them: those of one structure share an anchor x and so move as one, rigid (stage_layout_x). The ground stays where it
   is. The works that belong to a structure move by the same rule in src/stg_*.c. */
typedef struct {
    int grp;
    float anchor;
} CVS2_PIECE;

void cvs2_spread(int* obj, const CVS2_PIECE* piece, int n, float span, float extra);
void cvs2_copy(int* obj, int grp, int mirror, float edge, float dy, float dz);
int cvs2_is_model(const int* obj, int k);

#endif
