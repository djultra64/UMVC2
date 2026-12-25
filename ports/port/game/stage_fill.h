/*
 * stage_fill.h  The stages' own files for 16:9 (stage_fill_*.c), and what stage_wide.c asks of them
 *
 * One file for each family of stages that look alike (desert 1 and 10, carnival 3 and 12, ...), each exporting one
 * STAGE_FILL: its rows (the model's groups drawn again past the old edges by nlObjPutSide, below), its backdrop colours,
 * and two optional functions for what a row can't say, which call nl_stage.h's draws. Drawing only: nothing here
 * writes the game's models or state, nothing is allocated per frame. stage_wide.c is the dispatcher; it keeps the all-stages
 * row, the test aids, and the stages that are done (clock tower 6 and 15, ship 0 and 9, abyss 8, ...).
 */
#ifndef STAGE_FILL_H
#define STAGE_FILL_H

#include <stddef.h>
#include <stdint.h>
#include "stage_mods.h"  /* stage_layout_x */

#include "nl_stage.h"

/* The extra draws by row (nlObjPutSide, which says what the mode is), only on the canvas's sides. One row per draw: stage
   (-1 all), the list it is in (-1 the stage's own model), its place in that list this frame (-1 any), the sides (1 left,
   2 right), the mode, the group (-1: every group that is at least minw wide), the narrowest group, in the model's units,
   that is drawn again, the inset (mode 3: the wall's dx/dz slope), the depth factor (0: FAR_ZF) and the gate (the eye's x,
   out toward the side, from which it draws; 0: always). Few and wide: a small group at the end would be a twin. A stage's
   own rows for a model replace the all-stages row for that model. */
typedef struct {
    int stage, list, ord, sides, mode;
    int grp;               /* only this group of the model (-1: all) */
    float minw, inset;     /* inset: how far in from its end a group is turned over, a fraction of its width */
    float zf;              /* depth factor of the copy (0: FAR_ZF): below 1 it lies behind the real picture */
    float gate;            /* the side draws only when the eye is this far out toward it (0: always) */
} SIDE_ROW;

/* a copy behind everything real: it shows only where nothing real was drawn */
#define FAR_ZF 0.01f

/* what the side areas show where nothing real was drawn: a flat or two-colour backdrop in the colour of the stage's own
   backdrop at its edge, instead of the clear colour's grey: { stage, ARGB at the top, ARGB at the bottom } (a vertical
   gradient, equal = flat); top 0 = no backdrop (the sky is the clear colour). */
typedef struct {
    int stage;
    uint32_t top, bottom;
} STAGE_BACKDROP;

typedef struct {
    const SIDE_ROW* rows;
    int nrows;
    const STAGE_BACKDROP* backdrops;
    int nbackdrops;
    /* both optional (NULL), called for each model the stage draws (list -1: the stage's own model; ord: its place in that
       list this frame), whichever the stage: test stage first. before: ahead of the model's draw: this is where
       nlObjHideGroup and nlObjReplaceGroup are called (only for the draw that follows). draw: after the model's draw, with
       the rows': nlObjPutGroupFn, nlObjPutMesh, nlObjPutGroup. Both only when the picture is a fight's stage. */
    void (*before)(int stage, int list, int ord, int* obj);
    void (*draw)(int stage, int list, int ord, int* obj);
} STAGE_FILL;

extern const STAGE_FILL fill_desert, fill_factory, fill_carnival, fill_swamp, fill_cave, fill_river, fill_ship;
extern const STAGE_FILL fill_kinderdijk, fill_barentsburg, fill_newyork;
extern const STAGE_FILL fill_osaka, fill_osakastorm;
extern const STAGE_FILL fill_nairobi, fill_london;
extern const STAGE_FILL fill_fire, fill_cvs2training, fill_shanghai;

/* this frame's eye (the camera's position in the stage's units), for a function that must know: no draw of a stage may
   depend on it (that is what pops), but a texture's end may follow the wall it sits on */
void stage_fill_eye(float eye[3]);

#endif
