#ifndef FIGHTER_PACK_H
#define FIGHTER_PACK_H
#include <stddef.h>
#include <stdint.h>

/* Turns the files of a Capcom vs. SNK 2 fighter (his picture file, animation file and hit file) into an image in the layout
   of an MvC2 player data file. The converter needs only this fighter's source files.
   The host supplies the engine's common actions and the fighter's own combat and CPU rules. */

enum {
    FIGHTER_IMAGE_MAX = 0x144000,   /* the image must end below the sprite set buffer (PL_SPR_SET_BUFF, 0x145000) */
    FIGHTER_PARTS = 14,
    FIGHTER_COLOURS = 6,
    FIGHTER_LINES = 6               /* the palette lines of one colour that the fighter's pictures use */
};

typedef struct {
    const uint8_t* pak; size_t pak_size;    /* the picture file: cells, sprites, colours */
    const uint8_t* tbl; size_t tbl_size;    /* the animation file */
    const uint8_t* hit; size_t hit_size;    /* the box and attack file */
} FighterSrc;

typedef struct {
    size_t size;                            /* the image's length */
    int cells, sprites, boxes, box_rows, frames, chunks;
} FighterStats;

/* The groups past MvC2's own 21 are CvS2's animations taken one frame to one frame (fighter_pack.c, conv_raw):
     group 21  the fighter's own table (51 entries for PL25, 62 for PL08, 40 for PL2C and 68 for PL24)
     group 22  the fighter's effect table, eight-byte frames
     group 23  PL25's shots, PL08's equipment or PL2C's Yang and palm shield (PL24 has only a placeholder)
   PL08, PL2C and PL24 have native alternatives in group 25 (normals, snapback and PL08 wall jump).
   PL24's light parts (shl36_ef.c) are added to the screen, so they stay out of her sprites: byte 11, cg_flag1, names the
   group 22 animation to draw with the frame (maki_pack.h).
   Each frame is MvC2's 20 bytes. CvS2's frame fields land here:
     prm         -> byte 0, cg_prm      a step's flag (a hyper's flash, a position event)
     type        -> byte 1, cg_type     an event of the move (throw the shot, jump, ...)
     timer       -> byte 2, cg_ctr      CvS2's -1 (hold) is 255, 0 on the last frame is 1
     flag 0x40/0x80 -> byte 3 bit 7     the animation's end, or its loop (followed by the offset of the loop's start)
     no          -> bytes 4 to 7        the picture (sprite number)
     atck        -> byte 10, 0x80       the frames up to the last one that has an attack row, 0x40 after
     se (+1)     -> byte 12 and byte 14 a sound: low and high byte of se + 1, 0 for none (the host plays it when the frame starts)
     the attack row -> byte 15, cg_flag2 the number of the attack row (HIT_DATA) the converter made for the frame
     contact     -> bytes 16 and 17, cg_rival. Source contact for kicks and partners, launch row for
                    the kick wave, private attack box for the last strike on the captured opponent.
                    PL08 keeps the two banks' contact types here, or a throw's grip.
                    PL2C and PL24 retain the source attack in the high byte and grip in the low byte.
     hit (body boxes) and atck (attack box) -> the frame box row, byte 18
   Genei Kick, Double Genei Kick and Final Symphony build HIT_DATA from their own contact rules.
   Other attacks use the source power and timing with a compatible host reaction. Only the first
   eighteen rows (normals) have engine-defined numbers. */

/* Builds the image in out, which holds cap bytes. The image's length is stats->size. Returns 0, or -1 with a message in
   err for a file that is not what it should be, or does not fit. */
int kyosuke_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                       FighterStats* stats, char* err, size_t err_size);

int vega_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                    FighterStats* stats, char* err, size_t err_size);

int yun_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                   FighterStats* stats, char* err, size_t err_size);

int maki_pack_build(const FighterSrc* src, uint8_t* out, size_t cap,
                    FighterStats* stats, char* err, size_t err_size);

/* Read the claw and mask from one PL08 body frame. A sprite of -1 is hidden. */
int vega_frame_layers(const FighterSrc* src, size_t frame, int layers[2]);

/* An image built by a fighter converter, or one that claims to be: every part offset lies inside size bytes, every
   animation the groups name stays inside the animation data and reaches the frame that ends it, and every sprite and box
   its frames name exists. Returns 0 or -1 with a message. */
int fighter_pack_check(const uint8_t* img, size_t size, char* err, size_t err_size);

/* An image's marker, set in the header bytes the engine leaves unused: 1 for a converted player image. */
int fighter_pack_is_image(const uint8_t* img, size_t size);

/* The rules' own table, for tests: how many animation slots they fill. */
int fighter_pack_slot_count(void);

#endif
