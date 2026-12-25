/* Training's hit boxes. The game's side reads them as the hit check is about to compare them; the
   screen's side keeps the list outside the game's saved state, and draws it over the frame. */
#ifndef TRAINING_BOXES_H
#define TRAINING_BOXES_H

#include <stdint.h>

struct PLAYER_WORK;
struct HIT_BOX;

enum {
    TRAINING_BOX_BODY,      /* can be struck */
    TRAINING_BOX_PUSH,      /* pushes the other side's fighters */
    TRAINING_BOX_ATTACK,    /* can strike */
    TRAINING_BOX_SPENT,     /* this attack has already struck, and can't again */
    TRAINING_BOX_HELD,      /* body checked before the ordinary list, e.g. during a hold */
    TRAINING_BOX_THROW,     /* a throw tried in this step, noted before its boxes are read */
};

/* game/training_boxes.c: called by the game (src/hit.c, src/disp.c) */
void training_boxes_step(void);     /* hit_ck0, before it compares anything */
void training_boxes_throw(const struct PLAYER_WORK *fighter, int no);  /* a throw looks for its victim with box no */
void training_boxes_throw_box(const struct PLAYER_WORK *fighter, const struct HIT_BOX *box);  /* or with a box of its own */
void training_boxes_check(const struct PLAYER_WORK *work, int no, int kind);
void training_boxes_view(void);     /* the fight's sprites have been drawn */

/* sdl/training_boxes_view.c: called by the game's side. Places and half sizes are the stage's, y up. The owner
   only tells one work's boxes from another's. */
int host_training_boxes_on(void);
void host_training_boxes_begin(int moved);      /* a new list; moved: shots move in this step */
void host_training_boxes_add(int kind, const void *owner, float x, float y, float w, float h);
void host_training_boxes_origin(float x, float y);
void host_training_boxes_keep(const void *shot);
int host_training_boxes_kept(const void *shot);
/* view takes the stage's plane, (x, y, 1), to the game's 640 by 480 picture; held: the fight is paused */
void host_training_boxes_view(const float view[3][3], int held);

/* and by the front end. Off until enabled; turning it off empties the list. */
void host_training_boxes_enable(int on);
/* Draws over a clear or drawn ARGB layer (straight alpha) that covers the whole picture, 640 by 480 or
   the wide 854 by 480, at any scale. Once for each frame shown: with no fight drawn since, nothing. */
void host_training_boxes(uint32_t *pixels, int w, int h);

#endif
